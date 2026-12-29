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
