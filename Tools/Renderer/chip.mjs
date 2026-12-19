import {ConvexPolyhedron,Vec3} from 'cannon-es'

// Oblique fracture planes partition the post without losing volume.
// Integrate the linear thickness across its width to get each centroid.
export function chipShape(index){
 const low=[0,.91,-.79,.86][index],high=[.91,-.79,.86,0][index]
 const x=(high-low)*.03/.75,y=(low+high)*x/2
 const vertices=[]
 for(const side of [-1,1])for(const [u,v] of [[-.3,-.3],[.3,-.3],[.3,.3],[-.3,.3]])
   vertices.push(new Vec3(u-x,side*.375+(side<0?low:high)*u-y,v))
 const faces=[[0,1,2,3],[7,6,5,4],[0,4,5,1],[1,5,6,2],[2,6,7,3],[3,7,4,0]]
 return {shape:new ConvexPolyhedron({vertices,faces}),offset:new Vec3(x,(index-1.5)*.75+y,0)}
}
