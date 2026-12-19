import * as T from 'three'

// Erode only the broken edges. The collision hulls stay simple boxes.
export function concrete(p,joints){
 const geo=new T.BoxGeometry(2.8,.3,6.4/3,16,2,16)
 const v=geo.attributes.position
 for(let i=0;i<v.count;i++){
   const x=v.getX(i),z=v.getZ(i),y=v.getY(i)
   for(const j of joints){
     if(!j.state || (p!==j.a&&p!==j.b))continue
     const sign=p===j.a?1:-1,along=j.axis===0?x:z
     if(Math.abs(along-sign*(j.axis===0?1.4:3.2/3))>.001)continue
     const seed=(j.axis===0?z:x)*135+y*51+p.cell*11
     const depth=.075+.05*Math.sin(seed)+.028*Math.cos(seed*3)
     v.setComponent(i,j.axis,along-sign*depth)
   }
 }
 geo.computeVertexNormals()
 return geo
}

export function makeSteel(scene){
 const steel=new T.InstancedMesh(new T.CylinderGeometry(1,1,1,7),
   new T.MeshStandardMaterial({color:0xa75432,roughness:.73}),36*6*4)
 steel.frustumCulled=false
 scene.add(steel)
 const rod=new T.Object3D(),up=new T.Vector3(0,1,0)
 function segment(a,b){
   const d=b.clone().sub(a)
   rod.position.lerpVectors(a,b,.5)
   rod.scale.set(.024,d.length(),.024)
   rod.quaternion.setFromUnitVectors(up,d.normalize())
   rod.updateMatrix()
   steel.setMatrixAt(steel.count++,rod.matrix)
 }
 return function update(joints,inspect){
   steel.count=0
   for(const {a,b,axis,state} of joints){
     if(!state&&!inspect)continue
     for(let i=0;i<6;i++){
       const offset=(i-2.5)*(axis===0?.34:.44)
       function anchor(p,d){
         const point=axis===0?new T.Vector3(d,-.065,offset):new T.Vector3(offset,-.065,d)
         return point.applyQuaternion(p.body.quaternion).add(p.body.position)
       }
       const half=axis===0?1.4:3.2/3
       const left=anchor(a,half-.22),right=anchor(b,.22-half)
       if(inspect){
         segment(anchor(a,0),left)
         segment(right,anchor(b,0))
       }
       if(state<2){
         const mid=left.clone().lerp(right,.5)
         if(state)mid.y-=.035
         segment(left,mid);segment(mid,right)
       }else{
         segment(left,anchor(a,half+.09+.04*Math.sin(i)))
         segment(right,anchor(b,-half-.11+.05*Math.cos(i)))
       }
     }
   }
   steel.instanceMatrix.needsUpdate=true
 }
}
