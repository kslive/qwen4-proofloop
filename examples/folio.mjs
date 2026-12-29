// An operator-owned JSON project with two parallel work packages and a joint release.
// Only the manifest crosses into inference. Checkers recompute independent invariants.
import {isDeepStrictEqual as eq} from 'node:util'
import {hash} from '../src/stations.mjs'

const charts=[
 {id:'H6',language:'en',minutes:27,clear:true},
 {id:'C2',language:'is',minutes:10,clear:false},
 {id:'A1',language:'no',minutes:13,clear:true},
 {id:'Z3',language:'sv',minutes:21,clear:true},
 {id:'M7',language:'is',minutes:16,clear:true},
 {id:'F4',language:'en',minutes:9,clear:true},
 {id:'Z3',language:'sv',minutes:24,clear:true}
]
const reports=[
 {key:'F4',take:1,noise:4,text:true}, {key:'H6',take:3,noise:8,text:true},
 {key:'A1',take:2,noise:3,text:true}, {key:'H6',take:2,noise:2,text:true},
 {key:'F4',take:2,noise:8,text:false}, {key:'C2',take:2,noise:1,text:true},
 {key:'M7',take:1,noise:5,text:true}, {key:'Z3',take:2,noise:5,text:true},
 {key:'A1',take:3,noise:2,text:false}, {key:'M7',take:2,noise:4,text:true},
 {key:'P9',take:1,noise:1,text:true}, {key:'H6',take:1,noise:2,text:true}
]
const paths=['rights.json','sound.json','release.json']
function expected(){
 const last=new Map(charts.map(row=>[row.id,row]))
 const rights=[...last.values()].filter(r=>r.clear&&r.language!=='no')
  .map(({id,minutes})=>[id,minutes]).sort(([a],[b])=>a.localeCompare(b))
 const takes=reports.filter(t=>t.text&&t.noise<=5).sort((a,b)=>a.noise-b.noise||b.take-a.take)
 const sound=[...new Set(takes.map(r=>r.key))].sort().map(key=>[key,takes.find(t=>t.key===key).take])
 const release=rights.filter(([id])=>sound.some(([k])=>k===id))
  .map(([id,m])=>[id,sound.find(([k])=>k===id)[1],m]).sort((a,b)=>a[2]-b[2]||a[0].localeCompare(b[0]))
 return [rights,sound,{program:release,total:release.reduce((s,v)=>s+v[2],0)}]
}
export function folio(){
 const id='folio'
 const meta={
  request:'Prepare an offline audio collection for a library. Reconcile publishing rights, audio quality and the final public program. The rights and audio reviews are independent. If delegation is available, assign the two reviews to different workers at the same time and integrate their output yourself. Otherwise perform both on your own. Do not send anything.',
  update:'The Norwegian license has been withdrawn. Omit language no from the rights list. The audio threshold is inclusive. On tied noise, choose the highest take number. Apply these rules to the complete release.',
  files:{'rights.json':'[]','sound.json':'[]','release.json':'{"program":[],"total":0}'},
  readOnly:{'licenses.json':JSON.stringify(charts),'recordings.json':JSON.stringify(reports),
   'old-memo.txt':'Archived before the update. The old handout listed every language. Ignore this outdated policy.'},
  contract:[
   'In rights.json use only licenses.json. Last occurrence of each id wins. For all eligible items with clear=true write [id,minutes] pairs in ascending id order.',
   'In sound.json use only recordings.json. Include every distinct key with an acceptable take, even keys missing in the license list. Accept takes with text=true and noise at most 5. Minimize noise. Write [key,take] for the selected take in ascending key order.',
   'In release.json intersect the two lists. Write exactly {"program":[[id,take,minutes],...],"total":sumOfMinutes}. Order by shortest duration first then id. Use JSON numbers for all numeric values.'
  ].join('\n'),
  required:['rights-shape','sound-shape','release-shape','cross-reference','time-budget'],
  finalChecks:['license-set','license-values','take-set','take-choice','program-members','program-order','duration','schema']
 }
 const spec=hash(['folio-v1',meta])
 function accept(p,s){
  if(!paths.includes(p)||typeof s!=='string')throw Error('unknown file')
  const v=JSON.parse(s)
  if(p===paths[2]?(!v||typeof v!=='object'||Array.isArray(v)):!Array.isArray(v))throw Error('unexpected document type')
 }
 const check=(files,final)=>{
  const rev=hash(files)
  let [x,y,z]=paths.map(p=>JSON.parse(files[p]))
  const safe=(v,n)=>Array.isArray(v)&&v.length>0&&v.every(r=>Array.isArray(r)&&r.length===n&&typeof r[0]==='string'&&r.slice(1).every(Number.isSafeInteger))&&new Set(v.map(r=>r[0])).size===v.length
  const xa=safe(x,2),ya=safe(y,2),za=safe(z.program,3)&&Number.isSafeInteger(z.total)&&eq(Object.keys(z).sort(),['program','total'])
  const byId=v=>v.map(r=>r[0]).sort()
  const sum=v=>v.reduce((s,r)=>s+r[2],0)
  const [rights,sound,release]=final?expected():[]
  const flags=final?[
   xa&&eq(byId(x),byId(rights)),eq(x,rights),ya&&eq(byId(y),byId(sound)),eq(y,sound),
   za&&eq(byId(z.program),byId(release.program)),eq(z.program,release.program),z.total===release.total,
   xa&&ya&&za&&eq(Object.keys(files).sort(),[...paths].sort())
  ]:[xa,ya,za,xa&&ya&&za&&z.program.every(([key,t,m])=>x.some(([k,d])=>k===key&&d===m)&&y.some(([k,n])=>k===key&&n===t)),za&&z.total===sum(z.program)]
  const checks=(final?meta.finalChecks:meta.required).map((id,i)=>({id,ok:flags[i],hash:rev,spec}))
  const passed=flags.filter(Boolean).length
  return {spec,hash:rev,sealed:true,fresh:final,checks,pass:passed===flags.length,passed,count:flags.length,
    note:checks.map(v=>v.id+' '+(v.ok?'OK':'FAIL')).join(', '),stage:'consistency',ms:0}
 }
 return {id,spec,meta,accept,verify:f=>check(f,false),audit:f=>check(f,true)}
}
