import {World,Body,Box,Vec3} from 'cannon-es'
export const dt=1/120
export function createRange(saved){
 const world=new World({gravity:new Vec3(0,-9.81,0),allowSleep:true})
 world.solver.iterations=24
 world.defaultContactMaterial.friction=.65
 world.defaultContactMaterial.restitution=.02
 world.addBody(new Body({shape:new Box(new Vec3(100,.5,100)),position:new Vec3(0,-.5,0)}))
 const parts=[]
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
   for(const p of saved){
     const {body}=add(p.id,p.size,p.position,p.fragment)
     body.quaternion.set(...p.rotation)
     body.velocity.set(...p.v)
     body.angularVelocity.set(...p.w)
     if(p.sleep)body.sleep()
   }
 }else for(let i=0;i<15;i++){
   const y=Math.floor(i/5)*3.3,j=i%5
   if(j===4)add(i,[8.4,.3,6.4],[0,y+3.15,0])
   else add(i,[.6,3,.6],[j&1?3.7:-3.7,y+1.5,j&2?2.7:-2.7])
 }
 if(!saved)parts.forEach(p=>p.body.sleep())
 function breakPart(p){
   if(!p||p.fragment||!parts.includes(p))return
   const {body:b,size,id}=p
   world.removeBody(b)
   parts.splice(parts.indexOf(p),1)
   const slab=id%5===4
   const counts=slab?[4,1,4]:[1,4,1]
   const dims=size.map((s,i)=>s/counts[i])
   for(let x=0;x<counts[0];x++)for(let y=0;y<counts[1];y++)for(let z=0;z<counts[2];z++){
     const local=new Vec3(...[x,y,z].map((n,i)=>(n+.5)*dims[i]-size[i]/2))
     const pos=b.pointToWorldFrame(local)
     if(!slab) pos.x+=(y%2?1:-1)*.45
     const chip=add(id,dims.map(v=>v*(slab?.985:.83)),pos.toArray(),true).body
     chip.quaternion.copy(b.quaternion)
     b.getVelocityAtWorldPoint(pos,chip.velocity)
     chip.angularVelocity.copy(b.angularVelocity)
     if(!slab){
       const side=y%2?1:-1
       chip.velocity.x+=side*1.6
       chip.velocity.z+=Math.sign(pos.z)*2.1
       chip.angularVelocity.x=side*2
     }else{
       chip.velocity.x+=.32*local.x
       chip.velocity.z+=.32*local.z
       chip.angularVelocity.z=local.x*.25
     }
   }
   parts.forEach(p=>p.body.wakeUp())
 }
 function save(){
   return parts.map(({id,size,fragment,body:b})=>({id,size,fragment,position:b.position.toArray(),
     rotation:b.quaternion.toArray(),v:b.velocity.toArray(),w:b.angularVelocity.toArray(),sleep:b.sleepState===Body.SLEEPING}))
 }
 return {parts,breakPart,save,step:()=>world.step(dt)}
}

