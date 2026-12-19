import {World,Body,Box,Vec3,LockConstraint} from 'cannon-es'
export const dt=1/120
export function createRange(saved){
 const world=new World({gravity:new Vec3(0,-9.81,0),allowSleep:true})
 world.solver.iterations=24
 world.defaultContactMaterial.friction=.65
 world.defaultContactMaterial.restitution=.02
 world.addBody(new Body({shape:new Box(new Vec3(100,.5,100)),position:new Vec3(0,-.5,0)}))
 const parts=[], joints=[]
 function add(id,size,position,fragment=false){
   const volume=size.reduce((a,b)=>a*b)
   const body=new Body({mass:volume*2.4,shape:new Box(new Vec3(...size.map(x=>x/2))),
     position:new Vec3(...position),sleepSpeedLimit:.12,sleepTimeLimit:1,angularDamping:.18})
   world.addBody(body)
   const part={id,size,body,fragment}
   parts.push(part)
   return part
 }
 if(saved){
   for(const p of saved.parts){
     const item=add(p.id,p.size,p.position,p.fragment), body=item.body; item.cell=p.cell
     body.quaternion.set(...p.rotation)
     body.velocity.set(...p.v)
     body.angularVelocity.set(...p.w)
     
   }
 }else for(let i=0;i<15;i++){
   const y=Math.floor(i/5)*3.3,j=i%5
   if(j===4){
     for(let cell=0;cell<9;cell++){
       const x=cell%3-1,z=Math.floor(cell/3)-1
       add(i,[2.79,.3,6.4/3-.01],[2.8*x,y+3.15,6.4*z/3]).cell=cell
     }
   }
   else add(i,[.6,3,.6],[j&1?3.7:-3.7,y+1.5,j&2?2.7:-2.7])
 }
 // Each joint starts stiff. After cracking, the remaining steel yields in bending.
 function connect(a,b,axis,state=0){
   const c=new LockConstraint(a.body,b.body)
   c.collideConnected=false
   c.pivotA.set(axis===0?1.4:0,0,axis===2?3.2/3:0)
   c.pivotA.negate(c.pivotB)
   // Rest axes belong to the original slab, even after loading a bent joint.
   for(const side of ['A','B']){
     c['x'+side].set(1,0,0)
     c['y'+side].set(0,1,0)
     c['z'+side].set(0,0,1)
   }
   const joint={a,b,axis,c,state:0}
   joints.push(joint)
   world.addConstraint(c)
   change(joint,state)
 }
 function change(j,state){
   j.state=state
   if(state===2){
     world.removeConstraint(j.c)
     return
   }
   j.c.equations.forEach((eq,i)=>{
     const rotation=i>=3
     eq.setSpookParams(state?(rotation?350:1800):(rotation?22000:120000),4,dt)
     eq.maxForce=state?(rotation?9:95):1e6
     eq.minForce=-eq.maxForce
   })
 }
 for(const p of parts)if(p.cell!==undefined){
   for(const axis of [0,2]){
     if(axis===0?p.cell%3===2:p.cell>=6)continue
     const next=parts.find(q=>q.id===p.id&&q.cell===p.cell+(axis===0?1:3))
     connect(p,next,axis,saved?.states[joints.length])
   }
 }
 parts.forEach((p,i)=>{if(!saved||saved.parts[i].sleep)p.body.sleep()})
 function breakPart(p){
   if(!p||p.fragment||!parts.includes(p))return
   const {body:b,id}=p
   if(p.cell!==undefined){
     for(const j of joints)if((j.a===p||j.b===p)&&j.state<2)change(j,j.state+1)
     b.velocity.y-=1.4
   }else{
     world.removeBody(b)
     parts.splice(parts.indexOf(p),1)
     for(let y=0;y<4;y++){
       const side=y%2?1:-1
       const pos=b.pointToWorldFrame(new Vec3(side*.45,(y-1.5)*.75,0))
       const chip=add(id,[.5,.62,.5],pos.toArray(),true).body
       chip.quaternion.copy(b.quaternion)
       b.getVelocityAtWorldPoint(pos,chip.velocity)
       chip.angularVelocity.copy(b.angularVelocity)
       chip.velocity.x+=side*1.6
       chip.velocity.z+=Math.sign(pos.z)*2.1
       chip.angularVelocity.x=side*2
     }
   }
   parts.forEach(p=>p.body.wakeUp())
 }
 function save(){
   return {states:joints.map(j=>j.state),parts:parts.map(({id,size,cell,fragment,body:b})=>({id,size,cell,fragment,position:b.position.toArray(),
     rotation:b.quaternion.toArray(),v:b.velocity.toArray(),w:b.angularVelocity.toArray(),sleep:b.sleepState===Body.SLEEPING}))}
 }
 function step(){
   world.step(dt)
   for(const j of joints){
     if(j.state===2)continue
     const {a:{body:a},b:{body:b},c}=j
     const gap=a.pointToWorldFrame(c.pivotA).distanceTo(b.pointToWorldFrame(c.pivotB))
     const bend=a.vectorToWorldFrame(Vec3.UNIT_Y).distanceTo(b.vectorToWorldFrame(Vec3.UNIT_Y))
     j.bend=bend;j.gap=gap
     if(!j.state && (bend>.023||gap>.045))change(j,1)
     else if(j.state===1 && (gap>.28||bend>.56))change(j,2)
   }
 }
 return {parts,joints,breakPart,save,step}
}


