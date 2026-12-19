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

