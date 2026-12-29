// Project adapter. The shared loop does not import any fixture or grading code.
import {hash} from './stations.mjs'
import {contrast} from './evidence.mjs'
import {suite,execute,validateSource,show} from './check.mjs'
import {isDeepStrictEqual as equal} from 'node:util'
export const clip=(s,n)=>String(s).slice(0,n)
const stamp=(spec,version,entries)=>({spec,hash:version,sealed:true,checks:Object.entries(entries).map(([id,ok])=>({id,spec,hash:version,ok:ok===true}))})
const allPass=r=>r.checks.every(v=>v.ok)
const buildInfo=(r,b)=>r.ok?'Проверки '+r.passed+'/'+r.count+(r.pass?'':'. '+r.failures.slice(0,b).map(f=>JSON.stringify(f)).join('\n')):r.stage+' '+r.error
export function adapter(d){
 if(d.plugin)return d.plugin({stamp,hash})
 const needsTest=d.regression!==false
 const proof='tests/new.json'
 const required=['scope','compile','examples','integration',...(needsTest?['regression','reproduced']:[])]
 const finalChecks=['functional','immutable','authored-test']
 const meta={name:d.title,request:d.task,update:d.update,files:{...d.initial,...(needsTest?{[proof]:'{}'}:{})},readOnly:d.resources,
 contract: 'Проверка проекта собирает всё, выполняет примеры и интеграционные сценарии. '+(needsTest?'Для новой регрессии запиши tests/new.json как {"input":...,"expected":...} по формату tests/examples.jsonl. Нужен новый сценарий, который ломается на оригинале, проходит с правками и соответствует спецификации.':'Обязательны загрузка и выполнение существующих проверок проекта.'),
 required,finalChecks}
 const spec=hash([d.spec,meta])
 const accept=(p,s)=>{
  if(p===proof&&needsTest){if(s.length>5500)throw Error('test too large');JSON.parse(s);return}
  if(!Object.hasOwn(d.initial,p))throw Error('path outside project')
  validateSource(d.stack,p,s)
 }
 function parseTest(files){
  if(!needsTest)return null
  let t
  try{t=JSON.parse(files[proof])}catch{return null}
  if(!t||t.input==null||!Object.hasOwn(t,'expected')||JSON.stringify(t.input).length>3000||!Array.isArray(t.expected)&&d.stack!=='js')return null
  if(['swift','kt'].includes(d.stack)&&(!Array.isArray(t.input)||!t.input.length||!t.input.every(v=>typeof v==='string'&&v.length&&v.length<280&&!/[\r\n\t]/.test(v))))return null
  if(d.stack==='rn'&&(!Array.isArray(t.input.ops)||!t.input.init))return null
  if(d.visible.concat(d.more).some(r=>equal(r.x,t.input)))return null
  return {x:t.input,y:t.expected,name:'own'}
 }
 const onlyFiles=files=>Object.fromEntries(Object.keys(d.initial).map(k=>[k,files[k]]))
 const reds=new Map()
 async function originalRun(t){
   if(!t)return null
   const k=hash([spec,d.stack,d.initial,t.x])
   if(reds.has(k))return reds.get(k)
   const result=await execute(d.stack,d.initial,[t.x])
   if(result?.ok&&result.out?.length===1)reds.set(k,result)
   return result
 }
 async function verify(files){
  const rev=hash(files),f=onlyFiles(files),own=parseTest(files)
  let tests=[...d.visible.map(q=>({...q,name:'examples'})),...d.more.map(q=>({...q,name:'integration'})),...(own?[own]:[])]
  const r=await suite(d.stack,f,tests)
  let original=own&&r.ok?await originalRun(own):null
  let red=Boolean(original?.ok&&!equal(original.out[0],own.y))
  const pass=k=>r.ok&&r.by[k]?.passed===r.by[k]?.total&&r.by[k]?.total>0
  let checks={scope:d.editable.every(p=>typeof f[p]==='string')&&d.editable.some(p=>f[p]!==d.initial[p]),compile:r.ok,examples:pass('examples'),integration:pass('integration')}
  if(needsTest)Object.assign(checks,{regression:!!own&&pass('own'),reproduced:red})
  let result=stamp(spec,rev,checks)
  let note=buildInfo(r,3)
  if(needsTest){
   if(!own)note+='\nНужен новый воспроизводящий tests/new.json с input и expected.'
   else if(!red&&r.ok)note+='\nОригинал тоже прошёл новый тест либо вход некорректен. Воспроизведи настоящий дефект.'
  }
  return {...result,pass:allPass(result),count:tests.length,passed:r.passed,stage:r.stage,note:clip(note,2200),ms:r.ms,
    observed:r.observed?.filter(x=>!x.id.startsWith('own#')),proof:r.failures.map(contrast).filter(Boolean).slice(0,3)}
 }
 async function audit(files,rev){
  let t=parseTest(files),legal=!needsTest
  if(t){try{legal=(d.valid?.(t.x)??true)&&equal(d.output(t.x),t.y)}catch{legal=false}}
  // Re-run the regression on both the original and the frozen tree.
  // Never rely on a cached baseline to accept a submission.
  if(t&&legal){
    const orig=await execute(d.stack,d.initial,[t.x])
    const final=await execute(d.stack,onlyFiles(files),[t.x])
    legal=!!(orig.ok&&final.ok&&orig.out.length===1&&final.out.length===1&&!equal(orig.out[0],t.y)&&equal(final.out[0],t.y))
  }
  const r=await suite(d.stack,onlyFiles(files),d.blind,{blind:true})
  const checks=stamp(spec,rev,{functional:r.pass,immutable:hash(files)===rev,'authored-test':legal})
  return {...checks,count:r.count,fresh:true,pass:allPass(checks),passed:r.passed,by:r.by,stage:r.stage,ms:r.ms,failures:r.failures.map(v=>v.i),digest:r.digest,legal}
 }
 async function probe(files,inputs){
  if(!Array.isArray(inputs)||!inputs.length)throw Error('empty observation')
  for(const x of inputs){
   if(['swift','kt'].includes(d.stack)&&(!Array.isArray(x)||!x.length||x.some(s=>typeof s!=='string'||/[\t\r\n]/.test(s))))throw Error('use an array of command arrays without tabs or newlines')
   if(d.stack==='rn'&&(!x?.init||!Array.isArray(x.ops)))throw Error('expected init and ops')
  }
  for(const [p,s] of Object.entries(files))accept(p,s)
  const r=await execute(d.stack,onlyFiles(files),inputs)
  return {hash:hash(files),spec,observed:r.ok?{outputs:r.out}:{stage:r.stage,error:r.error}}
 }
 return {id:d.id,spec,meta,verify,accept,audit,probe}
}
