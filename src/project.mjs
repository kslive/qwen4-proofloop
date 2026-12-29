// Load a new operator-defined synthetic project. Only explicitly named artifacts enter a model context.
import fs from 'node:fs'
import {join,resolve} from 'node:path'
import {isDeepStrictEqual as same} from 'node:util'
import {hash} from './stations.mjs'
import {select,queryBuild} from './query.mjs'
import {suite,execute,validateSource,stackExt} from './check.mjs'
import {contrast} from './evidence.mjs'

const guard=(ok,msg)=>{if(!ok)throw Error(msg)}
const plain=x=>x!==null&&typeof x==='object'&&!Array.isArray(x)
const str=x=>typeof x==='string'&&x.trim().length>0&&x.isWellFormed()&&!x.includes('\0')
const only=(x,keys)=>plain(x)&&Object.keys(x).every(k=>keys.includes(k))
const slug=s=>str(s)&&/^[a-z0-9][a-z0-9-]{0,62}$/.test(s)
const pathParts=s=>{
 guard(str(s)&&s.length<=1024&&!/[\u0000-\u001f\u007f\\:]/.test(s),'invalid-artifact-name')
 const parts=s.split('/')
 guard(parts.every(p=>p&&p.trim()===p&&!p.startsWith('.')&&!p.endsWith('.')&&p!=='__proto__'&&Buffer.byteLength(p)<=240),'unsafe-artifact-component')
 return parts
}
const canonical=p=>p.normalize('NFC').toLowerCase()
function rootDir(project){
 const base=resolve(project)
 const node=fs.lstatSync(base)
 guard(node.isDirectory()&&!node.isSymbolicLink(),'project-directory-required')
 return fs.realpathSync(base)
}
const inspect=path=>{
 try{return fs.lstatSync(path)}catch(e){if(e.code==='ENOENT')return null;throw e}
}
function load(base,id,optional=false,identities=new Set()){
 const segments=pathParts(id)
 let path=base
 for(const [index,s] of segments.entries()){
  path=join(path,s)
  const st=inspect(path)
  if(!st&&optional)return null
  guard(st&&!st.isSymbolicLink(),'missing-or-linked-artifact')
  if(index!==segments.length-1){guard(st.isDirectory(),'non-directory-parent');continue}
  guard(st.isFile()&&st.nlink===1,'regular-file-required')
  const fd=fs.openSync(path,fs.constants.O_RDONLY|fs.constants.O_NOFOLLOW|fs.constants.O_NONBLOCK)
  try{
   const a=fs.fstatSync(fd,{bigint:true})
   guard(a.isFile()&&a.nlink===1n&&a.size<=64n*1024n*1024n&&Number(a.dev)===st.dev&&Number(a.ino)===st.ino&&fs.realpathSync(path).startsWith(base+'/'),'file-changed')
   const key=a.dev+':'+a.ino
   guard(!identities.has(key),'file-alias')
   identities.add(key)
   const bytes=fs.readFileSync(fd)
   const b=fs.fstatSync(fd,{bigint:true})
   guard(a.size===BigInt(bytes.length)&&a.mtimeNs===b.mtimeNs&&a.ctimeNs===b.ctimeNs,'file-changed')
   const s=new TextDecoder('utf-8',{fatal:true,ignoreBOM:true}).decode(bytes)
   guard(!s.includes('\0'),'binary-artifact')
   return s
  }finally{fs.closeSync(fd)}
 }
 throw Error('missing-artifact')
}
function inputCases(stack,items){
 guard(Array.isArray(items)&&items.length>0&&items.every(x=>only(x,['input','expected'])&&Object.hasOwn(x,'input')&&Object.hasOwn(x,'expected')),'invalid-cases')
 for(const {input} of items){
  if(stack==='swift'||stack==='kt')guard(Array.isArray(input)&&input.length>0&&input.every(s=>typeof s==='string'&&!/[\n\r\t]/.test(s)),'expected-command-array')
  if(stack==='rn')guard(plain(input)&&plain(input.init)&&Array.isArray(input.ops),'expected-interactions')
 }
}
export function loadProject(directory){return open(directory,false)}
export function loadBrief(directory){return open(directory,true)}
function open(directory,brief){
 const base=rootDir(directory)
 const identities=new Set()
 const m=JSON.parse(load(base,brief?'brief.json':'proofloop.json',false,identities))
 if(brief){
  guard(plain(m)&&m.format==='proofloop/brief-1'&&!Object.hasOwn(m,'checks')&&!Object.hasOwn(m,'audit'),'invalid-brief')
  m.format='proofloop/1'
  if(m.contract===undefined)m.contract='Use the user request and named files. Do not invent missing facts.'
 }
 guard(only(m,['format','synthetic','id','request','update','contract','inputs','outputs','checks','audit','stack'])&&m.format==='proofloop/1'&&m.synthetic===true,'expected-synthetic-proofloop-1')
 guard(slug(m.id)&&str(m.request)&&str(m.contract)&&(m.update===undefined||str(m.update)),'invalid-project-brief')
 const stack=m.stack??'artifact',code=Object.hasOwn(stackExt,stack)
 guard(stack==='artifact'||code,'unsupported-project-stack')
 guard(Array.isArray(m.inputs)&&plain(m.outputs)&&Object.keys(m.outputs).length>0,'explicit-files-required')
 const names=['proofloop.json',...(brief?['brief.json','assessment.json']:[]),...m.inputs,...Object.keys(m.outputs)]
 const folded=new Set()
 for(const path of names){pathParts(path);const key=canonical(path);guard(!folded.has(key),'file-alias');folded.add(key)}
 for(const key of folded){
  const parts=key.split('/')
  for(let i=1;i<parts.length;i++)guard(!folded.has(parts.slice(0,i).join('/')),'nested-file-conflict')
 }
 for(const kind of Object.values(m.outputs))guard(['json','text','source'].includes(kind)&&code===(kind==='source'),'unsupported-output-kind')
 const readOnly=Object.fromEntries(m.inputs.map(p=>[p,load(base,p,false,identities)]))
 const files=Object.fromEntries(Object.entries(m.outputs).map(([p,k])=>[p,load(base,p,true,identities)??(k==='json'?'null':'')]))
 const accept=(p,s)=>{
  guard(Object.hasOwn(files,p)&&typeof s==='string'&&s.isWellFormed()&&!s.includes('\0'),'invalid-artifact')
  if(m.outputs[p]==='json')JSON.parse(s)
  if(code)validateSource(stack,p,s)
 }
 for(const [p,s] of Object.entries(files))accept(p,s)
 const contractId=hash(['contract-v1',m.id,stack,m.request,m.update??null,m.contract,readOnly,m.outputs,files])
 if(brief){
  const origin=hash(['brief-1',m,files,readOnly])
  return {id:m.id,contractId,origin,request:m.request,update:m.update??null,contract:m.contract,
   stack,outputs:{...m.outputs},files,readOnly,compile:rules=>{
    guard(Array.isArray(rules)&&rules.length>0,'empty-draft')
    return compile(rules,rules,origin)
   }}
 }
 return compile(m.checks,m.audit,null)
 function compile(publicChecks,privateChecks,origin){
 for(const group of [publicChecks,privateChecks]){
  guard(Array.isArray(group)&&group.length>0,'empty-verification')
  const ids=new Set()
  for(const item of group){
   guard(plain(item)&&slug(item.id)&&!ids.has(item.id),'unique-check-names-required')
   ids.add(item.id)
   if(only(item,['id','path','equals'])&&Object.hasOwn(item,'equals')){
    guard(str(item.path)&&Object.hasOwn(files,item.path)&&(m.outputs[item.path]==='json'||typeof item.equals==='string'),'invalid-exact-check')
   }else if(only(item,['id','sql'])&&str(item.sql)){
    guard(queryBuild(),'query-tool-required')
   }else if(code&&only(item,['id','cases'])&&item.cases)inputCases(stack,item.cases)
   else throw Error('unsupported-validation')
  }
  if(code)guard(group.some(item=>item.cases),'code-needs-runnable-cases')
 }
 const meta={name:m.id,request:m.request,update:m.update??null,contract:m.contract+'\nOutput formats '+JSON.stringify(m.outputs),files,readOnly,
  required:publicChecks.map(v=>v.id),finalChecks:privateChecks.map((_,i)=>'holdout-'+(i+1))}
 const spec=origin?hash([origin,meta,publicChecks]):hash([m,meta])
 const paths=Object.keys(files)
 function sources(current){
  guard(same(Object.keys(current).sort(),[...paths].sort()),'file-set-changed')
  for(const p of paths)accept(p,current[p])
 }
 async function evaluate(current,final){
  sources(current)
  const start=Date.now(),rev=hash(current)
  const data=Object.entries({...readOnly,...current}).map(([path,content])=>({path,content,writable:Object.hasOwn(files,path)}))
  const checks=[],proof=[],notes=[],observed=[]
  let count=0,passed=0
  for(const [i,rule] of (final?privateChecks:publicChecks).entries()){
   const id=final?meta.finalChecks[i]:rule.id
   let ok=false,n=1,p=0,detail=''
   if(rule.cases){
    const r=await suite(stack,current,rule.cases.map(q=>({name:id,x:q.input,y:q.expected})),{blind:final})
    ok=r.pass;n=r.count;p=r.passed
    if(!final&&r.observed)observed.push(...r.observed)
    if(!final&&!ok){
     proof.push(...r.failures.map(contrast).filter(Boolean))
     detail=r.ok?JSON.stringify(r.failures[0]):r.error
    }
   }else if(rule.sql){
    try{
     const answer=select(data,rule.sql)
     ok=answer.columns.length===1&&answer.rows.length===1&&answer.rows[0][0]===1
    }catch{detail='predicate could not read the current files'}
    p=+ok
   }else{
    const v=current[rule.path]
    ok=same(m.outputs[rule.path]==='json'?JSON.parse(v):v,rule.equals)
    if(!final&&!ok)detail='expected '+JSON.stringify(rule.equals).slice(0,480)
    p=+ok
   }
   checks.push({id,spec,hash:rev,ok})
   count+=n;passed+=p
   if(!final)notes.push(id+' '+p+'/'+n+(detail?' '+detail.slice(0,1000):''))
  }
  return {spec,hash:rev,sealed:true,fresh:final,checks,pass:checks.every(x=>x.ok),count,passed,stage:'project',
    ...(!final&&observed.length?{observed}:{}),ms:Date.now()-start,note:notes.join('\n'),proof:proof.slice(0,3)}
 }
 const a={id:m.id,contractId,spec,meta,accept,verify:f=>evaluate(f,false),audit:f=>evaluate(f,true)}
 if(code)a.probe=async(f,inputs)=>{
  sources(f)
  inputCases(stack,inputs.map(input=>({input,expected:null})))
  const r=await execute(stack,f,inputs)
  return {spec,hash:hash(f),observed:r.ok?{outputs:r.out}:{stage:r.stage,error:r.error}}
 }
 if(origin)a.modelChecks=true
 return {a,stack}
 }
}

// Publish the exact verified bytes in a fresh private destination. Never write into source.
export function deliver(directory,state,verdict){
 guard(!state.modelChecks,'model-rules-cannot-release')
 return writeBundle(directory,state,verdict,false)
}
export function deliverConfirmed(directory,state,verdict){
 const proof=verdict.independent
 guard(state.modelChecks===true&&verdict.gate?.reason==='independently-verified'&&
  proof?.authority==='operator'&&proof.bound===true&&proof.candidate===state.spec&&
  proof.spec!==state.spec&&proof.hash===state.hash&&proof.open?.pass&&proof.audit?.pass&&proof.audit.fresh&&
  [proof.open,proof.audit].every(r=>r.hash===state.hash&&r.spec===proof.spec&&r.sealed),'independent-approval-required')
 return writeBundle(directory,state,verdict,false)
}
export function keepCandidate(directory,state,verdict){
 guard(state.modelChecks===true,'model-checks-required')
 return writeBundle(directory,state,verdict,true)
}
export function checkBundle(dir,state){
 guard(state.frozen&&state.hash===hash(state.files),'unverified-state')
 const expected=Object.keys(state.files)
 for(const p of expected)pathParts(p)
 const out=rootDir(dir)
 const found=[]
 function visit(parent,rel){
  for(const e of fs.readdirSync(parent,{withFileTypes:true})){
   guard(!e.isSymbolicLink()&&(e.isDirectory()||e.isFile()),'unexpected-delivery-object')
   const name=rel?rel+'/'+e.name:e.name
   if(e.isFile())found.push(name)
   else visit(join(parent,e.name),name)
  }
 }
 visit(out,'')
 guard(same(found.map(canonical).sort(),expected.map(canonical).sort()),'delivery-file-set-changed')
 guard(hash(Object.fromEntries(expected.map(p=>[p,load(out,p)])))===state.hash,'delivery-content-changed')
 return expected.length
}
function writeBundle(directory,state,verdict,candidate){
 guard(state.frozen&&state.stop==='freeze'&&!state.waiting&&!state.batch&&state.hash===hash(state.files)&&
   state.spec===verdict.spec&&state.hash===verdict.hash&&state.pin===verdict.pin&&
   verdict.gate?.action===(candidate?'candidate':'accept')&&verdict.hidden?.pass&&verdict.hidden.fresh&&
   verdict.hidden.hash===state.hash&&verdict.hidden.spec===state.spec,'verified-delivery-required')
 const base=rootDir(directory),target=join(base,candidate?'candidate':'delivery')
 const expected=Object.keys(state.files)
 for(const p of expected)pathParts(p)
 const verify=dir=>checkBundle(dir,state)
 if(!inspect(target)){
  const stage=fs.mkdtempSync(join(base,'.delivery-'))
  try{
   for(const [p,s] of Object.entries(state.files)){
    const parts=pathParts(p)
    fs.mkdirSync(join(stage,...parts.slice(0,-1)),{recursive:true,mode:0o700})
    fs.writeFileSync(join(stage,p),s,{flag:'wx',mode:0o600})
   }
   verify(stage)
   fs.renameSync(stage,target)
  }finally{fs.rmSync(stage,{recursive:true,force:true})}
 }
 verify(target)
 return expected.length
}
