// Self-contained software task. The driver owns the case generators and reference.
// Inference sees only the manifest, file contents and diagnostics for the open cases.
import {hash} from '../src/stations.mjs'
import {suite,validateSource} from '../src/check.mjs'
import {isDeepStrictEqual as same} from 'node:util'

const files={
 'src/windows.mjs':'export function windows(events) { return [] }\n',
 'src/queue.mjs':'export function queue(revisions) { return [] }\n',
 'src/main.mjs':"import {windows} from './windows.mjs'\nimport {queue} from './queue.mjs'\nexport function simulate(x) { return {visits:[],waiting:[],free:[]} }\n"
}
const specText=[
 'Input {events,revisions}. Times, sequence numbers, scores and durations are integers. All identifiers use ASCII uppercase letters and digits. Compare strings by JS default code-unit order. Files are ES modules with named exports. Keep every function pure and independent across calls. No external dependencies.',
 'src/windows.mjs exports windows(events). Each record [site,a,b,open] overwrites [a,b) for site with the boolean open, in input order. Initially every site is closed. Ignore a>=b. Return maximal, disjoint, nonempty [site,start,end] open spans merging adjacency, ordered by site then numeric start. Use interval boundaries, never enumerate all minutes. Endpoints are between -1,000,000,000 and 1,000,000,000 inclusive.',
 'src/queue.mjs exports queue(revisions). A record is [id,rev,site,earliest,deadline,duration,score,cancelled]. Keep the largest rev per id even if it is cancelled. Ties use the last input occurrence. Then remove cancelled jobs, nonpositive duration, and impossible jobs (earliest + duration > deadline). Return the retained 8-field rows sorted by highest score then earliest deadline then id ascending. Keep jobs for unknown sites.',
 'src/main.mjs exports simulate({events,revisions}). Use both modules. For each job in queue order schedule a single uninterrupted visit at its site, starting at the earliest available integer time >= earliest and ending <= deadline. Do not shift earlier decisions. Consume the allocated interval. For each visit append [id,site,start,end] to visits. If it cannot fit append only the id to waiting. Both arrays retain decision order. Return exactly {visits,waiting,free} with remaining open spans in windows format. Never list cancelled or invalid jobs as waiting.',
 'Open examples are illustrative, not exhaustive. All three exports are tested separately, including integration with new inputs. Only the three files marked writable may change. Local imports must use ./name.mjs. No scripts, dependencies or network. Run project checks before delivery.'
].join('\n')

// Independent endpoint partition and an occupancy sweep. No reference code is installed in the workspace.
function availability(events){
 const spans=[]
 for(const s of [...new Set(events.map(a=>a[0]))].sort()){
  const log=events.filter(([k,a,b])=>k===s&&a<b)
  const edges=[...new Set(log.flatMap(([,a,b])=>[a,b]))].sort((a,b)=>a-b)
  log.reverse()
  for(let i=1;i<edges.length;i++){
   const l=edges[i-1],r=edges[i]
   if(!log.find(([,a,b])=>a<=l&&b>=r)?.[3])continue
   const tail=spans.at(-1)
   if(tail&&tail[0]===s&&tail[2]===l)tail[2]=r
   else spans.push([s,l,r])
  }
 }
 return spans
}
function orders(rows){
 const groups=new Map()
 for(const row of rows){
  const key=row[0]
  if(!groups.has(key))groups.set(key,[])
  groups.get(key).unshift(row)
 }
 const latest=[...groups.values()].map(g=>g.sort((a,b)=>b[1]-a[1])[0])
 return latest.filter(a=>!a[7]&&a[5]>0&&a[4]-a[3]>=a[5])
  .sort((a,b)=>b[6]-a[6]||a[4]-b[4]||(a[0]<b[0]?-1:1))
}
function reference(x){
 const opens=availability(x.events)
 const visits=[],waiting=[],used=[]
 for(const [id,,site,a,b,d] of orders(x.revisions)){
  const conflicts=used.filter(e=>e[0]===site).sort((m,n)=>m[1]-n[1])
  let start
  for(const [key,l,r] of opens){
   if(key!==site)continue
   let c=Math.max(a,l)
   for(const [,p,q] of conflicts){
    if(c+d<=p)break
    if(q>c)c=q
   }
   if(c+d<=Math.min(b,r)){start=c;break}
  }
  if(start===undefined)waiting.push(id)
  else {visits.push([id,site,start,start+d]);used.push([site,start,start+d,false])}
 }
 return {visits,waiting,free:availability([...x.events,...used])}
}
function generated(seed,n,wide=false){
 let state=seed>>>0
 const roll=m=>((state=(Math.imul(state,1664525)+1013904223)>>>0)>>>8)%m
 const sites=['B','K10','K2','A','T5','D']
 const events=[],revisions=[]
 for(let i=0;i<n;i++){
  const l=roll(191)-60
  events.push([sites[roll(5)],l,l+roll(52)-3,roll(5)>1])
  const t=roll(197)-57
  const key='E'+roll(Math.max(5,Math.floor(n*0.68)))
  revisions.push([key,roll(6),sites[roll(sites.length)],t,t+roll(59),roll(18)-1,roll(7)-2,roll(6)===0])
 }
 if(wide)events.push(['K2',-1000000000,1000000000,true],['K2',-20,29,false],['B',-10,52,false])
 return {events,revisions}
}
const open=[
 {events:[],revisions:[]},
 {events:[['A',0,40,true],['A',6,10,false],['A',40,45,true],['B',11,11,true]],
  revisions:[['L',1,'A',4,15,4,9,false],['P',1,'A',10,20,7,5,false],['R',1,'B',1,5,3,7,false]]},
 {events:[['A',-9,8,true],['B',0,4,true],['A',-4,-2,false],['A',-3,0,true]],
  revisions:[['S',3,'A',-5,6,2,1,true],['S',1,'A',1,8,2,6,false],['Z',1,'B',0,3,4,8,false],['D',1,'A',-8,8,7,3,false],['D',1,'A',-6,7,1,1,false]]}
]
const faults=[
 {events:[['Q',-1000000000,1000000000,true],['Q',0,0,false]],revisions:[['A',1,'Q',0,1,1,0,false]]},
 {events:[['Q',2,9,true],['Q',9,17,true],['Q',17,12,false]],revisions:[['A',9,'Q',2,17,15,3,false]]},
 {events:[['K',1,15,true],['K',7,8,false]],revisions:[['R',1,'K',1,15,12,4,false],['L',1,'K',5,9,1,5,false]]},
 {events:[['A',0,14,true]],revisions:[['Y',3,'A',3,8,5,2,false],['X',2,'A',2,8,5,2,false],['A',9,'A',7,14,7,1,false],['B',0,'A',3,5,0,9,false]]},
 {events:[['A',0,10,true]],revisions:[['K2',2,'A',0,4,1,5,false],['K10',2,'A',0,4,1,5,false],['K1',3,'A',0,10,5,3,false],['K1',3,'A',0,5,1,3,true]]},
 {events:[],revisions:[['A',0,'XX',1,3,2,1,false],['Z',0,'XX',5,3,5,3,false]]}
]
const components={
 availability:{x:v=>v.events,y:v=>availability(v.events),driver:"export {windows as simulate} from './windows.mjs'"},
 priority:{x:v=>v.revisions,y:v=>orders(v.revisions),driver:"export {queue as simulate} from './queue.mjs'"},
 integration:{x:v=>v,y:reference}
}
export function estuary(seed){
 if(!Number.isSafeInteger(seed)||seed<0||seed>0xffffffff)throw Error('seed')
 const id='estuary'
 const meta={
  request:'Build a scheduling library for a tidal survey. When delegation is enabled, assign the actual implementation of windows.mjs and queue.mjs to two separate workers with write access to their own module. Integrate their code in main.mjs and verify the whole release yourself. When working solo, implement all three modules yourself. Deliver a working implementation for arbitrary valid inputs.',
  update:'Survey teams changed their availability at the last minute. Later events can reopen a closed region as well as close it. Visits ending exactly at the deadline are valid. Keep the revision and tie rules in the current contract.',
  contract:specText,files:{...files},readOnly:{'samples.json':JSON.stringify(open.map(input=>({input,expected:reference(input)})))},
  required:Object.keys(components),finalChecks:Object.keys(components)
 }
 const spec=hash(['estuary-v1',meta,hash(String(seed))])
 function accept(p,s){
  if(!Object.hasOwn(files,p))throw Error('unknown path')
  validateSource('js',p,s)
 }
 async function run(source,blind){
  const rev=hash(source)
  if(!same(Object.keys(source).sort(),Object.keys(files).sort()))throw Error('file set')
  for(const [k,v] of Object.entries(source))accept(k,v)
  const cases=blind?[...faults,...Array.from({length:24},(_,i)=>generated((seed+Math.imul(i,0x9e3779b9))>>>0,i===23?1250:10+i*3,i%8===0))]:[...open,generated(73,24)]
  const checks=[],notes=[],shape=[]
  let passed=0,count=0,ms=0
  for(const [name,component] of Object.entries(components)){
   const f=component.driver?{...source,'src/main.mjs':component.driver}:source
   const result=await suite('js',f,cases.map(m=>({name,x:component.x(m),y:component.y(m)})),{blind})
   checks.push({id:name,hash:rev,spec,ok:result.pass})
   passed+=result.passed;count+=result.count;ms+=result.ms
   shape.push([name,result.passed,result.count,result.stage])
   if(!blind)notes.push(name+' '+result.passed+'/'+result.count+' '+(result.ok?JSON.stringify(result.failures.slice(0,1)):result.error))
  }
  return {spec,hash:rev,sealed:true,fresh:blind,pass:checks.every(x=>x.ok),checks,stage:'test',count,passed,ms,shape,note:notes.join('\n')}
 }
 return {id,spec,meta,accept,verify:f=>run(f,false),audit:f=>run(f,true)}
}
