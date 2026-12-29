import assert from 'node:assert/strict'
import fs from 'node:fs'
import os from 'node:os'
import {join} from 'node:path'
import {hash} from '../src/stations.mjs'
import {select,queryBuild,calculate} from '../src/query.mjs'
import {init,play,grade} from '../src/engine.mjs'
import {applyAction} from '../src/workspace.mjs'
import {folio} from '../examples/folio.mjs'

const project=folio(),pin='fixture'
const t=init(project,'full',pin)
t.workbench=true
assert.match(queryBuild(),/^[0-9a-f]{64}$/)
const query=x=>calculate(project,t,x)
const deny=(x,rx=/.+/)=>{
 const saved=structuredClone(t)
 assert.throws(()=>query(x),rx)
 assert.deepEqual(t,saved)
}
assert.deepEqual(select([],"SELECT hex(char(65,769)),printf('%06d',17),unicode(char(128640))").rows,[['41CC81','000017',128640]])
for(const sql of ["SELECT char(0)","SELECT char(55299)","SELECT printf('%40000000s','x')","SELECT random()","SELECT load_extension('extension')"])assert.throws(()=>select([],sql))
const longExpression="length('"+'Z'.repeat(2048)+"')=2048"
const predicate=select([],"SELECT "+longExpression)
assert.deepEqual(predicate.rows,[[1]])
assert.equal(predicate.columns[0],longExpression)
const rights="WITH ranked AS (SELECT value AS v,row_number() OVER (PARTITION BY json_extract(value,'$.id') ORDER BY key DESC) AS r FROM files f,json_each(f.content) WHERE f.path='licenses.json') SELECT json_extract(v,'$.id') AS id,json_extract(v,'$.minutes') AS minutes FROM ranked WHERE r=1 AND json_extract(v,'$.clear') AND json_extract(v,'$.language')!='no' ORDER BY id"
const sound="WITH ranked AS (SELECT value AS v,row_number() OVER (PARTITION BY json_extract(value,'$.key') ORDER BY json_extract(value,'$.noise'),json_extract(value,'$.take') DESC) AS r FROM files f,json_each(f.content) WHERE f.path='recordings.json' AND json_extract(value,'$.text') AND json_extract(value,'$.noise')<=5) SELECT json_extract(v,'$.key') AS id,json_extract(v,'$.take') AS take FROM ranked WHERE r=1 ORDER BY id"
const release="WITH songs AS (SELECT x.value->>0 AS id,y.value->>1 AS take,x.value->>1 AS m FROM files a,json_each(a.content) x,files b,json_each(b.content) y WHERE a.path='rights.json' AND b.path='sound.json' AND x.value->>0=y.value->>0 ORDER BY m,id) SELECT json_object('program',json_group_array(json_array(id,take,m)),'total',sum(m)) FROM songs"
for(const sql of ["select 1; select 2","pragma user_version","delete from files","select * from sqlite_master",
 "select random()","select current_timestamp","select ?1","attach ':memory:' as other","insert into files values ('z','q',1)",
 "explain select 3","select 1e500","select 9007199254740993","select x'AA'","select 1\u0000","select 1 as x from missing"]){
 deny({query:sql})
}
for(const x of [
 {query:"select 0",save:"licenses.json"},{query:"select 1",done:"finished"},
 {query:"select 1",save:"rights.json",as:"text"},{query:"select 1",save:["sound.json","sound.json"]},
 {query:"select 'rights.json' path,'[]' content",save:["sound.json"]},
 {query:"select 'rights.json' path,'[]' content union all select 'sound.json','{}'",save:["rights.json","sound.json"]},
 {query:"select 'rights.json' path,'[]' content union all select 'rights.json','[]'",save:["rights.json","sound.json"]},
 {query:"select 1",save:[]},{query:"select 1",as:"objects"},{query:"select 1 x,2 x",save:"rights.json",as:"objects"}
])deny(x)
deny({query:"select 1",run:"yes"})
query({query:"select 1",run:true})
assert(t.pendingRun)
query({query:'SELECT path,writable FROM files ORDER BY path'})
assert.equal(t.edits,0)
assert(!t.pendingRun)
assert(t.excerpt.includes("old-memo.txt"))
assert(!t.excerpt.includes("progress.sqlite"))
query({query:"SELECT 'rights.json' path,'[[\"L\",4]]' content UNION ALL SELECT 'sound.json','[[\"L\",9]]'",save:['rights.json','sound.json'],run:true})
assert.equal(t.edits,1)
assert.equal(t.files['rights.json'],'[["L",4]]')
assert.equal(t.files['sound.json'],'[["L",9]]')
const large=Array.from({length:5000},(_,i)=>[i,'α号',i%3])
assert.deepEqual(select([{path:'events',writable:false,content:JSON.stringify(large)}],
 "select value->>2 AS bucket,count(*) as n,sum(value->>0) as total from files f,json_each(f.content) group by bucket order by bucket").rows,
 [0,1,2].map(k=>[k,large.filter(l=>l[2]===k).length,large.filter(l=>l[2]===k).reduce((n,r)=>n+r[0],0)]))
const readonly={...project,meta:{...project.meta,files:{}}}
assert.throws(()=>calculate(readonly,t,{query:"SELECT '[]'",save:'sound.json'}),/write scope/)
assert.throws(()=>applyAction(project,init(project,'full',pin),{role:'author',text:'{"query":"select 1"}',finish:'stop'}))
const directory=fs.mkdtempSync(join(os.tmpdir(),'proofloop-query-'))
try{
 const tape=[
  {read:['*']},{criteria:['complete'],risks:['ties'],checks:['keys']},
  {query:rights,as:'rows',save:'rights.json'},
  {query:sound,as:'rows',save:'sound.json'},
  {query:release,as:'text',save:'release.json'},
  {verdict:'pass',evidence:'Every key and duration was recalculated.'},{done:'ready'}
 ]
 let i=0
 const params={arm:'full',pin,directory,workbench:true,infer:async req=>{
  assert(i<tape.length)
  return {role:req.role,model:'qwen4-local',effort:req.effort,text:JSON.stringify(tape[i++]),finish:'stop',ms:1,tokens:24}
 }}
 const first=await play(project,{...params,canStart:()=>i<3})
 assert.equal(first.edits,1)
 assert.equal(first.computations.length,1)
 await assert.rejects(play(project,{...params,workbench:false}),/changed-calculator/)
 const result=await play(project,params)
 assert.equal(result.frozen,true)
 assert.equal(i,tape.length)
 assert.equal(result.computations.length,3)
 assert.equal(result.hash,hash(result.files))
 const score=await grade(project,directory)
 assert.equal(score.gate.action,'accept')
 assert.equal(score.hidden.passed,8)
}finally{fs.rmSync(directory,{recursive:true,force:true})}
console.log('Read-only SQL, atomic outputs, snapshot, restart and independent audit passed')
