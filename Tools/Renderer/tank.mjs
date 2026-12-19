import * as T from 'three'
export function tankView(scene){
 const base=new T.Group(),yaw=new T.Group(),gun=new T.Group()
 scene.add(base);scene.add(yaw);yaw.add(gun)
 base.position.set(9,0,6)
 base.rotation.y=-2.1
 yaw.position.set(9,1.65,6)
 const olive=0x647359,dark=0x262f30,green=0x475541,sand=0xf7be62
 function solid(parent,geo,color,x,y,z){
   const m=new T.Mesh(geo,new T.MeshStandardMaterial({color}))
   m.position.set(x,y,z);m.castShadow=m.receiveShadow=true;parent.add(m);return m
 }
 const box=(p,c,x,y,z,w,h,d)=>solid(p,new T.BoxGeometry(w,h,d),c,x,y,z)
 for(const side of [-1,1]){
   const x=side*1.28
   box(base,dark,x,.53,0,.7,1,4.7)
   for(let i=-3;i<=3;i++){
     const wheel=solid(base,new T.CylinderGeometry(.34,.34,.76,14),green,x,.46,i*.65)
     wheel.rotation.z=Math.PI/2
   }
   for(let i=-8;i<=8;i++)box(base,0x384040,x,.99,i*.28,.76,.11,.15)
   box(base,olive,x,1.1,0,.84,.15,5)
   for(let i=-2;i<=2;i++)box(base,green,side*1.65,.92,i*.94,.09,.46,.9)
 }
 box(base,green,0,1,0,2.6,.72,4.7)
 box(base,olive,0,1.31,0,2.86,.28,4.25)
 for(let i=0;i<5;i++)box(base,dark,0,1.47,-1.9+i*.14,1.65,.04,.07)
 solid(yaw,new T.CylinderGeometry(1,1.34,.82,8),olive,0,.15,0)
 box(yaw,green,0,.16,-1,1.9,.54,1)
 solid(yaw,new T.CylinderGeometry(.45,.45,.16,12),green,.34,.62,-.23)
 box(yaw,dark,-.46,.63,.18,.42,.18,.3)
 box(yaw,sand,0,.15,-1.51,.84,.14,.03)
 box(gun,green,0,0,1,.68,.55,.64)
 for(const [z,len,r,color] of [[2.4,2.7,.12,olive],[1.6,.8,.2,green],[3.72,.23,.16,dark]]){
   solid(gun,new T.CylinderGeometry(r,r,len,12),color,0,0,z).rotation.x=Math.PI/2
 }
 function aim(point){
   const d=point.clone().sub(yaw.position).normalize()
   yaw.rotation.y=Math.atan2(d.x,d.z);gun.rotation.x=-Math.asin(d.y)

   return yaw.position.clone().addScaledVector(d,Math.min(3.86,point.distanceTo(yaw.position)*.95))
 }
 aim(new T.Vector3(0,3,3))
 const tracer=new T.Mesh(new T.SphereGeometry(.108,10,8),new T.MeshBasicMaterial({color:0xffea92}))
 tracer.scale.z=5;tracer.visible=false;scene.add(tracer)
 const flash=new T.PointLight(0xffaa45,0,9)
 scene.add(flash)
 const dust=new T.InstancedMesh(new T.IcosahedronGeometry(1,0),
   new T.MeshStandardMaterial({color:0xb5aea1,transparent:true,opacity:.45,depthWrite:false}),42)
 dust.frustumCulled=false;dust.visible=false;scene.add(dust)
 const puff=new T.Object3D()
 let age=5,recoil=0
 function fire(point){
   const start=aim(point)
   flash.position.copy(start);recoil=.24
   tracer.position.copy(start);tracer.lookAt(point)
   return start.toArray()
 }
 function reset(){
   age=5;recoil=0;gun.position.z=0;flash.intensity=0;dust.visible=tracer.visible=false
 }
 function update(shot,event,step){
   age+=step;recoil=Math.max(0,recoil-step)
   gun.position.z=-recoil
   tracer.visible=!!shot.flight
   if(shot.flight)tracer.position.copy(shot.flight.position)
   if(event?.point){age=0;flash.position.fromArray(event.point)}
   flash.intensity=age<.16?220*(1-age/.16):Math.max(0,recoil-.16)*1600
   dust.visible=age<1.6
   if(!dust.visible)return
   dust.material.opacity=.55*(1-age/1.6)
   for(let i=0;i<dust.count;i++){
     const r=(.12+Math.sqrt(age)*1.7)*(.5+.5*Math.sin(i*57))
     puff.position.copy(flash.position).add(new T.Vector3(Math.cos(i*12)*r,age*(.6+Math.sin(i)*.75),Math.sin(i*12)*r))
     puff.scale.setScalar(.07+Math.sqrt(age)*(.38+.2*Math.cos(i)))
     puff.updateMatrix();dust.setMatrixAt(i,puff.matrix)
   }
   dust.instanceMatrix.needsUpdate=true
 }
 return {fire,update,reset,aim}
}
