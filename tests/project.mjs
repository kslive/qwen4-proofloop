// A project created after the core was built. The engine has never seen this ID.
import fs from 'node:fs'
import {join} from 'node:path'
import {tmpdir} from 'node:os'
import {createServer} from 'node:http'
import {randomBytes} from 'node:crypto'
import {once} from 'node:events'
import {spawn} from 'node:child_process'
import assert from 'node:assert/strict'
import {H,hash} from '../src/stations.mjs'
import {loadProject} from '../src/project.mjs'
import {queryBuild} from '../src/query.mjs'

const tmp=fs.mkdtempSync(join(tmpdir(),'proofloop-project-'))
const id='import-'+randomBytes(8).toString('hex')
const specPath=join(tmp,'proofloop.json')
const pin=hash('test-model')
const example=join(H,'examples/dawn')
const token='withheld-'+randomBytes(9).toString('hex')
let calls=0
let port,tape=[]
const base=JSON.parse(fs.readFileSync(join(example,'proofloop.json')))
base.id=id
base.audit[0].id=token
if(!queryBuild())base.checks=base.audit.map((v,i)=>({...v,id:'check-'+i}))
fs.mkdirSync(join(tmp,'data'))
fs.copyFileSync(join(example,'data/night.json'),join(tmp,'data/night.json'))
const write=m=>fs.writeFileSync(specPath,JSON.stringify(m))
const p=()=>loadProject(tmp).a
const cli=async(args,code=0)=>{
 const child=spawn(process.execPath,[join(H,'bin/proofloop.mjs'),...args],{stdio:['ignore','pipe','pipe']})
 let out='',diagnostic=''
 child.stdout.on('data',v=>out+=v)
 child.stderr.on('data',v=>diagnostic+=v)
 const [exit]=await once(child,'close')
 assert.equal(exit,code,diagnostic)
 assert(!out.includes(token)&&!out.includes(tmp))
 return out.trim()?out.trim().split('\n').map(l=>JSON.parse(l)):[]
}
const api=createServer(async(q,r)=>{
 let body='';for await(const s of q)body+=s
 const model='qwen4-local'
 if(q.url==='/v1/models')return r.end(JSON.stringify({data:[{id:model}]}))
 if(q.url==='/props')return r.end('{"total_slots":1}')
 if(q.url==='/metrics')return r.end('llamacpp:prompt_tokens_cached_total 40\nllamacpp:prompt_tokens_total 50\n')
 if(q.url==='/tokenize')return r.end('{"tokens":[3,4]}')
 assert.equal(q.url,'/v1/chat/completions')
 assert(!body.includes(token)&&!body.includes(tmp)&&!body.includes('exposure-sums'))
 assert.equal(JSON.parse(body).model,model)
 assert(tape.length)
 const value=tape.shift()
 calls++
 const emit=x=>'data: '+JSON.stringify(x)+'\n\n'
 r.write(emit({model,choices:[{delta:{content:JSON.stringify(value)},finish_reason:'stop'}]}))
 r.end(emit({choices:[],usage:{completion_tokens:10,prompt_tokens:22}})+'data: [DONE]\n')
})
const trials=[id+'-one',id+'-team',id+'-miss',id+'-brief',id+'-brief-team']
try{
 write(base)
 const valid=p()
 assert(!JSON.stringify(valid.meta).includes(token))
 const files={'out/keep.json':'["F3","F6","F7"]','out/time.json':'{"wide":22,"zoom":23}'}
 assert(!(await valid.verify(valid.meta.files)).pass)
 assert((await valid.verify(files)).pass&&(await valid.audit(files)).pass)
 assert.equal((await valid.audit(files)).note,'')
 const other={...files,'out/keep.json':'["X"]'}
 if(queryBuild())assert((await valid.verify(other)).pass)
 assert(!(await valid.audit(other)).pass)
 assert.throws(()=>valid.accept('data/night.json','[]'))
 assert.throws(()=>valid.accept('out/keep.json','['))
 for(const m of [
  {...base,synthetic:false},{...base,format:'old'},{...base,inputs:['../x']},{...base,inputs:['proofloop.json']},
  {...base,inputs:['DATA/NIGHT.JSON',...base.inputs]},{...base,audit:[]},{...base,checks:[{id:'noop',command:'x'}]},
  {...base,outputs:{'out':'text','out/child':'text'}},{...base,outputs:{'.git/test':'json'}},
  {...base,outputs:{'out/z':'json','out/Z':'text'}},{...base,request:''},{...base,server:'local'}
 ]){write(m);assert.throws(p)}
 write(base)
 fs.symlinkSync('data',join(tmp,'out'))
 assert.throws(p,/linked/)
 fs.unlinkSync(join(tmp,'out'))
 fs.linkSync(join(tmp,'data/night.json'),join(tmp,'copy'))
 assert.throws(p,/regular-file/)
 fs.unlinkSync(join(tmp,'copy'))
 assert.equal(p().spec,valid.spec)
 const next={...base,update:'A different policy.'}
 write(next);assert.notEqual(p().spec,valid.spec);write(base)
 api.listen(0,'127.0.0.1')
 await once(api,'listening')
 port=String(api.address().port)
 const info=(await cli(['inspect',tmp]))[0]
 assert.equal(info.project,id)
 const plan={criteria:['orders'],risks:['ties'],checks:['sums']}
 const review={verdict:'pass',evidence:'checked rows and totals independently'}
 const done={done:'bundle ready'}
 for(const [index,trial] of trials.slice(0,3).entries()){
  if(index===2&&!queryBuild())continue
  const team=index===1
  const args=['work',tmp,trial,port,pin,...(team?['--team']:[])]
  const before=calls
  const changes=Object.entries(index===2?other:files).map(([path,content])=>({path,content}))
  tape=[{read:['*']},plan,...(team?[
   {delegate:changes.map(e=>({goal:'Write the assigned result',write:[e.path]}))},
   ...changes.map(e=>({changes:[e],done:'patch ready'}))
  ]:[{changes}]),review,done]
  const result=(await cli(args)).at(-1)
  assert.equal(result.accepted,index!==2)
  assert.equal(result.exported,index===2?0:2)
  assert.equal(result.calls,calls-before)
  assert.equal(result.proposals,team?2:0)
  assert.equal(tape.length,0)
  const folder=join(H,'runs',trial,id,team?'team':'solo','delivery')
  assert(!fs.existsSync(join(tmp,'out')))
  if(index===2){assert(!fs.existsSync(folder));continue}
  for(const [path,data] of Object.entries(files))assert.equal(fs.readFileSync(join(folder,path),'utf8'),data)
  const total=calls
  assert.equal((await cli(['progress',tmp,trial]))[0].allCalls,calls-before)
  assert.equal((await cli(args)).at(-1).revision,result.revision)
  write(next);await cli(args,1);write(base)
  fs.writeFileSync(join(folder,'out/keep.json'),'["changed"]')
  await cli(args,1)
  assert.equal(fs.readFileSync(join(folder,'out/keep.json'),'utf8'),'["changed"]')
  assert.equal(calls,total)
 }
 const {audit,checks,...brief}=base
 brief.format='proofloop/brief-1'
 const briefPath=join(tmp,'brief.json')
 fs.writeFileSync(briefPath,JSON.stringify(brief))
 const expected={rules:Object.entries(files).map(([path,data])=>({
  quote:brief.request,targets:[path],test:{path,equals:JSON.parse(data)}
 }))}
 for(const [index,trial] of trials.slice(3).entries()){
  const team=index===1
  const mode=team?'team':'solo'
  const args=['brief',tmp,trial,port,pin,...(team?['--team','--jobs=1']:[])]
  const info=['brief-status',tmp,trial]
  const before=calls
  assert.equal((await cli(info))[0].stage,'unstarted')
  const changes=Object.entries(files).map(([path,content])=>({path,content}))
  tape=[plan,{changes:[{path:'assessment.json',content:expected}]},review,done,
   {read:['*']},plan,...(team?[
    {delegate:changes.map(e=>({goal:'Write the assigned result',write:[e.path]}))},
    ...changes.map(e=>({changes:[e],done:'patch ready'}))
   ]:[{changes}]),review,done]
  const result=(await cli(args)).at(-1)
  assert.equal(tape.length,0)
  assert.equal(result.mode,mode)
  assert.equal(result.calls,calls-before)
  assert.equal(result.proposals,team?2:0)
  assert.equal(result.exported,2)
  assert.equal(result.accepted,false)
  assert.equal(result.authority,'model')
  const folder=join(H,'runs',trial,id,mode,'work')
  assert(!fs.existsSync(join(folder,'delivery')))
  for(const [path,data] of Object.entries(files))assert.equal(fs.readFileSync(join(folder,'candidate',path),'utf8'),data)
  const total=calls
  assert.deepEqual((await cli(args)).at(-1),result)
  const status=(await cli(info))[0]
  assert.equal(status.calls,total-before)
  assert.equal(status.phases.length,2)
  assert(status.phases.every(p=>p.frozen))
  fs.writeFileSync(briefPath,JSON.stringify({...brief,request:'Updated user request'}))
  await cli(info,1)
  await cli(args,1)
  fs.writeFileSync(briefPath,JSON.stringify(brief))
  const verify=['verify-brief',tmp,trial,tmp]
  write(next)
  await cli(verify,1)
  write(base)
  const candidate=join(folder,'candidate/out/keep.json')
  fs.writeFileSync(candidate,'["altered"]')
  await cli(verify,1)
  assert(!fs.existsSync(join(folder,'delivery')))
  fs.writeFileSync(candidate,files['out/keep.json'])
  const disputed=structuredClone(base)
  disputed.audit[1].equals.wide=99
  if(!team)write(disputed)
  const result2=(await cli(verify))[0]
  assert.equal(result2.accepted,team)
  assert.equal(result2.modelCalls,0)
  assert.equal(result2.authority,'operator')
  assert.equal(result2.exported,team?2:0)
  assert.deepEqual(result2.audit,team?[2,2]:[1,2])
  assert.deepEqual((await cli(verify))[0],result2)
  assert.equal(fs.existsSync(join(folder,'delivery')),team)
  const delivered=(await cli(info))[0]
  assert.deepEqual(delivered.independent,{passedAtCheck:team,copy:team?'intact':'withheld'})
  const decision=join(folder,'..','independent-result.json')
  const original=fs.readFileSync(decision)
  fs.writeFileSync(decision,JSON.stringify({...JSON.parse(original),accepted:!team}))
  await cli(info,1)
  await cli(verify,1)
  fs.writeFileSync(decision,original)
  assert.deepEqual((await cli(info))[0].independent,delivered.independent)
  if(team)for(const [path,data] of Object.entries(files))assert.equal(fs.readFileSync(join(folder,'delivery',path),'utf8'),data)
  if(team){
   fs.writeFileSync(join(folder,'delivery/out/keep.json'),'["changed"]')
   assert.equal((await cli(info))[0].independent.copy,'changed')
   await cli(verify,1)
  }
  write(team?disputed:base)
  await cli(verify,1)
  write(base)
  assert.equal(calls,total)
 }
 console.log('Unregistered project, private checks, solo, team, quarantine and exact export passed')
}finally{
 api.close()
 api.closeAllConnections()
 fs.rmSync(tmp,{force:true,recursive:true})
 for(const trial of trials)fs.rmSync(join(H,'runs',trial),{recursive:true,force:true})
}
