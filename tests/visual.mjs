// Archived synthetic frames only. Never connects to a device.
import assert from 'node:assert/strict'
import {join} from 'node:path'
import {audit} from '../ui/layout.mjs'
import {plan} from '../ui/targets.mjs'
import {H,read} from '../src/stations.mjs'
for(const item of ['before','after']){
 const path=join(H,'art',item)
 const frame=read(path+'.frame.json')
 const report=audit(path)
 const expected=read(join(H,'bench/results.json')).matrix.find(r=>r.screen==='compact'&&r.variant===(item==='before'?'broken':'fixed'))
 assert(expected)
 assert.equal(report.pass,item==='after')
 assert.equal(report.pass,expected.passed)
 assert.equal(report.samples,expected.sampled)
 assert.deepEqual([...new Set(report.violations.map(v=>v[0]))],expected.violations)
 const i=frame.out.findIndex(e=>e.tap&&e.box[3]<frame.shot.h)+1
 assert(i>0)
 assert.equal(plan(frame,{op:'tap',n:i})[0],'tap')
 assert.throws(()=>plan(frame,{op:'type',n:i,text:'test'}))
 assert.throws(()=>plan(frame,{op:'shell',n:i}))
 const stale=structuredClone(frame)
 stale.out[i-1].box[3]=frame.shot.h+1
 assert.throws(()=>plan(stale,{op:'tap',n:i}))
 console.log(item,report.pass,report.samples,'sampled regions',expected.violations)
}
