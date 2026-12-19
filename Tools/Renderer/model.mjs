import {createShot} from './shot.mjs'
import {chipShape} from './chip.mjs'
import {layout,hull} from './fracture.mjs'
import {World,Body,Box,Vec3,LockConstraint} from 'cannon-es'
export const dt=1/120,gravity=9.81,density=2.4 // metres, seconds, tonnes, kN
// Effective mass at a contact includes the freedom to rotate around the centre.
function inverseMassAt(body,r,n){
 const lever=r.cross(n)
 return body.invMass+lever.dot(body.invInertiaWorld.vmult(lever))
}
export function impactEnergy(contact){
 const speed=Math.max(0,contact.getImpactVelocityAlongNormal())
 const {bi,bj,ri,rj,ni}=contact
 const inverse=inverseMassAt(bi,ri,ni)+inverseMassAt(bj,rj,ni)
 return inverse ? .5*speed*speed/inverse : 0
}
export function createRange(saved,seed=saved?.seed??Math.floor(Math.random()*4294967296)){
 const stats={peak:saved?.peak??0},impacts=new Map()
 const world=new World({gravity:new Vec3(0,-gravity,0),allowSleep:true})
 world.solver.iterations=24
 world.defaultContactMaterial.friction=.65
 world.defaultContactMaterial.restitution=.02
 world.addBody(new Body({shape:new Box(new Vec3(100,.5,100)),position:new Vec3(0,-.5,0)}))
 const parts=[], joints=[], plans=new Map([4,9,14].map(id=>[id,layout(seed,id)]))
 function add(id,size,position,fragment=false,cell,chip,piece){
   const wedge=fragment?chipShape(chip,piece):null
   const tile=plans.get(id)?.[cell],volume=wedge?wedge.volume:tile?tile.area*.3:size.reduce((a,b)=>a*b)
   const body=new Body({allowSleep:false,linearDamping:0,mass:volume*density,shape:fragment?wedge.shape:tile?hull(tile):new Box(new Vec3(...size.map(x=>x/2))),
     position:new Vec3(...position),sleepSpeedLimit:.12,sleepTimeLimit:1,angularDamping:.015})
   world.addBody(body)
   const part={id,size,body,fragment,cell,chip,piece,tile}
   body.addEventListener('collide',({contact})=>{
     const energy=impactEnergy(contact)
     stats.peak=Math.max(stats.peak,energy)
     if(!tile||energy<1)return
     const r=contact.bi===body?contact.ri:contact.rj
     const point=body.vectorToLocalFrame(r)
     for(const e of tile.edges){
       if(!e.joint||e.joint.state===2)continue
       const d=Math.hypot(point.x+tile.x-e.mx,point.z+tile.z-e.mz)
       const local=energy/(1+d*d)
       impacts.set(e.joint,Math.max(impacts.get(e.joint)||0,local))
     }
   })
   parts.push(part)
   return part
 }
 if(saved){
   for(const p of saved.parts){
     const item=add(p.id,p.size,p.position,p.fragment,p.cell,p.chip,p.piece), body=item.body
     body.quaternion.set(...p.rotation)
     body.updateInertiaWorld(true)
     body.velocity.set(...p.v)
     body.angularVelocity.set(...p.w)
     
   }
 }else for(let i=0;i<15;i++){
   const y=Math.floor(i/5)*3.3,j=i%5
   if(j===4){
     for(const t of plans.get(i))add(i,null,[t.x,y+3.15,t.z],false,t.cell)
   }
   else add(i,[.6,3,.6],[j&1?3.7:-3.7,y+1.5,j&2?2.7:-2.7])
 }
 // Each joint starts stiff. After cracking, the remaining steel yields in bending.
 function connect(a,b,edge,state=0){
   const c=new LockConstraint(a.body,b.body)
   c.collideConnected=false
   c.pivotA.set(edge.mx-a.tile.x,0,edge.mz-a.tile.z)
   c.pivotB.set(edge.mx-b.tile.x,0,edge.mz-b.tile.z)
   // Rest axes belong to the original slab, even after loading a bent joint.
   for(const side of ['A','B']){
     c['x'+side].set(1,0,0)
     c['y'+side].set(0,1,0)
     c['z'+side].set(0,0,1)
   }
   const joint={a,b,edge,c,state:0,strength:Math.max(.42,Math.min(1.6,edge.length/1.8))}
   edge.joint=joint
   b.tile.edges.find(e=>e.other===a.cell).joint=joint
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
     eq.setSpookParams(j.strength*(state?(rotation?350:1800):(rotation?22000:120000)),4,dt)
     eq.maxForce=state?j.strength*(rotation?5:56):1e6
     eq.minForce=-eq.maxForce
   })
 }
 for(const p of parts)if(p.cell!==undefined){
   for(const edge of p.tile.edges)if(edge.other>p.cell){
     const next=parts.find(q=>q.id===p.id&&q.cell===edge.other)
     connect(p,next,edge,saved?.states[joints.length])
   }
 }
 if(saved&&saved.states.length!==joints.length)throw Error('Invalid joint count')
 // A sleeping body acts as an immovable anchor in a constraint. Re-evaluate
 // the entire structure on load, including old snapshots with stale sleep flags.
 function breakPart(p){
   if(!p||p.piece!==undefined||!parts.includes(p))return
   const {body:b,id}=p
   if(p.fragment){
     for(const block of parts.filter(q=>q.id===id&&q.fragment&&q.piece===undefined)){
       const parent=block.body,origin=chipShape(block.chip).offset
       world.removeBody(parent)
       parts.splice(parts.indexOf(block),1)
       for(let i=0;i<8;i++){
         const local=chipShape(block.chip,i).offset.vsub(origin)
         const pos=parent.pointToWorldFrame(local)
         const bit=add(id,null,pos.toArray(),true,undefined,block.chip,i).body
         bit.quaternion.copy(parent.quaternion)
         bit.updateInertiaWorld(true)
         parent.getVelocityAtWorldPoint(pos,bit.velocity)
         bit.angularVelocity.copy(parent.angularVelocity)
         // The second click applies a crushing impulse. Opposite halves
         // separate with zero net linear impulse about the parent centroid.
         const impulse=parent.vectorToWorldFrame(new Vec3(local.x*8,0,local.z*8+(i&4?2.3:-2.3)))
         bit.velocity.vadd(impulse,bit.velocity)
       }
     }
   }else if(p.cell!==undefined){
     for(const j of joints)if((j.a===p||j.b===p)&&j.state<2)change(j,j.state+1)

   }else{
     world.removeBody(b)
     parts.splice(parts.indexOf(p),1)
     for(let y=0;y<4;y++){
       const pos=b.pointToWorldFrame(chipShape(y).offset)
       const chip=add(id,[.6,.75,.6],pos.toArray(),true,undefined,y).body
       chip.quaternion.copy(b.quaternion)
       b.getVelocityAtWorldPoint(pos,chip.velocity)
       chip.angularVelocity.copy(b.angularVelocity)
     }
   }
   parts.forEach(p=>p.body.wakeUp())
 }
 function save(){
   return {seed,peak:stats.peak,states:joints.map(j=>j.state),parts:parts.map(({id,size,cell,chip,piece,fragment,body:b})=>({id,size,cell,chip,piece,fragment,position:b.position.toArray(),
     rotation:b.quaternion.toArray(),v:b.velocity.toArray(),w:b.angularVelocity.toArray()}))}
 }
 const shot=createShot(world,parts,joints,breakPart,change,dt)
 function step(){
   const event=shot.tick()
   impacts.clear()
   // Only loose debris resting directly on the fixed ground may sleep.
   // A moving floor can lose its supports even if the debris itself is still.
   for(const {body,piece} of parts)if(piece!==undefined){
     if(body.aabbNeedsUpdate)body.updateAABB()
     body.allowSleep=body.aabb.lowerBound.y<=.005
     if(!body.allowSleep&&body.sleepState!==Body.AWAKE)body.wakeUp()
   }
   world.step(dt)
   for(const j of joints){
     if(j.state===2)continue
     const {a:{body:a},b:{body:b},c}=j
     const gap=a.pointToWorldFrame(c.pivotA).distanceTo(b.pointToWorldFrame(c.pivotB))
     const bend=a.vectorToWorldFrame(Vec3.UNIT_Y).distanceTo(b.vectorToWorldFrame(Vec3.UNIT_Y))
     j.bend=bend;j.gap=gap
     // Gameplay thresholds: an impact assists cracking only if the seam deforms.
     const shock=(impacts.get(j)||0)/j.strength
     if(!j.state && (bend>.024||gap>.045||(shock>6&&bend>.009)))change(j,1)
     else if(j.state===1 && (gap>.115||bend>.28||(shock>18&&bend>.12)))change(j,2)
   }
   return event
 }
 return {parts,joints,stats,breakPart,save,step,shot}
}
