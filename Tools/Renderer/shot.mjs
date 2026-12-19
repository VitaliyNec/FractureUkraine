import {Vec3,RaycastResult} from 'cannon-es'

// Fictional range effect. Time and intensity are tuned for a readable animation.
export function createShot(world,parts,joints,breakPart,change,dt){
 let flight=null
 const hit=new RaycastResult()
 function launch(origin,target){
   if(flight)return false
   const position=new Vec3(...origin)
   const direction=new Vec3(...target).vsub(position)
   if(direction.normalize()<.01)return false
   flight={position,direction,distance:0}
   return true
 }
 function impact(part,point,dir){
   if(!part)return
   if(!part.tile&&part.piece===undefined){
     if(!part.fragment)breakPart(part)
     breakPart(parts.find(q=>q.id===part.id))
   }
   for(const j of joints){
     if(j.state===2)continue
     const d=j.a.body.pointToWorldFrame(j.c.pivotA).distanceTo(point)
     if(j.a===part||j.b===part||d<1.15)change(j,2)
     else if(d<2.25&&j.state===0)change(j,1)
   }
   for(const p of parts){
     const b=p.body
     b.wakeUp()
     const delta=b.position.vsub(point),d=delta.normalize()
     const direct=p===part
     const weight=Math.max(direct?.65:0,1-d/3.5)
     if(!weight)continue
     const impulse=delta.scale(3).vadd(dir.scale(direct?2:5))
     impulse.scale(weight*Math.min(1.8,b.mass),impulse)
     const lever=direct?point.vsub(b.position):new Vec3()
     b.applyImpulse(impulse,lever)
   }
 }
 function tick(){
   if(!flight)return null
   const {position,direction}=flight
   const distance=dt*23
   const next=position.vadd(direction.scale(distance))
   hit.reset()
   if(world.raycastClosest(position,next,{},hit)){
     const part=parts.find(p=>p.body===hit.body)
     const point=hit.hitPointWorld.clone()
     impact(part,point,direction)
     flight=null
     return {point:point.toArray(),id:part?.id}
   }
   flight.distance+=distance
   flight.position=next
   if(flight.distance>50){flight=null;return {miss:true}}
   return null
 }
 return {launch,tick,get flight(){return flight}}
}

