import assert from 'node:assert/strict'
import {createRange} from './model.mjs'
function run(ids){
 const r=createRange()
 const plate=id=>r.parts.find(p=>p.id===id).body
 for(const id of ids){
   r.breakPart(r.parts.find(p=>p.id===id))
   for(let i=0;i<120;i++)r.step()
 }
 const snapshot=JSON.parse(JSON.stringify(r.save()))
 assert.deepEqual(createRange(snapshot).save(),snapshot)
 for(let i=0;i<600;i++)r.step()
 assert.ok(r.parts.every(p=>p.body.position.y>0))
 assert.equal(r.parts.length,15+ids.length*3)
 assert.equal(r.parts.filter(p=>p.id%5===4).length,3)
 return plate(14).position.y
}
assert.ok(run([2])>9)
assert.ok(run([0,3])>9)
assert.ok(run([2,3])<5)
assert.ok(run([0,1,2])<5)
const r=createRange()
r.breakPart(r.parts.find(p=>p.id===14))
assert.equal(r.parts.filter(p=>p.fragment).length,16)
console.log('PASS stability, gravity, contacts, debris, snapshot round trip')
