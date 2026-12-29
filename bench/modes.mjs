import assert from 'node:assert/strict'
export function modes(data){
 const [a,b]=data.rows
 assert.equal(data.format,1)
 assert.equal(data.model,'Qwen4 35B A3B')
 assert.equal(data.fixture,'folio')
 assert.equal(data.endpoints,1)
 assert.equal(data.effort,'high')
 assert(/^[a-f0-9]{12}$/.test(data.measuredVersion))
 assert.deepEqual(data.rows.map(v=>v.mode),['Solo','Delegated'])
 assert(a.proposals===0&&b.proposals===2&&b.readOnly===2&&a.peakWorkers===0&&b.peakWorkers===1)
 assert(a.total===b.total&&a.total>0&&a.workerCalls===0&&a.workerTokens===0&&b.workerTokens>0&&b.workerCalls>=2)
 const f=n=>n.toLocaleString('en-US')
 const calls=v=>v.parentCalls+v.workerCalls
 const tokens=v=>v.parentTokens+v.workerTokens
 const line=v=>{
   for(const [k,n] of Object.entries(v))if(!['mode','accepted'].includes(k))assert(Number.isSafeInteger(n)&&n>=0)
   assert(v.passed<=v.total&&(!v.accepted||v.passed===v.total))
   assert.equal(v.workerFiles,0)
   assert.equal(v.coordinatorEdits,1)
   return `| ${v.mode} | ${v.proposals} | ${v.parentCalls} + ${v.workerCalls} | ${f(tokens(v))} | ${v.passed}/${v.total} | ${v.accepted?'Pass':'Fail'} |`
 }
 const table=`| Mode | Subagents | Calls, lead + workers | Output tokens | Hidden | Verdict |
|---|---:|---:|---:|---:|---|
${data.rows.map(line).join('\n')}`
 const notes=`The same Qwen4 endpoint handled both runs. Two subagents reviewed rights and audio takes in separate contexts, one at a time. The coordinator edited all three files. ${data.identical?'The two frozen file trees were identical.':'The file trees differed.'} The solo run took **${calls(a)} calls** and the delegated run **${calls(b)}**. One project cannot establish which mode is more reliable.`
 const report=`## One endpoint study

[Project](../examples/folio.mjs) · [Data](folio.json) · [How delegation works](../docs/delegation.md)

${table}

${notes}

The operator asked for two independent reviews when delegation was available. This measures a requested workflow, not spontaneous task decomposition. The model chose read-only scopes. No child was credited for a file edit. The delegated run used ${f(b.parentTokens)} output tokens for the lead and ${f(b.workerTokens)} for the workers. Token and call counts cover completed model replies with receipts. The delegated run had ${b.interrupted} interrupted stream before the batch was assigned. Its incomplete token count is unknown.

Both candidates were frozen before scoring. The study first contemplated a third, multi-endpoint arm. It was withdrawn before scoring to keep the comparison on one server. The measured candidate had source fingerprint ${data.measuredVersion}. The CLI was then simplified to a single route. This pilot used a serial queue and does not measure simultaneous generation. Eight known-bad submissions also exercise the [validator](../tests/folio.mjs). These test injections are excluded from model results.`
 return {notes,report,table}
}

export function integration(d){
 assert(d.format===1&&d.model==='Qwen4 35B A3B'&&d.effort==='high'&&d.concurrency===1)
 assert.equal(d.fixture,'estuary')
 assert.equal(d.baseline,'8e9e86088926c25902ff9d5b099fda47f8585140')
 const [solo,team]=d.rows
 assert.deepEqual(d.rows.map(v=>v.mode),['solo','serial'])
 assert(solo.submissions===0&&solo.peak===0&&solo.batches===0)
 assert(team.peak===1&&team.batches===1&&team.joined===1&&team.workerEdits===2)
 assert.deepEqual(team.workers.map(w=>w.file).sort(),['queue.mjs','windows.mjs'])
 const sum=(v,k)=>v.reduce((s,t)=>s+t[k],0)
 for(const r of d.rows){
  assert.equal(r.calls,r.rootCalls+sum(r.workers,'calls'))
  assert.equal(r.tokens,r.rootTokens+sum(r.workers,'tokens'))
  assert.equal(r.workers.length,r.submissions)
  assert.equal(r.first,sum(r.components,'initial'))
  assert.equal(r.hidden,sum(r.components,'final'))
  assert.equal(r.checks,sum(r.components,'count'))
  assert(r.open.length&&r.open.every(v=>v.length===3&&v.every(n=>n>=0&&n<=4)))
  assert.deepEqual(r.components.map(c=>c.name),['availability','priority','integration'])
  assert(r.components.every(c=>c.count===30&&c.initial>=0&&c.initial<=c.count&&c.final===c.count))
  assert(r.accepted&&r.hidden===r.checks)
 }
 const show=r=>r.mode==='solo'?'Solo':'Delegated'
 const number=n=>n.toLocaleString('en-US')
 const ratio=(n,total)=>n+'/'+total
 const integrated=r=>ratio(r.components[2].initial,r.components[2].count)
 const notes=`On **Estuary**, the coordinator assigned two modules to subagents. The first merged version passed ${team.first}/${team.checks} withheld checks. The first solo version passed ${solo.first}/${solo.checks}. Both finished at **${team.hidden}/${team.checks}**. The solo run used ${solo.calls} calls and the delegated run used ${team.calls}.`
 const report=`## Integrating two worker edits

![Estuary. The modules passed individually, while the combined behavior needed repairs.](../art/estuary.svg)

[Project](../examples/estuary.mjs) · [Calibration](../tests/estuary.mjs) · [Data](estuary.json) · [Run instructions](../docs/delegation.md#try-a-code-project)

${notes}

| Mode | First edit | Final | Open tests after each revision | Calls, lead + workers | Output tokens | Interrupted replies |
|---|---:|---:|---|---:|---:|---:|
${d.rows.map(r=>`| ${show(r)} | ${ratio(r.first,r.checks)} | ${ratio(r.hidden,r.checks)} | ${r.open.map(x=>ratio(x.reduce((s,v)=>s+v,0),12)).join(' → ')} | ${r.rootCalls} + ${r.calls-r.rootCalls} | ${number(r.tokens)} | ${r.abandoned} |`).join('\n')}

Each revision can pass the library checks and still be wrong as an application. Both first edits passed all tests for availability and priority. The first combined run passed **${integrated(team)}** integration cases with worker edits and **${integrated(solo)}** in solo mode. Open checks exposed the integration failure. The harness graded both first edits retrospectively, after the final versions were frozen. The model never saw the withheld cases or these scores.

| Worker file | Calls | Output tokens |
|---|---:|---:|
${team.workers.map(w=>`| ${w.file} | ${w.calls} | ${number(w.tokens)} |`).join('\n')}

The request explicitly assigned both modules when delegation was enabled. Workers ran one at a time through the same model client. The lead retained the integration file and checked the combined result. This comparison measures a requested division of work. It does not show how often a model would delegate by itself.

The data covers one generated task with a pinned engine at ${d.baseline.slice(0,12)}. Each mode saw the same synthetic inputs and a fresh journal. A resumed run used the same deployment fingerprint. Only replies with complete receipts count toward calls and tokens. The audit includes 30 cases for each of three components. Calibration checked three seeds and rejected 13 deliberately faulty implementations, three of which passed the open tests.`
 return {notes,report}
}
