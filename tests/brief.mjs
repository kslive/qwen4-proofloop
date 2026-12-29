import assert from 'node:assert/strict'
import fs from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {loadBrief,deliver} from '../src/project.mjs'
import {queryBuild} from '../src/query.mjs'
import {spawnSync} from 'node:child_process'
import {fileURLToPath} from 'node:url'
import {authoring,compileAssessment,fromBrief,verifyBrief} from '../src/brief.mjs'
import {read,hash} from '../src/stations.mjs'
function pinOnce(path,value){
 if(fs.existsSync(path))assert.deepEqual(read(path),value)
 else fs.writeFileSync(path,JSON.stringify(value),{flag:'wx'})
}
if(process.argv[2]==='--kill-after-result'){
 const base=process.argv[3]
 const source=loadBrief(base)
 await verifyBrief(source,{directory:join(base,'correct'),pin:hash('correct'),project:base,checkOrigin:()=>loadBrief(base).origin,
   bind(path,value){
    pinOnce(path,value)
    if(path.endsWith('/independent-result.json'))process.kill(process.pid,'SIGKILL')
   }})
 process.exit(1)
}
const folder=fs.mkdtempSync(join(tmpdir(),'proofloop-brief-'))
const doc={format:'proofloop/brief-1',synthetic:true,id:'index',request:'Write a JSON array containing the first three keys in input order.',
 update:'Do not remove duplicates.',inputs:['keys.json'],outputs:{'out.json':'json'}}
const manifest=join(folder,'brief.json')
fs.writeFileSync(manifest,JSON.stringify(doc))
fs.writeFileSync(join(folder,'keys.json'),'["C","A","A","B"]')
fs.writeFileSync(join(folder,'proofloop.json'),'This private grading file must never be read by the brief workflow.')
const b=loadBrief(folder)
const valid=['C','A','A'],wrong=['C','A','B']
const quote='first three keys'
const make=test=>({rules:[{quote,targets:['out.json'],test}]})
const exact=equals=>make({path:'out.json',equals})
const schema=authoring(b,!!queryBuild())
assert(!JSON.stringify(schema.meta).includes('private grading'))
for(const proposal of [
 {rules:[]},{rules:[{...make({}).rules[0],quote:'not a request'}]},
 make({path:'keys.json',equals:['X']}),make({path:'out.json',equals:valid,extra:17}),
 make({cases:[]}),{...exact(valid),pass:true}])assert.throws(()=>compileAssessment(b,proposal))
if(queryBuild()){
 assert.throws(()=>compileAssessment(b,make({sql:'SELECT 1'})))
 assert.throws(()=>compileAssessment(b,make({sql:"DELETE FROM files WHERE path='out.json'"})))
}
const plan={criteria:['input order'],risks:['copies'],checks:['keys']}
const review={verdict:'pass',evidence:'Verified against the proposed rules.'}
const done={done:'finished'}
async function run(name,proposed,answer,weak=false){
 const directory=join(folder,name)
 const tape=[plan,{changes:[{path:'assessment.json',content:proposed}]},review,done,
   {read:['*']},plan,{changes:[{path:'out.json',content:answer}]},review,done]
 let i=0
 const params={pin:hash(name),directory,infer:async req=>{
  assert(i<tape.length)
  assert(!req.user.includes('private grading'))
  assert(!req.user.includes(folder))
  return {role:req.role,model:'qwen4-local',effort:req.effort,text:JSON.stringify(tape[i++]),finish:'stop',ms:1,tokens:5}
 }}
 const mid=await fromBrief(b,{...params,canStart:()=>i<4})
 assert(mid.pending&&mid.phase==='work')
 const out=await fromBrief(b,params)
 assert.equal(out.calls,tape.length)
 assert.equal(out.tokens,tape.length*5)
 assert.equal(out.accepted,false)
 assert.equal(out.authority,'model')
 assert.equal(out.exported,weak?0:1)
 assert.equal(out.reason,weak?'insensitive-check':'model-checks-only')
 assert.equal(i,tape.length)
 assert(!fs.existsSync(join(directory,'work/delivery')))
 if(!weak)assert.deepEqual(read(join(directory,'work/candidate/out.json')),answer)
 assert.deepEqual(await fromBrief(b,params),out)
 assert.equal(i,tape.length)
 const t=read(join(directory,'work/state.json')),v=read(join(directory,'work/verdict.json'))
 assert.equal(v.gate.action,'candidate')
 assert.throws(()=>deliver(join(directory,'work'),t,v),/model-rules/)
 await assert.rejects(fromBrief(b,{...params,checkOrigin:()=>hash('changed')}),/changed-brief/)
 return out
}
try{
 await run('correct',exact(valid),valid)
 const fooled=await run('mistaken',exact(wrong),wrong)
 assert.notDeepEqual(wrong,valid)
 assert(!fooled.accepted)
 if(queryBuild())await run('vacuous',make({sql:"SELECT 1 FROM files WHERE path='out.json'"}),wrong,true)
 const tests={...doc,format:'proofloop/1',contract:b.contract,checks:[{id:'three',path:'out.json',equals:valid}],audit:[{id:'order',path:'out.json',equals:valid}]}
 fs.writeFileSync(join(folder,'proofloop.json'),JSON.stringify(tests))
 const confirm=name=>verifyBrief(b,{directory:join(folder,name),project:folder,pin:hash(name),bind:pinOnce,checkOrigin:()=>loadBrief(folder).origin})
 assert.equal((await confirm('mistaken')).accepted,false)
 const killed=spawnSync(process.execPath,[fileURLToPath(import.meta.url),'--kill-after-result',folder],{encoding:'utf8',timeout:12000})
 assert.equal(killed.signal,'SIGKILL',killed.stderr)
 const file=join(folder,'correct/work/delivery/out.json')
 assert(fs.existsSync(join(folder,'correct/independent-result.json')))
 assert(!fs.existsSync(file))
 const answer=await confirm('correct')
 assert(answer.accepted&&answer.exported===1&&answer.modelCalls===0)
 assert.deepEqual(read(file),valid)
 assert.deepEqual(await confirm('correct'),answer)
 assert(!fs.existsSync(join(folder,'mistaken/work/delivery')))
 fs.writeFileSync(manifest,JSON.stringify({...doc,inputs:['proofloop.json']}))
 assert.throws(()=>loadBrief(folder))
 fs.writeFileSync(manifest,JSON.stringify({...doc,audit:[]}))
 assert.throws(()=>loadBrief(folder))
 console.log('Assessment authority, mistaken agreement, recovery and grounding tests passed')
}finally{fs.rmSync(folder,{recursive:true,force:true})}
