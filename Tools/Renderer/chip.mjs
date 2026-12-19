import {ConvexPolyhedron,Vec3} from 'cannon-es'

// Integrate the linear thickness of each oblique slice to locate its centroid.
// A second hit divides each slice in two along each local axis.
export function chipShape(index,piece){
 const low=[0,.91,-.79,.86][index],high=[.91,-.79,.86,0][index]
 const fine=piece!==undefined
 const half=fine?.15:.3
 const x0=fine?(piece&1?half:-half):0
 const z0=fine?(piece&2?half:-half):0
 const start=fine&&piece&4?.5:0,end=start+(fine?.5:1)
 const thickness=.75+(high-low)*x0
 const x=x0+(high-low)*half*half/(3*thickness)
 const level=(u,t)=>-.375+low*u+t*(.75+(high-low)*u)
 const y=level(x,(start+end)/2)
 const vertices=[]
 for(const t of [start,end])for(const [dx,dz] of [[-half,-half],[half,-half],[half,half],[-half,half]]){
   const u=x0+dx
   vertices.push(new Vec3(u-x,level(u,t)-y,dz))
 }
 if(fine)for(const v of vertices)v.scale(.90,v)
 const faces=[[0,1,2,3],[7,6,5,4],[0,4,5,1],[1,5,6,2],[2,6,7,3],[3,7,4,0]]
 return {shape:new ConvexPolyhedron({vertices,faces}),offset:new Vec3(x,(index-1.5)*.75+y,z0),
   volume:4*half*half*thickness*(end-start)}
}

