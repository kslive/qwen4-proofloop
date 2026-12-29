export function random(seed){
 let x=seed>>>0
 return n=>{
  x+=0x6d2b79f5
  let v=x
  v=Math.imul(v^v>>>15,v|1)
  v^=v+Math.imul(v^v>>>7,v|61)
  return ((v^v>>>14)>>>0)%n
 }
}
export function shuffled(r,list){
 const a=list.slice()
 for(let n=list.length;n>1;n--){let j=r(n);[a[n-1],a[j]]=[a[j],a[n-1]]}
 return a
}
export const asText=obj=>Object.fromEntries(Object.entries(obj).map(([k,v])=>[k,typeof v==='string'?v:JSON.stringify(v)]))
export const rules=obj=>Object.entries(obj).map(([path,equals],i)=>({id:'artifact-'+(i+1),path,equals}))
export const predicate=(id,sql)=>({id,sql})
export const shapes=obj=>Object.entries(obj).map(([path,v],i)=>predicate('shape-'+(i+1),`SELECT json_type(content)='${Array.isArray(v)?'array':'object'}' FROM files WHERE path='${path}'`))
export function artifact(id,request,update,contract,inputs,solution,faults,opts={}){
 const outputs=Object.fromEntries(Object.keys(solution).map(k=>[k,'json']))
 const manifest={format:'proofloop/1',synthetic:true,id,request,contract,inputs:Object.keys(inputs),outputs,
  checks:opts.checks??shapes(solution),audit:opts.audit??rules(solution)}
 if(update)manifest.update=update
 return {manifest,files:asText({...inputs,...opts.initial}),reference:asText(solution),
   mutants:faults.map(m=>asText({...solution,...m})),others:(opts.others||[]).map(x=>asText({...solution,...x})),
   level:opts.level??'routine',facts:opts.facts??{},unchanged:!!opts.unchanged}
}
