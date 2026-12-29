#!/usr/bin/env node
import fs from 'node:fs'
import {join} from 'node:path'
import {tmpdir} from 'node:os'
import {strict as assert} from 'node:assert'
import {adapter} from '../src/adapters.mjs'
import {H,hash,read} from '../src/stations.mjs'
import {connect} from '../src/local.mjs'
import {journal,durable} from '../src/journal.mjs'
import {play,grade} from '../src/engine.mjs'
import {progressView} from '../src/context.mjs'
import {manifest} from '../examples/manifest.mjs'
import {replay} from '../examples/replay.mjs'
process.umask(0o077)
const print=v=>console.log(JSON.stringify(v))
const check=(ok,code)=>{if(!ok)throw Error(code)}
const catalog=['postcards',...fs.readdirSync(join(H,'fixtures')).filter(n=>/^[a-z0-9-]+\.mjs$/.test(n)&&!['common.mjs','documents.mjs'].includes(n)).sort().map(x=>x.slice(0,-4))]
async function fixture(id){
 check(catalog.includes(id),'unknown-fixture')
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
 const sources=['isolate.sh','bin/proofloop.mjs','fixtures/documents.mjs','fixtures/common.mjs',id==='postcards'?'examples/manifest.mjs':'fixtures/'+id+'.mjs']
 for(const name of ['src','policies']){
  for(const f of fs.readdirSync(join(H,name)).sort())if(/\.(cpp|inc|mjs|cjs|sb|json)$/.test(f))sources.push(name+'/'+f)
 }
 const tools=['controller','proofpack','proofdb'].map(f=>hash(fs.readFileSync(join(process.env.PROOFLOOP_BIN||join(H,'build/bin'),f))))
 return hash([sources.map(f=>[f,hash(fs.readFileSync(join(H,f)))]),tools])
}
const view=t=>({arm:t.arm,calls:t.calls,tokens:t.tokens,edits:t.edits,waiting:!!t.waiting,
 frozen:!!t.frozen,stage:t.stop||t.events.at(-1)?.kind||'init',compactions:t.compactions??0,...progressView(t)})
async function main(){
 const [cmd,id,trial,arm,route,identity,...extra]=process.argv.slice(2)
 if(cmd==='demo'){
  const dir=fs.mkdtempSync(join(tmpdir(),'proofloop-demo-'))
  try{print(await replay(dir))}finally{fs.rmSync(dir,{recursive:true,force:true})}
  return
 }
 if(cmd==='list'){
  for(const name of catalog){const {a,stack}=await fixture(name);print({id:name,stack,task:a.meta.name??name})}
  return
 }
 if(!['run','score','status'].includes(cmd)||!trial||extra.length){
  console.log('proofloop demo | list | status <project> <trial> | score <project> <trial> | run <project> <trial> <full|control> <port|socket> <deployment-sha256>')
  if(cmd&&cmd!=='--help')process.exitCode=2
  return
 }
 const {a,stack}=await fixture(id)
 const arms=['control','full']
 if(cmd==='run'){
  check(arms.includes(arm)&&/^[a-f0-9]{64}$/.test(identity),'require-arm-and-deployment-digest')
  if(!['artifact','json'].includes(stack)){
   check(process.platform==='darwin'&&fs.existsSync('/usr/bin/sandbox-exec'),'macos-sandbox-required')
  }
 }
 const root=privateDir('runs',trial,id)
 const header=join(root,'pin.json')
 if(cmd==='status'){
  for(const k of arms){
   if(!fs.existsSync(join(root,k,'progress.sqlite'))){print({arm:k,stage:'unstarted'});continue}
   const store=journal(privateDir('runs',trial,id,k))
   print({...view(store.previous),...store.status()})
  }
  return
 }
 const pin=buildId(id)
 if(cmd==='run'){
  const expected={project:id,spec:a.spec,build:pin,identity,effort:'high'}
  if(fs.existsSync(header))assert.deepEqual(read(header),expected)
  else durable(header,expected)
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
 check(meta.project===id&&meta.spec===a.spec&&meta.build===pin,'changed-build')
 const states=arms.map(k=>{
  const dir=privateDir('runs',trial,id,k)
  const db=journal(dir),t=db.previous
  check(t&&t.frozen&&!t.waiting&&t.arm===k&&t.spec===a.spec&&t.pin===hash(meta)&&db.status().pending===0,'both-frozen-arms-required')
  check(t.hash===hash(t.files)&&t.hash===hash(read(join(dir,'frozen.json')).files),'revision-mismatch')
  check(t.calls===t.meter.length&&t.calls===t.context.length,'missing-receipts')
  t.meter.forEach((v,i)=>{
   const r=read(join(dir,'turn-'+(i+1)+'.json'))
   check(r.request===v.requestHash&&hash(r.result)===v.resultHash,'receipt-mismatch')
  })
  return {dir,t}
 })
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
