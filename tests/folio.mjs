import assert from 'node:assert/strict'
import {folio} from '../examples/folio.mjs'
const a=folio()
const rights=[['F4',9],['H6',27],['M7',16],['Z3',24]]
const audio=[['A1',2],['C2',2],['F4',1],['H6',2],['M7',2],['P9',1],['Z3',2]]
const release={program:[['F4',1,9],['M7',2,16],['Z3',2,24],['H6',2,27]],total:76}
const pack=([r,s,p])=>({'rights.json':JSON.stringify(r),'sound.json':JSON.stringify(s),'release.json':JSON.stringify(p)})
const baseline=[rights,audio,release]
const target=pack(baseline)
assert(a.verify(target).pass&&a.audit(target).pass)
assert(!a.audit(a.meta.files).pass)
const defects=[
 ([r])=>r.push(['A1',13]),
 ([r])=>r[3][1]=21,
 ([,s])=>s.splice(5,1),
 ([,s,p])=>{s[3][1]=1;p.program[3][1]=1},
 ([,,p])=>{p.program.shift();p.total-=9},
 ([,,p])=>p.program.reverse(),
 ([,,p])=>p.total++,
 ([,,p])=>p.private=true
]
let plausible=0
for(const fail of defects){
 const damaged=structuredClone(baseline);fail(damaged)
 const f=pack(damaged)
 assert(!a.audit(f).pass)
 if(a.verify(f).pass)plausible++
}
assert(plausible>=4)
assert.throws(()=>a.accept('recordings.json','[]'))
console.log('8 semantic defects rejected,',plausible,'passed the public checks')
