// A deliberately small operator-owned adapter. JSON only, no code execution.
// The runtime does not know the schema, filenames or the acceptance checks.
import {hash} from '../src/stations.mjs'
import {isDeepStrictEqual as equal} from 'node:util'

export function manifest(){
 const id='postcards'
 const meta={
  request:'Build a JSON dispatch list grouped by destination from the supplied ledger. Exclude canceled orders.',
  update:'Also suppress orders already delivered. Preserve source order within each destination. Never send anything.',
  files:{'manifest.json':'{}'},
  readOnly:{'orders.json':JSON.stringify([
   {id:34,to:'East',state:'open'},{id:18,to:'South',state:'delivered'},
   {id:25,to:'South',state:'open'},{id:13,to:'East',state:'canceled'},
   {id:10,to:'East',state:'open'}])},
  contract:'Return a map from destination to its nonempty array of order ids. Use numbers, no extra fields.',
  required:['destinations','numeric','count'],finalChecks:['order','inclusion','no-dispatch']
 }
 const spec=hash(['postcards-v1',meta])
 function accept(p,source){
  if(p!=='manifest.json')throw Error('unknown file')
  const value=JSON.parse(source)
  if(value===null||typeof value!=='object'||Array.isArray(value))throw Error('expected map')
 }
 const check=(files,final)=>{
  const version=hash(files)
  const data=JSON.parse(files['manifest.json'])
  const ids=Object.values(data).flat()
  const flags=final?
   [equal(data,{East:[34,10],South:[25]}),equal([...ids].sort((a,b)=>a-b),[10,25,34]),equal(Object.keys(files),['manifest.json'])]:
   [equal(Object.keys(data).sort(),['East','South']),ids.every(Number.isSafeInteger),ids.length===3]
  const checks=(final?meta.finalChecks:meta.required).map((id,i)=>({id,ok:flags[i],hash:version,spec}))
  const passed=flags.filter(Boolean).length
  return {hash:version,spec,sealed:true,fresh:final,checks,pass:passed===flags.length,passed,count:flags.length,
    note:checks.map(({id,ok})=>id+' '+(ok?'OK':'FAIL')).join(', '),stage:'schema',ms:0}
 }
 return {id,spec,meta,accept,verify:files=>check(files,false),audit:files=>check(files,true)}
}
