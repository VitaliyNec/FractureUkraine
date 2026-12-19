import {ConvexPolyhedron,Vec3} from 'cannon-es'
export function randomFor(seed){
 let n=seed>>>0
 return ()=>{
   n=(Math.imul(1664525,n)+1013904223)>>>0
   return n/4294967296
 }
}
function clip(poly,dx,dz,limit){
 const result=[]
 for(let i=0;i<poly.length;i++){
   const [x,z]=poly[i],[u,v]=poly[(i+1)%poly.length]
   const a=x*dx+z*dz-limit,b=u*dx+v*dz-limit
   if(a<=0)result.push([x,z])
   if((a<=0)!==(b<=0))result.push([x+(u-x)*a/(a-b),z+(v-z)*a/(a-b)])
 }
 return result
}
export function layout(seed,id){
 const rand=randomFor(seed^Math.imul(id,0x9e3779b9))
 const sites=[],count=13+Math.floor(rand()*4)
 while(sites.length<count){
   const x=7.96*(rand()-.5),z=5.96*(rand()-.5)
   if(sites.every(([u,v])=>Math.hypot(u-x,v-z)>.96))sites.push([x,z])
 }
 return sites.map(([x,z],cell)=>{
   let poly=[[-4.2,-3.2],[4.2,-3.2],[4.2,3.2],[-4.2,3.2]]
   for(const [u,v] of sites){
     if(u===x&&v===z)continue
     poly=clip(poly,u-x,v-z,(u*u+v*v-x*x-z*z)/2)
   }
   let area=0,cx=0,cz=0
   const edges=poly.map(([a,b],i)=>{
     const [c,d]=poly[(i+1)%poly.length],cross=a*d-b*c
     area+=cross/2;cx+=cross*(a+c);cz+=cross*(b+d)
     const mx=(a+c)/2,mz=(b+d)/2
     const other=sites.findIndex(([u,v],k)=>k!==cell&&
       Math.abs((u-mx)**2+(v-mz)**2-(x-mx)**2-(z-mz)**2)<1e-7)
     return {start:[a,b],end:[c,d],mx,mz,other,length:Math.hypot(c-a,d-b)}
   })
   return {cell,poly,edges,area,x:cx/(6*area),z:cz/(6*area)}
 })
}
export function hull(tile){
 const vertices=[],faces=[],n=tile.poly.length
 for(const y of [-.15,.15])for(const [x,z] of tile.poly)
   vertices.push(new Vec3((x-tile.x)*.997,y,(z-tile.z)*.997))
 faces.push(tile.poly.map((_,i)=>i),tile.poly.map((_,i)=>2*n-1-i))
 for(let i=0;i<n;i++){
   const k=(i+1)%n
   faces.push([i,i+n,k+n,k])
 }
 return new ConvexPolyhedron({vertices,faces})
}
