import {createRange} from './model.mjs'
for(const seed of [1,42,87645,678234489,37009812,3456789999,987654321,17777]){
 const r=createRange(null,seed)
 r.parts.forEach(p=>p.body.wakeUp())
 function run(n){
   for(let i=0;i<n;i++)r.step()
   return [r.joints.filter(j=>j.state).length,r.joints.filter(j=>j.state===2).length,(r.parts.filter(p=>p.id===14).reduce((a,p)=>a+p.body.position.y*p.tile.area,0)/53.76).toFixed(2)].join('/')
 }
 const hit=id=>r.breakPart(r.parts.find(p=>p.id===id))
 console.log(seed,run(180),(hit(2),run(120)),(hit(3),run(480)))
}
