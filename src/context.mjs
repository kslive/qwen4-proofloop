import {execFileSync} from 'node:child_process'
import {join,dirname} from 'node:path'
import {fileURLToPath} from 'node:url'
import {digest} from './journal.mjs'
const binary=join(process.env.PROOFLOOP_BIN||join(dirname(fileURLToPath(import.meta.url)),'../build/bin'),'proofpack')
export function choose(input,tool=binary){
 try{return JSON.parse(execFileSync(tool,[],{input:JSON.stringify(input),maxBuffer:64*1024*1024,stdio:['pipe','pipe','pipe']}))}
 catch(e){throw Error(/^[a-z-]+$/.test(String(e.stderr).trim())?String(e.stderr).trim():'context-selector-failed')}
}
export const windowSize=1048576
export const units=s=>Buffer.byteLength(s,'utf8')+4
function renderIndex(names){
 let index=[]
 for(const k of names){
  if(!/^[L]\d+$/.test(k)){index.push(k);continue}
  const n=+k.slice(1),last=index.at(-1)
  if(Array.isArray(last)&&last[1]===n-1)last[1]=n;else index.push([n,n])
 }
 return index.map(v=>typeof v==='string'?v:'L'+v[0]+(v[0]===v[1]?'':'..L'+v[1])).join(', ')
}
// Pinned strings come only from the host. A summary can never modify them.
export async function pack({base,parts=[],tail='',role,system,window=windowSize,count,force=false,binary:tool}){
 const reserve=Math.max(512,Math.floor(window/10))
 let accurate=false
 const pinned=system+'\n'+base+'\n'+tail
 const measure=(s,remote)=>remote?Promise.resolve(count(s)).then(n=>n+4):Promise.resolve(units(s))
 const envelope=async use=>{
  const head=await measure(pinned,use)
  let items=[]
  for(let p of parts)items.push({id:p.id,priority:p.priority,cost:await measure(p.text,use)})
  return {window,reserve,force,pinned:head+512,parts:items}
 }
 let data=await envelope(false)
 const bytes=data.parts.reduce((n,v)=>n+v.cost,data.pinned)
 if(count&&bytes>window-reserve){data=await envelope(true);accurate=true}
 let picked=choose(data,tool)
 const ids=new Set(picked.live)
 const index=picked.archived.length?'\nАрхив. Для возврата используй recall с идентификатором или read для файла. '+renderIndex(picked.archived)+'\n':''
 const content=[base,...parts.filter(v=>ids.has(v.id)).map(v=>v.text),index,tail].filter(Boolean).join('\n')
 const final=accurate?await measure(system+'\n'+content,true):units(system+'\n'+content)
 if(final>window-reserve)throw Error('context-requires-pages')
 const {live,archived,...compact}=picked
 return {request:{role,system,user:content},receipt:{...compact,window,force,method:accurate?'backend-tokenizer':'utf8-byte-bound',final,
  pinnedHash:digest(pinned),promptHash:digest(content),archived,live:live.length,indexHash:digest(parts.map(p=>[p.id,digest(p.text)]))}}
}
export function progressView(s){
 const valid=s.tests?.hash===s.hash&&s.tests?.spec===s.spec&&s.tests?.sealed
 const ok=new Set(valid?s.tests.checks.filter(r=>r.ok&&r.hash===s.hash&&r.spec===s.spec).map(r=>r.id):[])
 return {revision:s.hash,updated:s.updated,passed:s.required.filter(k=>ok.has(k)),pending:s.required.filter(k=>!ok.has(k)),
  verified:!!valid&&s.required.every(k=>ok.has(k)),
  reviewed:s.review?.hash===s.hash&&s.review?.spec===s.spec?s.review.verdict:null,
  unsettled:s.unsettled??[],receipts:s.receipts??[]}
}
