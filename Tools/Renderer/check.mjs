import assert from 'node:assert/strict'
import {createRange} from './model.mjs'
import {makeSteel,concrete} from './steel.mjs'
import {Scene} from 'three'
import {layout} from './fracture.mjs'
for(let seed=0;seed<100;seed++){
 const tiles=layout(seed,4)
 assert.ok(Math.abs(tiles.reduce((s,t)=>s+t.area,0)-53.76)<1e-6)
 assert.ok(new Set(tiles.map(t=>t.poly.length)).size>1)
 for(const t of tiles){
   assert.ok(t.area>0)
   for(const e of t.edges)if(e.other!==-1)assert.ok(tiles[e.other].edges.some(h=>h.other===t.cell))
 }
}
const range=createRange(null,42)
const advance=n=>{for(let i=0;i<n;i++)range.step()}
const hit=id=>range.breakPart(range.parts.find(p=>p.id===id))
const roof=range.parts.find(p=>p.id===14&&p.cell===4)
range.parts.forEach(p=>p.body.wakeUp())
advance(300)
assert.ok(range.joints.every(j=>!j.state))
assert.ok(roof.body.position.y>9.6)
hit(2)
advance(120)
assert.ok(roof.body.position.y>9)
hit(3)
let bent=false,cracked=false
for(let i=0;i<600;i++){
 range.step()
 bent ||=range.joints.some(j=>j.state===1&&j.bend>.12)
 cracked ||=range.joints.some(j=>j.state===1)
}
assert.ok(cracked&&bent)
assert.ok(range.joints.some(j=>j.state===2))
assert.ok(roof.body.position.y<5)
assert.ok(range.parts.every(p=>p.body.position.y>0))
assert.equal(range.parts.length,18+range.parts.filter(p=>p.tile).length)
const saved=JSON.parse(JSON.stringify(range.save()))
const restored=createRange(saved)
assert.deepEqual(JSON.parse(JSON.stringify(restored.save())),saved)
assert.deepEqual(restored.parts.map(p=>p.tile?.poly),range.parts.map(p=>p.tile?.poly))
const scene=new Scene()
makeSteel(scene)(restored.parts,true)
assert.ok(scene.children[0].count>100&&scene.children[0].count<=4096)
for(const p of restored.parts.filter(p=>p.cell!==undefined)){
 const geo=concrete(p,restored.joints)
 assert.ok(geo.attributes.position.array.every(Number.isFinite))
}
const demo=createRange(null,321)
const center=demo.parts.find(p=>p.id===14&&p.cell===4)
const neighbors=center.tile.edges.filter(e=>e.joint).length
demo.breakPart(center)
assert.equal(demo.joints.filter(j=>j.state===1).length,neighbors)
demo.breakPart(center)
assert.equal(demo.joints.filter(j=>j.state===2).length,neighbors)
console.log('PASS stable frame, bending, cracking, rupture, collapse, snapshot, geometry and local damage')

import {gravity,dt} from './model.mjs'
const test=createRange(null,867)
const post=test.parts.find(p=>p.id===2)
const before=post.body.mass
test.breakPart(post)
const chips=test.parts.filter(p=>p.id===2)
assert.ok(Math.abs(chips.reduce((m,p)=>m+p.body.mass,0)-before)<1e-10)
assert.ok(chips.every(p=>p.body.velocity.length()===0))
for(const axis of ['x','y','z']){
 const centre=chips.reduce((s,p)=>s+p.body.position[axis]*p.body.mass,0)/before
 assert.ok(Math.abs(centre-post.body.position[axis])<1e-10)
}
assert.ok(demo.parts.every(p=>p.body.velocity.length()===0))
function drop(height){
 const r=createRange(null,21)
 const b=r.parts.find(p=>p.id===10).body
 b.position.set(17,height+1.5,0)
 b.aabbNeedsUpdate=true
 for(let i=0;i<60;i++)r.step()
 const t=60*dt
 assert.ok(Math.abs(-b.velocity.y-gravity*t)<1e-6)
 assert.ok(Math.abs(height+1.5-b.position.y-.5*gravity*t*t)<.025)
 for(let i=0;i<150;i++)r.step()
 return r.stats.peak
}
const low=drop(2),high=drop(8)
console.log('Peak contact energy in kJ, 2 m and 8 m:',low,high)
assert.ok(low>0 && high/low>3.7 && high/low<4.3)
console.log('PASS free fall, conserved column mass and centre, no artificial impulse, impact scaling')
test.breakPart(chips[1])
const bits=test.parts.filter(p=>p.id===2)
assert.equal(bits.length,32)
assert.ok(bits.every(p=>p.piece!==undefined))
assert.ok(Math.abs(bits.reduce((s,p)=>s+p.body.mass,0)-before)<1e-10)
for(const axis of ['x','y','z']){
 assert.ok(Math.abs(bits.reduce((s,p)=>s+p.body.mass*p.body.velocity[axis],0))<1e-10)
}
const reload=createRange(JSON.parse(JSON.stringify(test.save())))
assert.equal(reload.parts.filter(p=>p.piece!==undefined).length,32)
for(let i=0;i<300;i++)reload.step()
const heights=reload.parts.filter(p=>p.id===2).map(p=>p.body.position.y)
console.log('Highest debris centre after second hit',Math.max(...heights))
assert.ok(Math.max(...heights)<1.5)
console.log('PASS second hit, mass, momentum, reload and clearance')
