import assert from 'node:assert/strict'
import {createRange} from './model.mjs'

// An older paused snapshot can have sleeping bodies even after contact is lost.
const saved=createRange(null,42).save()
for(const part of saved.parts)part.sleep=true
const missing=new Set([7,11,13])
saved.parts=saved.parts.filter(p=>!missing.has(p.id))
const r=createRange(saved)
function height(range){
 const tiles=range.parts.filter(p=>p.id===14 && p.tile.x>1)
 return tiles.reduce((sum,p)=>sum+p.body.position.y,0)/tiles.length
}
const run=(range,n)=>{for(let i=0;i<n;i++)range.step()}
run(r,120)
console.log('Unsupported right edge after 1s:',height(r))
assert.ok(height(r)<8.5,'unsupported roof stayed suspended')
const live=createRange(null,42)
run(live,260)
assert.ok(height(live)>9.6)
for(const id of [7,11,13]){
 for(let hit=0;hit<2;hit++){
   live.breakPart(live.parts.find(p=>p.id===id))
   run(live,35)
 }
 run(live,100)
}
run(live,180)
console.log('Right edge after column hits:',height(live))
assert.ok(height(live)<8.5)
console.log('PASS unsupported roof after load and repeated hits')
