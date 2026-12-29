#!/usr/bin/env node
import fs from 'node:fs'
import {join} from 'node:path'
import {tmpdir} from 'node:os'
import {strict as assert} from 'node:assert'
import {fromBrief,verifyBrief,checkDecision} from '../src/brief.mjs'
import {loadProject,loadBrief,deliver,checkBundle} from '../src/project.mjs'
import {queryBuild} from '../src/query.mjs'
import {adapter} from '../src/adapters.mjs'
import {H,hash,read} from '../src/stations.mjs'
import {connect} from '../src/local.mjs'
import {journal,durable} from '../src/journal.mjs'
import {play,grade} from '../src/engine.mjs'
import {progressView} from '../src/context.mjs'
import {estuary} from '../examples/estuary.mjs'
import {folio} from '../examples/folio.mjs'
import {manifest} from '../examples/manifest.mjs'
import {replay} from '../examples/replay.mjs'
process.umask(0o077)
const print=v=>console.log(JSON.stringify(v))
const check=(ok,code)=>{if(!ok)throw Error(code)}
const catalog=['postcards','folio','estuary',...fs.readdirSync(join(H,'fixtures')).filter(n=>/^[a-z0-9-]+\.mjs$/.test(n)&&!['common.mjs','documents.mjs'].includes(n)).sort().map(x=>x.slice(0,-4))]
async function fixture(id){
 check(catalog.includes(id),'unknown-fixture')
 if(id==='estuary')return {stack:'js',a:estuary(read(join(H,'bench/estuary.json')).seed)}
 if(id==='folio')return {stack:'json',a:folio()}
 if(id==='postcards')return {stack:'json',a:manifest()}
 const d=(await import('../fixtures/'+id+'.mjs')).default
 assert.equal(d.id,id)
 return {stack:d.stack,a:adapter(d)}
}
function privateDir(...levels){
 let d=H
 for(const part of levels){
  check(/^[a-z0-9][a-z0-9-]{0,62}$/.test(part),'invalid-id')
  d=join(d,part)
  if(!fs.existsSync(d))fs.mkdirSync(d,{mode:0o700})
  const st=fs.lstatSync(d)
  check(st.isDirectory()&&!st.isSymbolicLink()&&st.uid===process.getuid()&&!(st.mode&0o077),'private-run-directory-required')
 }
 return d
}
function buildId(id){
 const sources=id===null?['isolate.sh','bin/proofloop.mjs']:['isolate.sh','bin/proofloop.mjs','fixtures/documents.mjs','fixtures/common.mjs',id==='postcards'?'examples/manifest.mjs':id==='folio'?'examples/folio.mjs':id==='estuary'?'examples/estuary.mjs':'fixtures/'+id+'.mjs']
 for(const name of ['src','policies']){
  for(const f of fs.readdirSync(join(H,name)).sort())if(/\.(cpp|inc|mjs|cjs|sb|json)$/.test(f))sources.push(name+'/'+f)
 }
 const tools=['controller','proofpack','proofdb'].map(f=>hash(fs.readFileSync(join(process.env.PROOFLOOP_BIN||join(H,'build/bin'),f))))
 return hash([sources.map(f=>[f,hash(fs.readFileSync(join(H,f)))]),tools])
}
const view=t=>({arm:t.arm,calls:t.calls,tokens:t.tokens,edits:t.edits,waiting:!!t.waiting,
 frozen:!!t.frozen,stage:t.stop||t.events.at(-1)?.kind||'init',compactions:t.compactions??0,...progressView(t)})
// An immutable trial header keeps a standalone solve outside the paired benchmark.
function bind(header,expected){
 if(!fs.existsSync(header)){
  const temporary=header+'.'+process.pid
  try{
   durable(temporary,expected)
   try{fs.linkSync(temporary,header)}catch(e){if(e.code!=='EEXIST')throw e}
  }finally{fs.rmSync(temporary,{force:true})}
 }
 assert.deepEqual(read(header),expected)
}
function verifyReceipt(a,dir,k,meta){
 const db=journal(dir),t=db.previous
 check(t&&t.frozen&&!t.waiting&&!t.batch&&t.arm===k&&t.spec===a.spec&&t.pin===hash(meta)&&db.status().pending===0,'frozen-candidate-required')
 check(t.hash===hash(t.files)&&t.hash===hash(read(join(dir,'frozen.json')).files),'revision-mismatch')
 check(t.calls===t.meter.length&&t.calls===t.context.length,'missing-receipts')
 t.meter.forEach((v,i)=>{
  const r=read(join(dir,'turn-'+(i+1)+'.json'))
  check(r.request===v.requestHash&&hash(r.result)===v.resultHash&&r.result.model===t.model,'receipt-mismatch')
 })
 return {dir,t}
}
function workerView(t,dir){
 const closed=t.batches?.flatMap(b=>b.reports)??[]
 const current=[]
 if(t.batch){
  check(/^[0-9a-f]{64}$/.test(t.batch.ticket),'invalid-ticket')
  for(let i=0;i<t.batch.jobs;i++){
   const path=join(dir,'proposals',t.batch.ticket,String(i))
   const u=fs.existsSync(join(path,'progress.sqlite'))?journal(path).previous:null
   current.push({index:i,status:u?.frozen?'frozen':u?.waiting?'waiting':u?'working':'queued',
    calls:u?.calls??0,tokens:u?.tokens??0})
  }
 }
 const all=[...closed,...current]
 return {mode:t.assisted?'team':'solo',proposals:closed.length,activeBatch:current,
  allCalls:t.calls+all.reduce((s,v)=>s+v.calls,0),allTokens:t.tokens+all.reduce((s,v)=>s+v.tokens,0)}
}
async function solve(a,directory,header,expected,route,jobs,snapshot){
 bind(header,expected)
 const client=await connect(route)
 try{
  const team=expected.mode==='team'
  const parallelism=team?Math.min(jobs,await client.capacity()):1
  const state=await play(a,{arm:'full',effort:expected.effort,pin:hash(expected),directory,
   infer:client.infer,count:client.count,team,parallelism,guided:true,workbench:!!expected.calculator,
   onEvent:t=>print({...view(t),...workerView(t,directory)}),
   onWorker:({ticket,...p})=>print({proposal:p})})
  check(state.frozen,'incomplete')
  verifyReceipt(a,directory,'full',expected)
  const v=await grade(a,directory)
  let exported=0
  if(snapshot&&v.gate.action==='accept'){
   check(loadProject(snapshot).a.spec===a.spec,'project-changed-before-delivery')
   exported=deliver(directory,state,v)
  }
  print({project:a.id,...(snapshot?{exported}:{}),mode:expected.mode,revision:state.hash,status:'frozen',
   accepted:v.gate.action==='accept',reason:v.gate.reason,hidden:[v.hidden.passed,v.hidden.count],
   calls:v.allCalls??v.calls,tokens:v.allTokens??v.tokens,proposals:v.workers?.proposals??0,
   peak:v.workers?.peak??0})
 }finally{await client.close()}
}
async function main(){
 const [command,subject,trial,arm,route,identity,...extra]=process.argv.slice(2)
 if(command==='verify-brief'){
  check(subject&&trial&&arm&&route===undefined,'verify-brief-arguments')
  const b=loadBrief(subject)
  if(b.stack!=='artifact')check(process.platform==='darwin'&&fs.existsSync('/usr/bin/sandbox-exec'),'macos-sandbox-required')
  const root=privateDir('runs',trial,b.id)
  const pin=read(join(root,'pin.json'))
  check(pin.source==='brief'&&pin.project===b.id&&pin.origin===b.origin&&['solo','team'].includes(pin.mode)&&
   pin.build===buildId(null)&&pin.calculator===queryBuild(),'different-brief')
  const directory=privateDir('runs',trial,b.id,pin.mode)
  const result=await verifyBrief(b,{directory,pin:hash(pin),team:pin.mode==='team',project:arm,bind,checkOrigin:()=>loadBrief(subject).origin})
  print({project:b.id,mode:pin.mode,...result})
  return
 }
 if(command==='brief-status'){
  check(subject&&trial&&arm===undefined,'brief-status-arguments')
  const b=loadBrief(subject)
  const root=privateDir('runs',trial,b.id)
  const header=join(root,'pin.json')
  if(!fs.existsSync(header)){print({project:b.id,stage:'unstarted'});return}
  const pin=read(header)
  check(pin.source==='brief'&&pin.project===b.id&&pin.origin===b.origin&&['solo','team'].includes(pin.mode),'different-brief')
  const phases=[]
  for(const phase of ['assessment','work']){
   if(!fs.existsSync(join(root,pin.mode,phase,'progress.sqlite'))){phases.push({phase,stage:'unstarted'});continue}
   const d=privateDir('runs',trial,b.id,pin.mode,phase)
   const store=journal(d),t=store.previous
   if(!t){phases.push({phase,stage:'initializing'});continue}
   check(t.modelChecks===true,'unexpected-source')
   phases.push({phase,...view(t),...store.status(),...workerView(t,d)})
  }
  const d=join(root,pin.mode)
  const receipt=join(d,'independent-result.json')
  let independent=null
  if(fs.existsSync(receipt)){
   const r=read(receipt),record=read(join(d,'independent.json'))
   const t=journal(privateDir('runs',trial,b.id,pin.mode,'work')).previous
   check(t?.frozen&&t.modelChecks&&record.pin===hash(pin)&&record.contractId===b.contractId&&
    record.revision===t.hash&&record.candidate===t.spec&&record.spec===r.verifier&&
    r.revision===t.hash&&r.authority==='operator','stale-independent-checks')
   checkDecision(d,record,r)
   const dest=join(d,'work','delivery')
   let copy=r.accepted?'pending':'withheld'
   if(r.accepted&&fs.existsSync(dest)){
    try{checkBundle(dest,t);copy='intact'}catch{copy='changed'}
   }
   independent={passedAtCheck:r.accepted,copy}
  }
  print({project:b.id,mode:pin.mode,authority:'model',independent,phases,
   calls:phases.reduce((v,p)=>v+(p.allCalls??0),0),tokens:phases.reduce((v,p)=>v+(p.allTokens??0),0)})
  return
 }
 if(command==='brief'){
  check(subject&&trial&&typeof arm==='string'&&!arm.includes(',')&&/^[a-f0-9]{64}$/.test(route)&&
   (identity===undefined||identity==='--team')&&extra.length<=(identity==='--team'?1:0),'brief-arguments')
  const b=loadBrief(subject)
  if(b.stack!=='artifact')check(process.platform==='darwin'&&fs.existsSync('/usr/bin/sandbox-exec'),'macos-sandbox-required')
  const team=identity==='--team',mode=team?'team':'solo'
  const jobs=extra.length&&/^--jobs=[1-9][0-9]*$/.test(extra[0])?Number(extra[0].slice(7)):extra.length?0:Number.MAX_SAFE_INTEGER
  check(Number.isSafeInteger(jobs)&&jobs>=1,'invalid-concurrency')
  const root=privateDir('runs',trial,b.id)
  const expected={project:b.id,origin:b.origin,build:buildId(null),identity:route,effort:'high',mode,calculator:queryBuild(),source:'brief'}
  bind(join(root,'pin.json'),expected)
  const client=await connect(arm)
  try{
   const directory=privateDir('runs',trial,b.id,mode)
   const result=await fromBrief(b,{directory,pin:hash(expected),team,parallelism:team?Math.min(jobs,await client.capacity()):1,
    infer:client.infer,count:client.count,checkOrigin:()=>loadBrief(subject).origin,
    onEvent:(phase,t)=>print({phase,...view(t)}),onWorker:({ticket,...p})=>print({proposal:p})})
   print({project:b.id,mode,...result})
  }finally{await client.close()}
  return
 }
 if(command==='inspect'){
  check(subject&&!trial,'project-directory-required')
  const {a,stack}=loadProject(subject)
  print({project:a.id,revision:a.spec,stack,inputs:Object.keys(a.meta.readOnly).length,outputs:Object.keys(a.meta.files).length,
    open:a.meta.required.length,audit:a.meta.finalChecks.length,calculator:!!queryBuild()})
  return
 }
 const snapshot=['work','progress'].includes(command)?subject:null
 const cmd=command==='work'?'solve':command==='progress'?'status':command
 if(cmd==='demo'){
  const dir=fs.mkdtempSync(join(tmpdir(),'proofloop-demo-'))
  try{print(await replay(dir))}finally{fs.rmSync(dir,{recursive:true,force:true})}
  return
 }
 if(cmd==='list'){
  for(const name of catalog){const {a,stack}=await fixture(name);print({id:name,stack,task:a.meta.name??name})}
  return
 }
 if(!['solve','run','score','status'].includes(cmd)||!trial||extra.length>(cmd==='solve'&&identity==='--team'?1:0)){
  console.log('proofloop brief <directory> <trial> <port|socket> <deployment-sha256> [--team [--jobs=N]] | brief-status <directory> <trial> | verify-brief <directory> <trial> <operator-project> | inspect <directory> | work <directory> <trial> <port|socket> <deployment-sha256> [--team [--jobs=N]] | progress <directory> <trial> | demo | list | solve <project> <trial> <port|socket> <deployment-sha256> [--team [--jobs=N]] | status <project> <trial> | score <project> <trial> | run <project> <trial> <full|control> <port|socket> <deployment-sha256>')
  if(cmd&&cmd!=='--help')process.exitCode=2
  return
 }
 const {a,stack}=snapshot?loadProject(snapshot):await fixture(subject)
 const id=a.id
 const arms=['control','full']
 if(cmd==='solve'||cmd==='run'){
  if(cmd==='solve')check((identity===undefined||identity==='--team')&&typeof arm==='string'&&/^[a-f0-9]{64}$/.test(route),'require-route-and-deployment-digest')
  else
  check(arms.includes(arm)&&/^[a-f0-9]{64}$/.test(identity),'require-arm-and-deployment-digest')
  if(!['artifact','json'].includes(stack)){
   check(process.platform==='darwin'&&fs.existsSync('/usr/bin/sandbox-exec'),'macos-sandbox-required')
  }
 }
 const root=privateDir('runs',trial,id)
 const header=join(root,'pin.json')
 if(cmd==='solve'){
  const mode=identity==='--team'?'team':'solo'
  check(!arm.includes(',')&&arm.length>0,'single-local-route-required')
  const jobs=extra.length&&/^--jobs=[1-9][0-9]*$/.test(extra[0])?Number(extra[0].slice(7)):extra.length?0:Number.MAX_SAFE_INTEGER
  check(Number.isSafeInteger(jobs)&&jobs>=1,'invalid-concurrency')
  const expected={project:id,spec:a.spec,build:buildId(snapshot?null:id),identity:route,effort:'high',mode,calculator:queryBuild(),source:snapshot?'snapshot':'catalog'}
  await solve(a,privateDir('runs',trial,id,mode),header,expected,arm,jobs,snapshot)
  return
 }
 if(cmd==='status'){
  check(!arm,'unexpected-arguments')
  const mode=fs.existsSync(header)?read(header).mode:null
  if(mode)check(['solo','team'].includes(mode),'unrecognized-trial')
  if(snapshot&&fs.existsSync(header))check(read(header).source==='snapshot'&&read(header).spec===a.spec,'different-project')
  for(const k of mode?[mode]:arms){
   if(!fs.existsSync(join(root,k,'progress.sqlite'))){print({arm:k,stage:'unstarted'});continue}
   const store=journal(privateDir('runs',trial,id,k))
   if(!store.previous){print({arm:k,stage:'initializing'});continue}
   print({...view(store.previous),...store.status(),...(mode?workerView(store.previous,join(root,k)):{})})
  }
  return
 }
 const pin=buildId(id)
 if(cmd==='run'){
  const expected={project:id,spec:a.spec,build:pin,identity,effort:'high'}
  bind(header,expected)
  const directory=privateDir('runs',trial,id,arm)
  const connection=await connect(route)
  try{
   const state=await play(a,{arm,effort:'high',pin:hash(expected),directory,
    infer:connection.infer,count:connection.count,onEvent:t=>print(view(t))})
   check(state.frozen,'incomplete')
   print({status:'frozen',arm,revision:state.hash})
  }finally{await connection.close()}
  return
 }
 const meta=read(header)
 check(!arm&&!meta.mode,'compare-paired-trials-only')
 check(meta.project===id&&meta.spec===a.spec&&meta.build===pin,'changed-build')
 const states=arms.map(k=>verifyReceipt(a,privateDir('runs',trial,id,k),k,meta))
 for(const {dir,t} of states){
  const verdict=await grade(a,dir)
  print({project:id,arm:t.arm,accepted:verdict.gate.action==='accept',reason:verdict.gate.reason,hidden:[verdict.hidden.passed,verdict.hidden.count],calls:t.calls,tokens:t.tokens})
 }
}
main().catch(e=>{
 // Do not echo model contents, local folders, or failed assertion payloads.
 console.error(/^[a-z][a-z0-9-]{0,80}$/.test(e.message)?e.message:'proofloop-command-failed')
 process.exitCode=1
})
