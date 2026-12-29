// Externally declared acceptance contracts for non-code work. No script
// interpreter, no shell and no checker implementation visible to the agent.
import {hash} from '../src/stations.mjs'
import assert from 'node:assert/strict'
export const fmt=v=>JSON.stringify(v,null,2)+'\n'
export const documents=v=>Object.fromEntries(Object.entries(v).map(([k,x])=>[k,typeof x==='string'?x:fmt(x)]))
export function artifact(d){
 const {id,title,group='holdout',task,update,docs,initial,solution,check,blind,guide}=d
 const resources=documents(docs),files=documents(initial),answer=documents(solution)
 assert.deepEqual(Object.keys(files),Object.keys(answer))
 const required=Object.keys(check),finalChecks=Object.keys(blind)
 assert(required.length>=3&&finalChecks.length>=7&&new Set([...required,...finalChecks]).size===required.length+finalChecks.length)
 const meta={name:title,request:task,update,files,readOnly:resources,contract:guide+' Правки только в перечисленных выходных файлах. Валидный JSON, где путь оканчивается на .json. Применяй content целиком или old/new. Проверки оценивают артефакты, не требуют программирования.',required,finalChecks}
 function accept(p,s){
  assert(Object.hasOwn(files,p)&&typeof s==='string'&&!s.includes('\0'),'Недоступный путь или содержимое')
  if(p.endsWith('.json'))JSON.parse(s)
 }
 function evaluate(conditions,f){
  let out={},input={}
  try{
   assert.deepEqual(Object.keys(f).sort(),Object.keys(files).sort())
   for(const [k,s] of Object.entries(f)){accept(k,s);input[k]=k.endsWith('.json')?JSON.parse(s):s}
  }catch{return Object.fromEntries(Object.keys(conditions).map(k=>[k,false]))}
  for(let [k,test] of Object.entries(conditions)){
   try{out[k]=test(structuredClone(input))===true}catch{out[k]=false}
  }
  return out
 }
 const proof=Object.fromEntries(Object.entries(blind).map(([k,v])=>[k,hash(v.toString())]))
 const spec=hash([meta,proof,Object.values(check).map(f=>f.toString())])
 const plugin=({stamp})=>{
  function run(f,closed=false){
   const start=performance.now()
   const checks=evaluate(closed?blind:check,f),version=hash(f)
   const errors=Object.keys(checks).filter(k=>!checks[k])
   const count=Object.keys(checks).length,passed=count-errors.length
   return {...stamp(spec,version,checks),stage:'artifact',fresh:closed,pass:!errors.length,count,passed,
     legal:true,by:{artifact:{total:count,passed}},ms:Math.ceil(performance.now()-start),
     digest:hash(checks),note:'Проверки '+passed+'/'+count+(errors.length?'. Не прошли: '+errors.join(', '):''),failures:errors}
  }
  return {id,spec,meta,accept,verify:async f=>run(f),audit:async(f,rev)=>{assert.equal(hash(f),rev);return run(f,true)}}
 }
 async function calibrate(){
   let all={}
   for(let [name,v] of [['initial',files],['solution',answer]]){
    const summary=evaluate({...check,...blind},v)
    const total=Object.keys(summary).length,passed=Object.values(summary).filter(Boolean).length
    all[name]={total,passed,digest:hash(summary)}
    if(name==='solution')assert.equal(passed,total,'gold '+Object.keys(summary).filter(k=>!summary[k]).join(' '))
    else assert(passed<total)
   }
   return all
 }
 return {id,title,stack:'artifact',group,initial:files,solution:answer,blind:proof,resources,spec,plugin,calibrate}
}
