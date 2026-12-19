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
orbit.target.set(0,4.6,0)
camera.position.set(10,10,19)
orbit.minDistance=7
orbit.maxDistance=48
orbit.maxPolarAngle=1.53
orbit.enablePan=false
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
const meshes=new Map()
let range=createRange(),paused=false,speed=1,elapsed=0,prev=performance.now(),hover=null
function sync(){
 for(const [p,m] of meshes)if(!range.parts.includes(p)){
   scene.remove(m);m.material.dispose();meshes.delete(p)
 }
 for(const p of range.parts){
   if(meshes.has(p))continue
   const m=new T.Mesh(cube,new T.MeshStandardMaterial({color:p.id%5===4?0xb1c5cc:0xe79845}))
   m.scale.set(...p.size)
   m.castShadow=m.receiveShadow=true
   m.add(new T.LineSegments(edges,line))
   m.userData.part=p
   scene.add(m);meshes.set(p,m)
 }
}
const ray=new T.Raycaster()
function pick(e){
 const rect=canvas.getBoundingClientRect()
 ray.setFromCamera({x:2*(e.clientX-rect.left)/rect.width-1,y:1-2*(e.clientY-rect.top)/rect.height},camera)
 return ray.intersectObjects([...meshes.values()],false)[0]?.object.userData.part
}
let start
canvas.addEventListener('pointerdown',e=>{start=[e.clientX,e.clientY]})
canvas.addEventListener('pointermove',e=>{
 hover=e.buttons?null:pick(e)
 canvas.style.cursor=hover&&!hover.fragment?'pointer':'grab'
})
canvas.addEventListener('pointerleave',()=>hover=null)
canvas.addEventListener('click',e=>{
 if(!start||Math.hypot(e.clientX-start[0],e.clientY-start[1])>5)return
 const p=pick(e)
 if(!p||p.fragment)return
 range.breakPart(p);sync()
 out.textContent=paused?'Нажмите «Продолжить» для запуска физики.':(p.id%5===4?'Плита разбита':'Колонна разбита')+' · этаж '+(1+Math.floor(p.id/5))
})
function setPause(on){
 paused=on;$('#pause').textContent=on?'Продолжить':'Пауза'
}
$('#slow').onclick=e=>{
 speed=speed===1?.25:1
 e.target.setAttribute('aria-pressed',speed!==1)
}
$('#pause').onclick=()=>setPause(!paused)
$('#reset').onclick=()=>{
 range=createRange();sync();orbit.reset();setPause(false);out.textContent='Каркас восстановлен'
}
const key='fracture.range.v2'
$('#save').onclick=()=>{
 try{localStorage.setItem(key,JSON.stringify(range.save()));out.textContent='Положение и скорость всех деталей сохранены'}
 catch{out.textContent='Хранилище браузера недоступно'}
}
$('#load').onclick=()=>{
 try{
   const data=JSON.parse(localStorage.getItem(key))
   if(!Array.isArray(data)||!data.length)throw Error()
   range=createRange(data);sync();setPause(true);out.textContent='Сцена загружена на паузе'
 }catch{out.textContent='Нет доступного сохранения версии 0.2'}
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
 while(elapsed>=dt){range.step();elapsed-=dt}
 for(const [p,m] of meshes){
   m.position.copy(p.body.position);m.quaternion.copy(p.body.quaternion)
   m.material.emissive.setHex(p===hover&&!p.fragment?0x785311:0)
 }
 const html=[2,1,0].map(f=>{
   const plate=range.parts.find(p=>p.id===f*5+4&&!p.fragment)
   const height=plate?.body.position.y
   const value=plate?height.toFixed(2).replace('.',',')+' м':'разбита'
   return '<div>Плита '+(f+1)+' · высота центра<b>'+value+'</b></div>'
 }).join('')
 if(html!==last){$('#rows').innerHTML=html;last=html}
 render.render(scene,camera)
 requestAnimationFrame(frame)
}
sync();requestAnimationFrame(frame)
