// Follow-up cohorts use newly generated inputs and never change the primary denominator.
import {strict as assert} from 'node:assert'
const modes=['legacy','solo','team']
const titles=['Earlier solo','Revised solo','Optional team']
const names={
 short:'Short requests',
 large:'Planning and reconciliation',
 night:'Replay and rollback'
}
const actions={
 ribbon:'Filter labels, keep the input order and reconcile the total',
 quarry:'Report missing fields despite a tempting historical example',
 nacre:'Check the arithmetic and leave an already correct document intact',
 trill:'Remove canonically equivalent labels and preserve case and punctuation',
 orbit:'Apply the current packing split and assign the remainder correctly',
 ferry:'Respect the last signed approval and leave dispatch disabled'
}
const fmt=n=>n.toLocaleString('en-US')
const sum=(list,k)=>list.reduce((v,r)=>v+Number(r[k]),0)
export function field(d){
 assert(d.format===1&&d.model==='Qwen4 35B A3B'&&d.effort==='high'&&d.concurrency===1)
 assert.equal(d.revisions.length,2)
 assert(d.revisions.every(v=>/^[a-f0-9]{40}$/.test(v)))
 assert(d.runs.length>0&&new Set(d.runs.map(r=>r.label)).size===d.runs.length)
 const runs=d.runs.map(({label,cases,rows})=>{
  assert(Object.hasOwn(names,label))
  assert.equal(new Set(cases.map(r=>r.id)).size,cases.length)
  assert.equal(rows.length,cases.length*3)
  for(const [i,c] of cases.entries()){
   assert(Object.hasOwn(actions,c.id))
   assert(c.checks>0&&c.mutants>=c.escaped&&c.reference>=1)
   const attempts=rows.filter(v=>v.id===c.id)
   assert.deepEqual(attempts.map(v=>v.mode),modes.map((_,j)=>modes[(i+j)%3]))
   for(const v of attempts){
    for(const k of ['calls','tokens','agents','joined','parallel','interruptions','invalid','edits','workerEdits','hidden','checks','queries','cycles'])assert(Number.isSafeInteger(v[k])&&v[k]>=0)
    assert(v.calls>0&&v.parallel<=1&&v.joined<=v.agents)
    assert(v.mode==='team'||v.agents===0)
    assert(v.hidden<=c.checks&&v.checks===c.checks)
    assert.equal(v.accepted,v.local&&v.submitted&&v.stop==='freeze'&&v.review==='pass'&&v.hidden===v.checks)
   }
  }
  const arms=modes.map((mode,i)=>{
   const list=rows.filter(v=>v.mode===mode)
   const total=k=>sum(list,k)
   const byTask=cases.map(c=>list.find(v=>v.id===c.id))
   return {title:titles[i],mode,list:byTask,ok:total('accepted'),calls:total('calls'),tokens:total('tokens'),queries:total('queries'),
    agents:total('agents'),used:list.filter(v=>v.agents>0).length,invalid:total('invalid'),attempts:list.length}
  })
  const description=`The optional team used subagents on **${arms[2].used} of ${cases.length}** tasks. ${arms[2].used?'Each worker used the same local model.':'Every result in this cohort came from the coordinator alone.'}${arms.every(a=>a.ok===arms[0].ok)?' All three modes passed the same number of tasks.':''}`
  const report=`## ${names[label]}

${description}

| Mode | Accepted | Calls | Output tokens | Successful queries | Invalid actions | Subagents |
|---|---:|---:|---:|---:|---:|---:|
${arms.map(r=>`| ${r.title} | ${r.ok}/${r.attempts} | ${fmt(r.calls)} | ${fmt(r.tokens)} | ${r.queries} | ${r.invalid} | ${r.agents} |`).join('\n')}

| Task | Independent check | Valid solutions | Faults caught only by the audit | Faults caught by the audit |
|---|---|---:|---:|---:|
${cases.map(c=>`| ${c.id} | ${actions[c.id]} | ${c.reference} | ${c.escaped} | ${c.mutants} |`).join('\n')}

<details>
<summary>All ${rows.length} attempts in execution order</summary>

| Task | Mode | First edit | Final checks | Accepted | Calls | Tokens | Subagents | Invalid actions |
|---|---|---:|---:|---|---:|---:|---:|---:|
${rows.map(r=>`| ${r.id} | ${titles[modes.indexOf(r.mode)]} | ${r.first===null?'—':r.first+'/'+r.checks} | ${r.hidden}/${r.checks} | ${r.accepted?'Yes':'No'} | ${r.calls} | ${fmt(r.tokens)} | ${r.agents} | ${r.invalid} |`).join('\n')}

</details>`
  return {label,cases,rows,arms,description,report}
 })
 const first=runs.find(v=>v.label==='short')
 assert(first&&first.cases.length===6)
 const notes=first.arms.every(a=>a.ok===first.cases.length)&&first.arms[2].used===0?
  `**All three modes passed all ${first.cases.length} short requests.** The coordinator never delegated. The revised solo mode used ${first.arms[1].calls} calls, compared with ${first.arms[0].calls} for the earlier engine. These tasks show no quality gain from the extra work.`:
  `**${first.cases.length} short requests · ${first.rows.length} attempts.** ${first.description}`
 const report=`# Follow-up experiments

[Overview](../README.md) · [Paired study](RESULTS.md) · [Data](field.json) · [Generators](suites/) · [Calibration](replay-field.mjs)

![Calls and acceptance across three modes on six short requests](../art/field.svg)

These are additional projects generated after the two engine revisions were fixed. A pass requires the entire final task to survive its independent audit. This study has its own denominator.

* **Earlier solo** uses the engine from ${d.revisions[0].slice(0,12)} with the same project adapter as the other arms.
* **Revised solo** uses ${d.revisions[1].slice(0,12)} with structured failure evidence, trial changes and a read-only calculator.
* **Optional team** also enables delegation. The coordinator decides whether to use it. A single model slot serves every context sequentially.

Every task rotates the order of the three runs. All modes use the same local Qwen4 35B A3B deployment, high reasoning effort and fresh journals. Final checks run after every attempt in that cohort has frozen. An unchanged correct file is a valid outcome. The first edit column stays blank when there was no recorded first edit. Calls and tokens include completed worker replies. Failed tool actions include SQL and protocol errors. They can occur even on a task that ultimately passes.

${runs.map(v=>v.report).join('\n\n')}

## Recreate the inputs

Build with the optional SQLite calculator enabled. Run the following in a fresh checkout. The first command checks the scoring rules without a model. The second writes synthetic projects to a new directory. Neither contacts the model.

`+'\x60\x60\x60sh\nnode bench/replay-field.mjs --check\nnode bench/replay-field.mjs --write field-inputs\n\x60\x60\x60'+`

Use the [project interface](../docs/projects.md) to run a generated project such as `+'`field-inputs/short-ribbon`'+` with or without `+'`--team`'+`. A run on the current checkout measures the current engine. The earlier baseline used the shared project adapter and a pinned older engine. The exact model server and private session logs are excluded. Results here describe these samples only.`
 return {notes,report,first,runs}
}
