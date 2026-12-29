// Public evidence only. A past receipt identifies bytes to inspect, never a verdict to reuse.
import {hash} from './stations.mjs'
const guard=(ok,msg)=>{if(!ok)throw Error(msg)}
const plain=v=>v&&typeof v==='object'&&!Array.isArray(v)
const eligible=t=>t.guided&&t.arm==='full'&&t.updated
const valid=t=>eligible(t)&&t.tests?.sealed===true&&!t.tests.fresh&&t.tests.spec===t.spec&&t.tests.hash===t.hash
function index(t){
 const v=t.tests
 const rows=v.checks.filter(r=>r.spec===t.spec&&r.hash===t.hash&&t.required.includes(r.id))
 // Stable ordinals are supplied only for immutable, open examples. A test
 // authored by the model can change with the workspace, so it has no ordinal.
 return [...rows.map(x=>['group',x.id,x.ok]),...(v.observed??[]).map(x=>['case',x.id,x.ok])]
  .filter(x=>typeof x[1]==='string'&&typeof x[2]==='boolean')
}
export function remember(t,frame){
 if(!valid(t))return
 const seen=t.revisions??=[]
 const evidence=index(t),paths=Object.fromEntries(Object.entries(t.files).map(([k,v])=>[k,hash(v)]))
 if(seen.some(r=>r.hash===t.hash&&hash(r.evidence)===hash(evidence)))return
 seen.push({id:'R'+t.testRuns,frame,hash:t.hash,evidence,paths})
}
function delta(t,entry,now){
 const lost=[],gained=[]
 for(const [kind,id,ok] of entry.evidence){
  const key=kind+' '+id
  if(now.has(key)&&now.get(key)!==ok)(ok?lost:gained).push(key)
 }
 const changed=Object.keys(entry.paths).filter(p=>Object.hasOwn(t.files,p)&&hash(t.files[p])!==entry.paths[p])
 return {id:entry.id,lost,gained,changed}
}
export function regression(t){
 if(!valid(t)||t.tests.pass||!t.revisions?.length)return ''
 const now=new Map(index(t).map(([kind,id,ok])=>[kind+' '+id,ok]))
 const all=t.revisions.filter(r=>r.hash!==t.hash).map(r=>delta(t,r,now)).filter(r=>r.lost.length)
 if(!all.length)return ''
 all.sort((a,b)=>b.lost.length-a.lost.length||a.gained.length-b.gained.length||a.changed.length-b.changed.length)
 const short=x=>x.length>10?[...x.slice(0,10),'and '+(x.length-10)+' more']:x
 const rows=all.slice(0,3).map(r=>({id:r.id,wasPassingNowFails:short(r.lost),newlyPassing:short(r.gained),changed:short(r.changed)}))
 return 'Some open checks regressed, even if the total improved. Evidence only. '+JSON.stringify(rows)+
  '\nUse {"compare":"'+rows[0].id+'"} to inspect the first difference in each file. Keep new fixes. If appropriate, {"restore":{"from":"'+rows[0].id+'","paths":'+JSON.stringify(rows[0].changed.slice(0,1))+'}} replaces only the named files and runs new checks.'
}

function checked(t,entry,log){
 const old=log.frame(entry.frame)
 guard(old&&valid(old)&&old.hash===entry.hash&&hash(old.files)===entry.hash&&
  old.pin===t.pin&&old.model===t.model&&old.spec===t.spec&&old.arm===t.arm&&
  !!old.modelChecks===!!t.modelChecks&&hash(old.brief)===hash(t.brief)&&
  hash(old.required)===hash(t.required)&&hash(index(old))===hash(entry.evidence)&&
  hash(old.revisions?.find(x=>x.id===entry.id)??null)===hash(entry),'mismatched-revision')
 return old.files
}
function fragment(path,then,now){
 let i=0
 while(i<then.length&&then[i]===now[i])i++
 if(i&&i<then.length&&/[\uD800-\uDBFF]/.test(then[i-1]))i--
 const start=Math.max(0,i-120)
 return {path,offsetUTF16:i,line:then.slice(0,i).split('\n').length,
  previous:then.slice(start,i+220),current:now.slice(start,i+220)}
}
export function recover(a,t,v,log,apply){
 guard(valid(t)&&plain(v)&&Object.keys(v).length===1,'expected one operation on a verified workspace')
 const compare=Object.hasOwn(v,'compare')
 const id=compare?v.compare:v.restore?.from
 const entry=t.revisions?.find(x=>x.id===id)
 guard(!!entry&&entry.hash!==t.hash,'choose a different checked revision in this run')
 const old=checked(t,entry,log)
 const paths=Object.keys(old).filter(p=>Object.hasOwn(a.meta.files,p)&&Object.hasOwn(t.files,p)&&old[p]!==t.files[p])
 if(compare){
  const diff=paths.map(p=>fragment(p,old[p],t.files[p]))
  t.submitted=false;t.summary=''
  return 'Untrusted file differences, '+id+' to current. '+JSON.stringify(diff)
 }
 const request=v.restore
 guard(plain(request)&&Object.keys(request).length===2&&Array.isArray(request.paths)&&request.paths.length>0&&
  new Set(request.paths).size===request.paths.length&&request.paths.every(p=>typeof p==='string'&&paths.includes(p)),
  'restore needs distinct, changed, writable paths and a revision from this task')
 const changes=request.paths.map(path=>({path,content:old[path]}))
 const msg=apply(changes)
 ;(t.restores??=[]).push({call:t.calls,from:id,before:t.hash,after:hash(t.files),paths:request.paths})
 return 'Restored from '+id+'. Rechecking. '+msg
}
