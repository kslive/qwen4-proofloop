// Trusted synthetic input, compiled and executed by the isolated driver.
import {loadProject} from '../src/project.mjs'
import {hash} from '../src/stations.mjs'
import fs from 'node:fs'
import {join} from 'node:path'
import {tmpdir} from 'node:os'
import {randomBytes} from 'node:crypto'
import assert from 'node:assert/strict'
const dir=fs.mkdtempSync(join(tmpdir(),'proofloop-external-'))
const id='report-'+randomBytes(8).toString('hex')
const spec={format:'proofloop/1',synthetic:true,id,request:'Return all ceiling-rounded durations in arrival order.',
 contract:'Input is an array of seconds. Export simulate(input) returning whole minutes, one per element.',
 inputs:['instructions.txt'],outputs:{'src/main.mjs':'source','src/time.mjs':'source'},stack:'js',
 checks:[{id:'one-minute',cases:[{input:[60,0],expected:[1,0]}]}],
 audit:[{id:'edge-boundaries',cases:[{input:[1,119,123],expected:[1,2,3]},{input:[],expected:[]},{input:[0,59,61],expected:[0,1,2]}]}]}
try{
 fs.mkdirSync(join(dir,'src'))
 fs.writeFileSync(join(dir,'instructions.txt'),'Do not reorder.')
 fs.writeFileSync(join(dir,'proofloop.json'),JSON.stringify(spec))
 fs.writeFileSync(join(dir,'src/main.mjs'),"import {minute} from './time.mjs'\nexport function simulate(x){return x.map(minute)}")
 fs.writeFileSync(join(dir,'src/time.mjs'),'export function minute(s){return Math.floor(s/60)}')
 const {a}=loadProject(dir)
 const init=a.meta.files
 const exposed=JSON.stringify(a.meta)
 assert(!exposed.includes('edge-boundaries')&&!exposed.includes('119'))
 assert((await a.verify(init)).pass)
 const silent=await a.audit(init)
 assert.equal(silent.passed,1)
 assert.equal(silent.pass,false)
 assert(!JSON.stringify(silent).includes('119'))
 assert.deepEqual((await a.probe(init,[[5]])).observed.outputs,[[0]])
 const good={...init,'src/time.mjs':init['src/time.mjs'].replace('floor','ceil')}
 const answers=await a.probe(good,[[5],[59,61]])
 assert.equal(answers.hash,hash(good))
 assert.deepEqual(answers.observed.outputs,[[1],[1,2]])
 assert((await a.verify(good)).pass)
 assert((await a.audit(good)).pass)
 assert.equal(loadProject(dir).a.spec,a.spec)
 assert.throws(()=>a.accept('other',''))
 assert.throws(()=>a.accept('src/time.mjs','import "node:fs"'))
 console.log('Isolated case adapter tested on a runtime-generated project')
}finally{fs.rmSync(dir,{recursive:true,force:true})}
