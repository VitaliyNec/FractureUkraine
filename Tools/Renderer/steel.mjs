import * as T from 'three'
import {randomFor} from './fracture.mjs'

// Both faces share a perimeter while intact. A damaged seam loses small
// wedges of cover independently on each side, exposing rough cross sections.
export function concrete(p){
 const {x,z,edges}=p.tile,vertices=[],colors=[]
 const rand=randomFor((x*13915+z*72681)|0)
 const top=[0,.15,0],base=[0,-.15,0]
 const tri=(a,b,c,tone)=>{
   vertices.push(...a,...b,...c)
   for(let k=0;k<3;k++)colors.push(tone,tone,tone)
 }
 const rim=[]
 for(const [i,e] of edges.entries()){
   const [u,v]=e.start,[s,t]=e.end
   const n=Math.max(1,Math.ceil(e.length/.095))
   for(let k=0;k<n;k++){
     const damage=Math.max(e.joint?.state||0,k?0:edges[(i+edges.length-1)%edges.length].joint?.state||0)
     const a=u+(s-u)*k/n-x,b=v+(t-v)*k/n-z
     function point(y){
       const inset=damage?(.014+.074*rand())*(damage===2?1.5:1):0
       const scale=1-Math.min(.28,inset/Math.hypot(a,b))
       return [a*scale,y,b*scale]
     }
     rim.push([point(.15),point((rand()-.5)*.12),point(-.15),e.joint?.state])
   }
 }
 for(let i=0;i<rim.length;i++){
   const [a,b,c,state]=rim[i],[d,e,f]=rim[(i+1)%rim.length]
   tri(top,d,a,1);tri(base,c,f,1)
   const shade=()=>state?.32+.48*rand():.9
   tri(a,d,b,shade());tri(b,d,e,shade())
   tri(b,e,c,shade());tri(c,e,f,shade())
 }
 const geo=new T.BufferGeometry()
 geo.setAttribute('position',new T.Float32BufferAttribute(vertices,3))
 geo.setAttribute('color',new T.Float32BufferAttribute(colors,3))
 geo.computeVertexNormals()
 return geo
}

// Clip a continuous reinforcing grid against each physical piece. Keep the
// joint at each crossing so severed bars follow their own side of the crack.
function grid(p){
 const bars=[]
 for(const axis of [0,1]){
   const extent=axis===0?4.2:3.2
   for(let line=-extent+.16;line<extent;line+=.37){
     const hits=[]
     for(const e of p.tile.edges){
       const a=e.start[axis],b=e.end[axis]
       if((a<=line)===(b<=line))continue
       const t=(line-a)/(b-a)
       const x=e.start[0]+t*(e.end[0]-e.start[0]),z=e.start[1]+t*(e.end[1]-e.start[1])
       hits.push({x,z,j:e.joint})
     }
     if(hits.length===2)bars.push(hits)
   }
 }
 return bars
}

export function makeSteel(scene){
 const steel=new T.InstancedMesh(new T.CylinderGeometry(1,1,1,6),
   new T.MeshStandardMaterial({color:0xb36137,roughness:.73}),4096)
 steel.frustumCulled=false
 scene.add(steel)
 const rod=new T.Object3D(),up=new T.Vector3(0,1,0)
 function segment(a,b){
   const d=b.clone().sub(a)
   rod.position.lerpVectors(a,b,.5)
   rod.scale.set(.023,d.length(),.023)
   rod.quaternion.setFromUnitVectors(up,d.normalize())
   rod.updateMatrix()
   steel.setMatrixAt(steel.count++,rod.matrix)
 }
 function pos(p,h){
   return new T.Vector3(h.x-p.tile.x,-.052,h.z-p.tile.z)
     .applyQuaternion(p.body.quaternion).add(p.body.position)
 }
 return function update(parts,inspect){
   steel.count=0
   for(const p of parts){
     if(!p.tile)continue
     p.bars??=grid(p)
     for(const [a,b] of p.bars){
       if(!inspect&&!a.j?.state&&!b.j?.state)continue
       const left=pos(p,a),right=pos(p,b)
       segment(left,right)
       for(const h of [a,b]){
         const j=h.j
         if(!j?.state)continue
         const end=h===a?left:right
         if(j.state===1&&p===j.a){
           const other=pos(j.b,h)
           const mid=end.clone().lerp(other,.5)
           mid.y-=.035
           segment(end,mid);segment(mid,other)
         }else if(j.state===2){
           const d=end.clone().sub(h===a?right:left).normalize()
           const tip=end.clone().addScaledVector(d,.11+.065*Math.sin(h.x*37+h.z*13))
           const bend=tip.clone().addScaledVector(d,.075)
           bend.y-=.08*Math.cos(11*h.x+8*h.z)
           segment(end,tip);segment(tip,bend)
         }
       }
     }
   }
   steel.instanceMatrix.needsUpdate=true
 }
}
