import assert from 'node:assert/strict'
import {createRange} from './model.mjs'
import {Scene,Vector3} from 'three'
import {tankView} from './tank.mjs'
const tank=tankView(new Scene())
function run(target,expected){
 const r=createRange(null,42)
 const origin=tank.fire(new Vector3(...target))
 const mass=()=>r.parts.reduce((sum,p)=>sum+p.body.mass,0)
 const before=mass()
 assert.ok(r.shot.launch(origin,target))
 assert.ok(!r.shot.launch(origin,target))
 let hits=0
 for(let i=0;i<360;i++){
   const event=r.step()
   if(event){
     hits++
     assert.equal(event.id,expected)
     assert.ok(i>0)
   }
 }
 assert.equal(hits,1)
 assert.ok(!r.shot.flight)
 assert.ok(Math.abs(mass()-before)<1e-7)
 assert.ok(r.parts.every(p=>Number.isFinite(p.body.position.y)))
 const cracks=r.joints.filter(j=>j.state>0).length
 const ruptures=r.joints.filter(j=>j.state===2).length
 console.log('Contact',expected,'cracks',cracks,'ruptures',ruptures)
 if(expected===4){
   assert.ok(ruptures>0)
   assert.ok(r.parts.some(p=>p.id===4&&p.body.position.y<.5))
   assert.ok(r.parts.every(p=>p.id!==14||p.body.position.y>9))
 }
 if(expected===3)assert.equal(r.parts.filter(p=>p.id===3&&p.piece!==undefined).length,32)
 if(expected===undefined)assert.equal(cracks,0)
}
run([0,3.15,3.1],4)
run([3.7,1.5,2.7],3)
run([24,20,15],undefined)

