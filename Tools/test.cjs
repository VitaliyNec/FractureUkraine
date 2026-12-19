const assert = require('node:assert/strict')
const fs = require('node:fs')
const vm = require('node:vm')
const resolve = require('../Preview/model')
for(let i=0;i<32768;i++){
  let expected=i
  let supported=true
  for(let j=0;j<15;j+=5){
    if(!supported)expected|=31<<j
    const posts=[0,1,2,3].filter(p=>!(i&(1<<(j+p))))
    supported=supported && posts.length>=2 && !(i&(16<<j))
    if(!supported) expected|=16<<j
  }
  assert.equal(resolve(i),expected)
  assert.equal(resolve(expected),expected)
}
const elements={}, storage=new Map()
const context={resolveDamage:resolve,document:{querySelector:s=>elements[s]??={}},localStorage:storage}
storage.getItem=storage.get.bind(storage)
storage.setItem=storage.set.bind(storage)
vm.runInNewContext(fs.readFileSync('Preview/index.html','utf8').split('<script>')[1].split('</script>')[0],context)
const count=()=>elements.svg.innerHTML.match(/data-id=/g)?.length??0
assert.equal(count(),15)
for(const id of [0,1,2])elements.svg.onclick({target:{closest:()=>({dataset:{id}})}})
assert.equal(count(),1)
elements['#save'].onclick()
elements['#reset'].onclick()
assert.equal(count(),15)
elements['#load'].onclick()
assert.equal(count(),1)
console.log('PASS 32768 browser model states, simulated clicks, save, reset and load')
