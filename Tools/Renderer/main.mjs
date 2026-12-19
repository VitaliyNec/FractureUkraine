import {tankView} from './tank.mjs'
import {concrete,makeSteel} from './steel.mjs'
import * as T from 'three'
import {OrbitControls} from 'three/examples/jsm/controls/OrbitControls.js'
import {createRange,dt} from './model.mjs'
const $=s=>document.querySelector(s)
const canvas=$('canvas'), out=$('output'), scene=new T.Scene()
const render=new T.WebGLRenderer({canvas,antialias:true})
render.setPixelRatio(Math.min(devicePixelRatio,2))
render.shadowMap.enabled=true
render.shadowMap.type=T.PCFSoftShadowMap
scene.background=new T.Color(0x182126)
scene.fog=new T.FogExp2(0x182126,.016)
const camera=new T.PerspectiveCamera(40,1,.1,130)
const orbit=new OrbitControls(camera,canvas)
orbit.target.set(3,4.1,2)
camera.position.set(9,12,29)
orbit.minDistance=4
orbit.maxDistance=48
orbit.maxPolarAngle=1.53
orbit.enablePan=true
orbit.update()
orbit.saveState()
const sun=new T.DirectionalLight(0xfff1dc,2.6)
sun.position.set(-9,18,8)
sun.castShadow=true
sun.shadow.mapSize.set(2048,2048)
Object.assign(sun.shadow.camera,{left:-19,right:19,top:19,bottom:-19,far:60})
sun.shadow.normalBias=.022
scene.add(sun,new T.HemisphereLight(0xddefff,0xb9a38e,1.65))
const cube=new T.BoxGeometry(),edges=new T.EdgesGeometry(cube)
const ground=new T.Mesh(cube,new T.MeshStandardMaterial({color:0x27343c}))
ground.scale.set(160,1,160)
ground.position.y=-.51
ground.receiveShadow=true
scene.add(ground,new T.GridHelper(100,100,0x526771,0x35454b))
const line=new T.LineBasicMaterial({color:0x15232b,transparent:true,opacity:.46})
const meshes=new Map(),updateSteel=makeSteel(scene)
let inspect=false
$('#steel').onclick=e=>{
 inspect=!inspect
 e.target.setAttribute('aria-pressed',inspect)
}
let range=createRange(),paused=false,speed=1,elapsed=0,prev=performance.now(),hover=null
function chipGeometry(body){
 const {vertices,faces}=body.shapes[0]
 const geo=new T.BufferGeometry().setFromPoints(vertices)
 geo.setIndex(faces.flatMap(([a,b,c,d])=>[a,b,c,a,c,d]))
 const flat=geo.toNonIndexed()
 flat.computeVertexNormals()
 return flat
}
function sync(){
 for(const [p,m] of meshes)if(!range.parts.includes(p)){
   scene.remove(m);if(m.geometry!==cube)m.geometry.dispose();m.material.dispose();meshes.delete(p)
 }
 for(const p of range.parts){
   if(meshes.has(p))continue
   const m=new T.Mesh(p.fragment?chipGeometry(p.body):cube,new T.MeshStandardMaterial({vertexColors:!!p.tile,color:p.id%5===4?0xb1c5cc:0xe79845}))
   if(!p.tile&&!p.fragment)m.scale.set(...p.size)
   m.castShadow=m.receiveShadow=true
   if(!p.tile&&!p.fragment)m.add(new T.LineSegments(edges,line))
   m.position.copy(p.body.position);m.quaternion.copy(p.body.quaternion);m.updateMatrixWorld()
   m.userData.part=p
   scene.add(m);meshes.set(p,m)
 }
}
const ray=new T.Raycaster(),tank=tankView(scene)
let shooting=true,count=0,mouse=null,held=false,nextShot=0
const reticle=$('#reticle')
orbit.mouseButtons.RIGHT=T.MOUSE.ROTATE
orbit.mouseButtons.MIDDLE=T.MOUSE.PAN
function clearAim(){
 mouse=null;held=false;hover=null;reticle.hidden=true
 canvas.style.cursor='grab'
}
function mode(on){
 clearAim();shooting=on
 $('#mode').setAttribute('aria-pressed',on)
 $('#mode').textContent=on?'Режим · танк':'Режим · вручную'
 out.textContent=on?'Щёлкните по месту попадания.':'Щелчок повреждает деталь. Повторный дробит колонну.'
}
$('#mode').onclick=()=>mode(!shooting)
function fire(point){
 if(range.shot.flight)return
 tank.reset()
 range.shot.launch(tank.fire(point),point.toArray())
 setPause(false);count++;nextShot=performance.now()+950
 out.textContent='Выстрел '+count+' · снаряд в полёте'
}
$('#demo').onclick=()=>{
 range=createRange(null,42);tank.reset();sync();orbit.reset();elapsed=0
 speed=.25;$('#slow').setAttribute('aria-pressed',true)
 mode(true);count=0
 fire(new T.Vector3(0,3.15,3.1))
}
function pick(e){
 const rect=canvas.getBoundingClientRect()
 ray.setFromCamera({x:2*(e.clientX-rect.left)/rect.width-1,y:1-2*(e.clientY-rect.top)/rect.height},camera)
 return ray.intersectObjects([...meshes.values()],false)[0]
}
let start
const floorPlane=new T.Plane(new T.Vector3(0,1,0),0)
function aimAtMouse(){
 const rect=canvas.getBoundingClientRect()
 const x=mouse.clientX-rect.left,y=mouse.clientY-rect.top
 if(x<0||x>rect.width||y<0||y>rect.height){clearAim();return}
 const hit=pick(mouse)
 hover=hit?.object.userData.part
 const point=hit?.point??ray.ray.intersectPlane(floorPlane,new T.Vector3())
 reticle.style.left=x+'px';reticle.style.top=y+'px'
 reticle.hidden=false;reticle.dataset.hit=!!hit;reticle.dataset.busy=!!range.shot.flight
 canvas.style.cursor='none'
 if(!point||point.length()>75)return
 tank.aim(point)
 return point
}
canvas.addEventListener('pointerdown',e=>{
 start=[e.clientX,e.clientY]
 if(e.button!==0){clearAim();return}
 if(!shooting||e.pointerType==='touch')return
 // Keep the left mouse button out of OrbitControls while firing.
 e.stopImmediatePropagation()
 mouse=e;held=true
 const point=aimAtMouse()
 if(point)fire(point)
},true)
canvas.addEventListener('pointermove',e=>{
 if(e.pointerType==='touch')return
 if(!shooting){
   hover=e.buttons?null:pick(e)?.object.userData.part
   canvas.style.cursor=hover&&hover.piece===undefined?'pointer':'grab'
   return
 }
 if(e.buttons&6){clearAim();return}
 if(!(e.buttons&1))held=false
 mouse=e
})
window.addEventListener('pointerup',()=>held=false)
for(const event of ['pointercancel','pointerleave'])canvas.addEventListener(event,clearAim)
window.addEventListener('blur',clearAim)
document.addEventListener('visibilitychange',clearAim)
canvas.addEventListener('click',e=>{
 if(!start||Math.hypot(e.clientX-start[0],e.clientY-start[1])>5)return
 if(shooting&&e.pointerType!=='touch')return
 const hit=pick(e)
 if(!hit||range.shot.flight)return
 if(shooting){fire(hit.point);return}
 const p=hit.object.userData.part
 if(!p||p.piece!==undefined)return
 range.breakPart(p);hover=null;sync()
 const status=p.tile?'Повреждён участок плиты':p.fragment?'Колонна раздроблена':'Колонна расколота. Нажмите на любой её блок ещё раз'
 out.textContent=status+(paused?' · На паузе':'')
})
$("#resume").onclick=()=>setPause(false)
function setPause(on){
 $("#resume").hidden=!on;paused=on;$('#pause').textContent=on?'Продолжить':'Пауза'
}
$('#slow').onclick=e=>{
 speed=speed===1?.25:1
 e.target.setAttribute('aria-pressed',speed!==1)
}
$('#pause').onclick=()=>setPause(!paused)
$('#reset').onclick=()=>{
 range=createRange();tank.reset();count=0;sync();orbit.reset();setPause(false);out.textContent='Создан новый каркас с другим рисунком разломов'
}
const key='fracture.range.v5'
$('#save').onclick=()=>{
 if(range.shot.flight){out.textContent='Дождитесь попадания перед сохранением';return}
 try{localStorage.setItem(key,JSON.stringify(range.save()));out.textContent='Положение и скорость всех деталей сохранены'}
 catch{out.textContent='Хранилище браузера недоступно'}
}
$('#load').onclick=()=>{
 try{
   const data=JSON.parse(localStorage.getItem(key))
   if(!Array.isArray(data?.parts)||!Number.isInteger(data.seed)||!Array.isArray(data.states))throw Error()
   range=createRange(data);tank.reset();count=0;sync();setPause(true);out.textContent='Сцена загружена на паузе'
 }catch{out.textContent='Нет доступного сохранения версии 0.5'}
}
new ResizeObserver(()=>{
 const w=canvas.clientWidth,h=canvas.clientHeight
 if(!h)return
 camera.aspect=w/h;camera.updateProjectionMatrix();render.setSize(w,h,false)
}).observe(canvas)
let last=''
function frame(time){
 if(!paused)elapsed+=Math.min(.08,(time-prev)/1000)*speed
 prev=time
 while(elapsed>=dt){
   const event=range.step()
   tank.update(range.shot,event,dt)
   elapsed-=dt
   if(event){
     sync()
     out.textContent='Выстрел '+count+' · '+(event.id===undefined?'Мимо здания':
       'Попадание · '+(event.id%5===4?'плита':'колонна')+' · этаж '+(1+Math.floor(event.id/5)))
   }
 }
 for(const [p,m] of meshes){
   if(p.cell!==undefined){
     const damage=range.joints.filter(j=>j.a===p||j.b===p).map(j=>j.state).join('')
     if(m.userData.damage!==damage){
       if(m.geometry!==cube)m.geometry.dispose()
       m.geometry=concrete(p)
       m.userData.damage=damage
     }
     if(m.material.transparent!==inspect){
       m.material.transparent=inspect
       m.material.opacity=inspect?.24:1
       m.material.depthWrite=!inspect
       m.material.needsUpdate=true
     }
   }
   m.position.copy(p.body.position);m.quaternion.copy(p.body.quaternion)
   m.material.emissive.setHex(hover&&p.id===hover.id&&p.fragment&&p.piece===undefined||p===hover&&p.piece===undefined?0x785311:0)
 }
 if(shooting&&mouse){
   scene.updateMatrixWorld()
   const point=aimAtMouse()
   if(held&&point&&!paused&&time>=nextShot&&!range.shot.flight)fire(point)
 }
 updateSteel(range.parts,inspect)
 const fall=Math.max(0,...range.parts.map(p=>-p.body.velocity.y))
 const html='<div>Скорость падения · макс.<b>'+fall.toFixed(1).replace('.',',')+' м/с</b></div>'+
   '<div>Пик контакта обломков<b>'+range.stats.peak.toFixed(1).replace('.',',')+' кДж</b></div>'+
   [2,1,0].map(f=>{
   const plate=range.parts.filter(p=>p.id===f*5+4)
   const height=plate.reduce((sum,p)=>sum+p.tile.area*p.body.position.y,0)/(8.4*6.4)
   const value=height.toFixed(2).replace('.',',')+' м'
   const joints=range.joints.filter(j=>j.a.id===f*5+4)
   const cracks=joints.filter(j=>j.state>0).length
   const torn=joints.filter(j=>j.state===2).length
   return '<div>Плита '+(f+1)+' · '+value+'<b>'+(cracks?'Трещин '+cracks+' · разрывов '+torn:'Целая')+'</b></div>'
 }).join('')
 if(html!==last){$('#rows').innerHTML=html;last=html}
 render.render(scene,camera)
 requestAnimationFrame(frame)
}
sync();requestAnimationFrame(frame)
