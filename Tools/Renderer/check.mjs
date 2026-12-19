import assert from 'node:assert/strict'
import {createRange} from './model.mjs'
import {makeSteel,concrete} from './steel.mjs'
import {Scene} from 'three'
const range=createRange()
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
assert.equal(range.parts.length,45)
const saved=JSON.parse(JSON.stringify(range.save()))
const restored=createRange(saved)
assert.deepEqual(JSON.parse(JSON.stringify(restored.save())),saved)
const scene=new Scene()
makeSteel(scene)(restored.joints,true)
assert.equal(scene.children[0].count,864)
for(const p of restored.parts.filter(p=>p.cell!==undefined)){
 const geo=concrete(p,restored.joints)
 assert.ok(geo.attributes.position.array.every(Number.isFinite))
}
const demo=createRange()
const center=demo.parts.find(p=>p.id===14&&p.cell===4)
demo.breakPart(center)
assert.equal(demo.joints.filter(j=>j.state===1).length,4)
demo.breakPart(center)
assert.equal(demo.joints.filter(j=>j.state===2).length,4)
console.log('PASS stable frame, bending, cracking, rupture, collapse, snapshot, geometry and local damage')
