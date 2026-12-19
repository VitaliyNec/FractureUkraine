function resolveDamage(mask) {
  for (let base=0; base<15; base+=5) {
    let supports=0
    for(let i=base;i<base+4;i++) if(!(mask & (1<<i))) supports++
    if(supports<2 || (mask & (1<<(base+4))))
      return mask | (32767 & ~((1<<(base+4))-1))
  }
  return mask
}
if(typeof module!=='undefined') module.exports=resolveDamage
