// Recreate exactly the public inputs and validate the scorer before running inference.
import {strict as assert} from 'node:assert'
import fs from 'node:fs'
import {join,dirname,resolve} from 'node:path'
import {tmpdir} from 'node:os'
import {read,hash} from '../src/stations.mjs'
import {loadProject} from '../src/project.mjs'
import {task} from './suites/short.mjs'
const study=read(new URL('./field.json',import.meta.url))
const [command,arg,...extra]=process.argv.slice(2)
process.umask(0o077)
const local=command==='--check'
assert(extra.length===0&&(local&&!arg||command==='--write'&&arg),'Use --check or --write <new-directory>')
const folder=local?fs.mkdtempSync(join(tmpdir(),'proofloop-field-')):resolve(arg)
if(!local)fs.mkdirSync(folder,{mode:0o700})
function materialize(item,d){
 fs.mkdirSync(d,{mode:0o700})
 for(const [rel,value] of Object.entries({...item.files,'proofloop.json':JSON.stringify(item.manifest)})){
  assert(rel.split('/').every(k=>/^[a-zA-Z0-9][a-zA-Z0-9._-]*$/.test(k)))
  const f=join(d,rel)
  fs.mkdirSync(dirname(f),{recursive:true,mode:0o700})
  fs.writeFileSync(f,value,{flag:'wx',mode:0o600})
 }
 return loadProject(d).a
}
const makers={short:task}
try{
 let references=0,faults=0,n=0
 for(const {label,cases} of study.runs){
  assert(Object.hasOwn(makers,label))
  for(const entry of cases){
   const {id,seed}=entry
   assert(/^[a-z][a-z0-9-]+$/.test(id))
   const problem=makers[label](id,seed)
   const d=join(folder,label+'-'+id)
   assert.equal(problem.manifest.id,id)
   const a=materialize(problem,d)
   n++
   const answers=[problem.reference,...problem.others]
   assert.equal(answers.length,entry.reference)
   for(const f of answers){
    const open=await a.verify(f),blind=await a.audit(f)
    assert(open.pass&&blind.pass&&blind.fresh&&blind.note===''&&blind.count===entry.checks&&blind.hash===hash(f))
    references++
   }
   assert.equal((await a.audit(a.meta.files)).pass,problem.unchanged)
   assert.equal(problem.mutants.length,entry.mutants)
   let escaped=0
   for(const f of problem.mutants){
    const r=await a.audit(f)
    assert(!r.pass&&r.fresh&&r.note===''&&r.hash===hash(f))
    if((await a.verify(f)).pass)escaped++
    faults++
   }
   assert.equal(escaped,entry.escaped)
  }
 }
 console.log(n,'projects,',references,'valid solutions,',faults,'rejected faults')
}finally{
 if(local)fs.rmSync(folder,{recursive:true,force:true})
}
