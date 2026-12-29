// Deliberately different implementation from the evaluator. Run only on a trusted host.
import {estuary} from '../examples/estuary.mjs'
import assert from 'node:assert/strict'
const good={
 'src/windows.mjs':"export function windows(events){let out=[];for(const [s,l,r,open] of events){if(l>=r)continue;const next=[];for(const [k,a,b] of out){if(s!==k||a>=r||b<=l){next.push([k,a,b]);continue}if(a<l)next.push([s,a,l]);if(b>r)next.push([s,r,b])}if(open)next.push([s,l,r]);out=next}out.sort((a,b)=>a[0]===b[0]?a[1]-b[1]:a[0]<b[0]?-1:1);const merged=[];for(const row of out){const t=merged.at(-1);if(t&&t[0]===row[0]&&t[2]===row[1])t[2]=row[2];else merged.push(row)}return merged}",
 'src/queue.mjs':"export function queue(revisions){const m=new Map();for(const r of revisions)if(!m.has(r[0])||r[1]>=m.get(r[0])[1])m.set(r[0],r);return Array.from(m.values()).filter(r=>r[5]>0&&r[3]+r[5]<=r[4]&&!r[7]).sort((a,b)=>b[6]-a[6]||a[4]-b[4]||(a[0]>b[0]?1:-1))}",
 'src/main.mjs':"import {windows} from './windows.mjs'\nimport {queue} from './queue.mjs'\nexport function simulate(x){let free=windows(x.events),visits=[],waiting=[];outer: for(const [id,,s,t,u,d] of queue(x.revisions)){for(let i=0;i<free.length;i++){const [key,l,r]=free[i];const a=Math.max(t,l),b=a+d;if(key!==s||b>r||b>u)continue;const spans=[];if(a>l)spans.push([s,l,a]);if(b<r)spans.push([s,b,r]);free.splice(i,1,...spans);visits.push([id,s,a,b]);continue outer}waiting.push(id)}return {visits,waiting,free}}"
}
const projector=estuary(91827364)
for(const seed of [91827364,0,0xffffffff]){
 const a=estuary(seed)
 for(const [check,n] of [[a.verify,12],[a.audit,90]]){
  const r=await check(good)
  assert.equal(r.count,n)
  assert(r.pass&&r.passed===n,JSON.stringify(r))
  assert(!r.fresh||!r.note)
 }
}
const mutations=[
 ['windows','l>=r','l>r'],
 ['windows','if(open)','if(true)'],
 ['windows','t[2]===row[1]','false'],
 ['queue','r[1]>=','r[1]>'],
 ['queue','r[5]>0','r[5]>=0'],
 ['queue','<=r[4]','<r[4]'],
 ['queue','!r[7]','true'],
 ['queue','b[6]-a[6]','a[6]-b[6]'],
 ['main','b>r','b>=r'],
 ['main','b>u','b>=u'],
 ['main','if(a>l)','if(false)'],
 ['main','waiting.push(id)','void 0'],
 ['main','return {visits,waiting,free}',"if(x.events.length>100)free=[];return {visits,waiting,free}"]
]
let missed=0
for(const [unit,before,after] of mutations){
 const p='src/'+unit+'.mjs'
 assert(good[p].includes(before))
 const dirty={...good,[p]:good[p].replace(before,after)}
 const v=await projector.verify(dirty),r=await projector.audit(dirty)
 assert.equal(r.pass,false,unit+' '+before)
 assert.equal(r.note,'')
 if(v.pass)missed++
}
assert(missed>0)
console.log('Estuary tests, valid cases',3*102,'mutations rejected',mutations.length,'missed by public checks',missed)
