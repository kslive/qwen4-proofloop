// One dataset drives the index, both score tables and all inline charts.
import fs from 'node:fs'
import {createHash} from 'node:crypto'
import {fileURLToPath} from 'node:url'
import {join} from 'node:path'
import assert from 'node:assert/strict'
import {field} from './field.mjs'
import {modes,integration} from './modes.mjs'
import {quality,recovery,workflow,contexts,workspace,fieldChart,estuaryChart,briefChart} from './figures.mjs'

const root=fileURLToPath(new URL('../',import.meta.url))
const read=f=>fs.readFileSync(join(root,f),'utf8')
function write(f,data){
 const body=data.trimEnd()+'\n'
 if(process.argv.includes('--check'))assert.equal(read(f),body,'Regenerate '+f)
 else fs.writeFileSync(join(root,f),body)
}
const d=JSON.parse(read('bench/results.json'))
const sum=(rows,k)=>rows.reduce((s,v)=>s+Number(v[k]),0)
const count=(rows,k)=>rows.filter(v=>v[k]===true).length
const fmt=n=>n.toLocaleString('en-US')
const verdict=v=>v===true?'Pass':v===false?'Fail':'Open'
const fraction=(rows,k)=>count(rows,k)+' / '+rows.length
const arm=(rows,k)=>rows.filter(v=>v.arm===k)
const projects=d.projects.filter(v=>v.set!=='pilot')
assert.equal(d.format,1)
assert.equal(d.model,'Qwen4 35B A3B')
assert.equal(d.context,1048576)
assert.equal(projects.length,20)
assert.equal(new Set(projects.map(v=>v.id)).size,20)
assert.equal(d.projects.length,21)
assert.equal(sum(projects,'reference'),626)
assert.equal(sum(projects,'held'),519)
assert(d.projects.every(v=>v.reference>v.initial&&v.held<=v.reference))
const groups=new Set()
const primary=[],repeats=[]
const seen=new Set()
for(const {label,rows} of d.series){
 assert.match(label,/^(main|holdout|repeat)-[0-9]+$/)
 assert(!groups.has(label));groups.add(label)
 const repeat=label.startsWith('repeat-')
 const pairs=new Set(rows.map(v=>v.id))
 assert.equal(rows.length,pairs.size*2)
 for(const id of pairs){
  const task=projects.find(v=>v.id===id)
  assert(task)
  if(!repeat){
   assert(!seen.has(id))
   seen.add(id)
   assert(label.startsWith(task.set+'-'))
  }else assert(seen.has(id))
  for(const a of ['control','full']){
   const one=rows.filter(v=>v.id===id&&v.arm===a)
   assert.equal(one.length,1)
   const r=one[0]
   assert.equal(r.stack,task.stack)
   assert.equal(r.total,task.held)
   assert(Number.isInteger(r.pass)&&r.pass>=0&&r.pass<=r.total)
   assert.equal(r.functional,r.pass===r.total)
   assert.equal(r.accepted,Boolean(r.claimed&&r.closed&&r.ready&&r.functional&&r.legal&&(a==='control'||r.review==='pass')))
   assert.equal(sum(Object.values(r.roles),'calls'),r.calls)
   assert.equal(sum(Object.values(r.roles),'tokens'),r.tokens)
   ;(repeat?repeats:primary).push({...r,label})
  }
 }
}
const passed=(rows,k)=>count(arm(rows,k),'accepted')
const compared=primary.length/2
const held=sum(arm(primary,'full'),'total')
const auditRows=d.compaction
assert.equal(auditRows.length,6)
assert.equal(d.pilot.length,2)
assert.equal(d.blind.length,7)
assert.equal(d.matrix.length,6)
assert(d.retrieval.some(v=>v.version==='initial'&&!v.closed))
for(const row of d.retrieval)if(row.closed)assert(row.received&&row.checks===2)
for(const v of d.cache){
 assert.equal(v.rows.length,6)
 for(const x of v.rows)assert(x.n===v.host&&x.cached>=0&&x.input>=x.cached)
}
const revised=d.retrieval.filter(v=>v.version==='revised')
const recent=d.ui.device3
const cache=d.cache.flatMap(v=>v.rows)
const flows=fraction(recent,'accepted')
const uiFrames=sum(recent,'visual')+' / '+sum(recent,'frames')
const recall=sum(auditRows,'pass')+' / '+sum(auditRows,'checks')
const obs=fraction(d.blind,'correct')
const cachedRows=cache.filter(v=>v.type==='tail'||v.type==='tail-again')
const observed=[...new Set(cachedRows.map(x=>fmt(x.cached)))].join(' and ')
const both=primary.filter(v=>v.arm==='full'&&v.accepted&&primary.some(x=>x.id===v.id&&x.arm==='control'&&x.accepted)).length
const fullOnly=passed(primary,'full')-both, controlOnly=passed(primary,'control')-both
const summary=compared?`**${compared} of ${projects.length} projects scored.** Proofloop passed **${passed(primary,'full')} / ${compared}** and control passed **${passed(primary,'control')} / ${compared}**. Both passed ${both}. Only Proofloop passed ${fullOnly}, only control passed ${controlOnly}, and neither passed ${compared-both-controlOnly-fullOnly}.${compared<projects.length?' These are interim results.':''}`:
 `**The paired trial is running.** The chart shows suite calibration. Each seeded project failed at least one check. The reference fixes passed ${sum(projects,'reference')} of ${sum(projects,'reference')}. No model success rate is available for this cohort yet.`
const qualityAlt=compared?`Accepted projects by stack. Proofloop ${passed(primary,'full')} of ${compared}, control ${passed(primary,'control')} of ${compared}`:`Fixture calibration. Seeded versions pass ${sum(projects,'initial')} of ${sum(projects,'reference')} checks and reference fixes pass all of them`
const notes=`The benchmark covers **${projects.length} synthetic projects** with ${sum(projects,'reference')} checks, including ${sum(projects,'held')} held out from the agent. Each arm uses the same standard Qwen4 weights, task files and editing tools. No cloud model grades the work.`
const split=rows=>['main','holdout'].map(g=>{
 const n=rows.filter(r=>r.group===g),z=n.length/2
 const name=g==='main'?'Main':'Transfer'
 return `| ${name} | ${z} / ${projects.filter(r=>r.set===g).length} | ${z?passed(n,'control'):'—'} | ${z?passed(n,'full'):'—'} | ${z?sum(arm(n,'full'),'total'):'—'} |`
}).join('\n')
const scoreTable=`| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |
|---|---:|---:|---:|---:|
${split(primary)}`
write('art/quality.svg',quality({projects,primary}))
write('art/recovery.svg',recovery(d))
write('art/workflow.svg',workflow())
const folio=JSON.parse(read('bench/folio.json'))
const study=modes(folio)
const codeData=JSON.parse(read('bench/estuary.json'))
const combined=integration(codeData)
write('art/estuary.svg',estuaryChart(codeData))
const followup=field(JSON.parse(read('bench/field.json')))
write('art/field.svg',fieldChart(followup.first))
write('bench/FIELD.md',followup.report)
write('art/contexts.svg',contexts(folio))
write('art/workspace.svg',workspace(JSON.parse(read('examples/dawn/proofloop.json'))))
const {checks:openDawn,audit:hiddenDawn,...sourceDawn}=JSON.parse(read('examples/dawn/proofloop.json'))
const firstBrief=JSON.parse(read('examples/dawn/brief.json'))
assert.deepEqual(firstBrief,{...sourceDawn,format:'proofloop/brief-1'})
write('art/brief.svg',briefChart(firstBrief))
const preview=`# Proofloop

![Proofloop — a mechanical hare carrying a loop of film across the mountains](art/cover.png)

**A C++20 agent harness for local Qwen4 35B A3B.** Work solo or delegate to other contexts of the same model. Both modes use a single endpoint. The harness tests the final files before accepting a task.

[Run it](#run-it) · [Subagents](#subagents) · [Results](#results) · [Recovery](#recovery) · [Projects](#projects) · [Architecture](docs/design.md) · [All measurements](bench/RESULTS.md) · [MIT](LICENSE)

![Scope, plan, edit, check, review and freeze. A failure sends the task back for repair.](art/workflow.svg)

## Run it

Build the controller, context selector, journal and screenshot sampler. The included replay is offline and scripted. Its first completion claim fails and triggers repair.

`
const fence=String.fromCharCode(96).repeat(3)
const readme=preview+`${fence}sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
node bin/proofloop.mjs demo
${fence}

[Dependencies and live inference](docs/quickstart.md) · [Bring a project](docs/projects.md) · [Start without tests](docs/brief.md) · [Write an adapter](examples/manifest.mjs) · [Browse the fixtures](fixtures/)

The C++ core handles verification, streaming, context selection and durable checkpoints. Node.js hosts the adapters and CLI.

## Subagents

A solo run keeps planning, edits and review in one loop. Enable delegation and the coordinator can ask for independent reviews or assign exclusive files to each worker. One available slot is sufficient. With more slots, the same server can process independent assignments concurrently.

${fence}sh
# Use a verified local deployment digest as described in the quickstart.
node bin/proofloop.mjs solve folio solo-run 8080 "$PIN"
node bin/proofloop.mjs solve folio team-run 8080 "$PIN" --team
${fence}

![One Qwen4 endpoint serves both the solo and delegated Folio workflows.](art/contexts.svg)

${study.notes}

${combined.notes} [See the integration checks](bench/RESULTS.md#integrating-two-worker-edits)

[Isolation and restart](docs/delegation.md) · [Study details](bench/RESULTS.md#one-endpoint-study) · [Research notes](docs/research.md)

## Results

${notes}

${summary}

![${qualityAlt}](art/quality.svg)

${scoreTable}

A project counts once. It must pass the hidden checks and meet every delivery requirement, including a valid regression test where requested. The paired study uses a fixed controller. Later features have separate evaluations. The [full scorecard](bench/RESULTS.md) separates pilots, false completion claims, first edits, repeats and partial runs. [Method](docs/method.md) · [Data](bench/results.json)

### Follow-up tests

![Six short requests in three modes. Each column represents one complete task.](art/field.svg)

${followup.notes} [Attempts and scoring rules](bench/FIELD.md)

## Recovery

![The controller compacts a long event history and retrieves one archived record after restart](art/recovery.svg)

* **${recall} state checks passed.** The journal kept the full history. The largest history spanned ${fmt(Math.max(...auditRows.map(v=>v.history)))} estimated tokens across multiple turns. The model received only the selected working set.
* **${fraction(revised,'closed')} revised retrievals passed.** In the first attempt the model found the record but repeated the same lookup. The next protocol paired the completed query with its result and flagged redundant reads.
* **${fraction(cache,'correct')} cache probes returned current values.** The server reused ${observed} prefix tokens on tail-only changes. Every model response and final audit runs afresh.

[Context packing](src/compact.cpp) · [Transactional journal](src/ledger.cpp) · [Cache boundaries](docs/design.md#cache-boundaries)

## Projects

[Bring a new project](docs/projects.md) with a brief, a list of files and independent checks. The controller reads the project at runtime. A successful run exports a verified copy and leaves the original files untouched.

**No test suite yet?** [Start with a brief](docs/brief.md). Qwen4 can draft checks in a separate context. Its own checks can produce a candidate. Only independent checks can approve delivery.

${fence}sh
node bin/proofloop.mjs inspect examples/dawn
node bin/proofloop.mjs work examples/dawn first-run 8080 "$PIN"
${fence}

The [Dawn example](examples/dawn/proofloop.json) uses the optional SQLite calculator. The same project also supports \`--team\`. The catalog below uses the same controller with different validators.

| Area | Example project | What the verifier checks |
|---|---|---|
| Swift | [Text editing](fixtures/atlas.mjs) | Selection ranges, emoji edits and undo |
| Kotlin/JVM | [Booking changes](fixtures/cabin.mjs) | Atomic moves and recovery on failure |
| React Native | [Live search](fixtures/lantern.mjs) | Interaction traces, network changes and stale results |
| JavaScript | [Build scheduler](fixtures/switchyard.mjs) | Dependency ordering and build waves |
| Structured data | [Ledger reconciliation](fixtures/mosaic.mjs) | Agreement between records and a report |

The [device experiment](docs/android.md) is a separate check of screen reading, input and recovery. It contributes no points to the paired benchmark.

---

Synthetic research only. These experiments do not establish reliability on arbitrary codebases. The repository excludes model weights, user sessions, raw prompts from runs, credentials, signing files and deployment settings. [Rebuild the figures](bench/render.mjs) · [License](LICENSE)`
// Keep localized evidence in the individual experiment reports.
function checkFrontPage(md){
 assert(!/\p{Script=Cyrillic}/u.test(md),'Non-English text in the overview')
 const poster=createHash('sha256').update(fs.readFileSync(join(root,'art/cover.png'))).digest('hex')
 assert.equal(poster,'e150fea811a306f1391a83fe5465b861c339c0a9234a34b6c2f401cfeeb173b7','Review the replacement cover for visible text')
 const allowed=new Set(['art/cover.png','art/workflow.svg','art/contexts.svg','art/quality.svg','art/recovery.svg','art/field.svg'])
 const refs=[...md.matchAll(/(?:!\[[^\]]*\]\(|<img\b[^>]*\bsrc=")([^)" ]+)/g)].map(v=>v[1])
 assert.deepEqual(new Set(refs),allowed,'Review all new inline images before publishing')
 for(const src of refs){
  if(src.endsWith('.svg')){
   const svg=read(src)
   assert(!/\p{Script=Cyrillic}/u.test(svg),'Localized graphic on the overview')
   assert(!/<(?:image|script|foreignObject)\b/i.test(svg))
  }
 }
}
checkFrontPage(readme)
write('README.md',readme)

const mdRows=(rows,f)=>rows.map(f).join('\n')
const link=v=>'['+v.id+'](../fixtures/'+v.id+'.mjs)'
function failures(rows){
 const missed=rows.filter(v=>!v.accepted)
 if(!missed.length)return ''
 const reasons=r=>[
  r.stop==='stalled'?'no progress after changing strategy':'',
  !r.claimed?'no final submission':'',
  !r.ready?'open checks failed':'',
  !r.functional?'held-out behavior failed':'',
  !r.legal?'authored regression failed independent validation':'',
  r.arm==='full'&&r.ready&&r.review!=='pass'?'review incomplete':''
 ].filter(Boolean).join(', ')||'required evidence missing'
 return ['### Why submissions fell short','',
  '| Project | Arm | Held-out behavior | What prevented acceptance |','|---|---|---:|---|',
  mdRows(missed,r=>'| '+link(r)+' | '+r.arm+' | '+r.pass+' / '+r.total+' | '+reasons(r)+' |')
 ].join('\n')
}
function scored(rows){
 if(!rows.length)return 'No complete pairs in this cohort yet.'
 return `| Project | Arm | Accepted | First hidden | Final hidden | Submitted | Local | Review | Edits | Calls | Output tokens |
|---|---|---|---:|---:|---|---|---|---:|---:|---:|
${mdRows(rows,r=>`| ${link(r)} | ${r.arm} | ${verdict(r.accepted)} | ${r.first?r.first.pass+'/'+r.first.total:'—'} | ${r.pass}/${r.total} | ${r.claimed?'Yes':'No'} | ${verdict(r.ready)} | ${r.review??'—'} | ${r.edits} | ${r.calls} | ${fmt(r.tokens)} |`)}

| Arm | Accepted | Hidden checks | Rejected after claiming done | Stalled | Format errors | Interrupted calls | Model time |
|---|---:|---:|---:|---:|---:|---:|---:|
${mdRows(['control','full'],k=>{
 const q=arm(rows,k)
 return `| ${k} | ${fraction(q,'accepted')} | ${sum(q,'pass')} / ${sum(q,'total')} | ${q.filter(v=>v.claimed&&!v.accepted).length} | ${q.filter(v=>v.stop==='stalled').length} | ${sum(q,'protocolErrors')} | ${sum(q,'interruptions')} | ${(sum(q,'modelMs')/60000).toFixed(1)} min |`
})}`
}
const catalog=`## Fixture calibration

${notes}

| Project | Set | Stack | Seeded checks passed | Reference checks passed | Held out | Files changed in fix |
|---|---|---|---:|---:|---:|---:|
${mdRows(d.projects,p=>`| ${link(p)} | ${p.set} | ${p.stack} | ${p.initial} / ${p.reference} | ${p.reference} / ${p.reference} | ${p.held} | ${p.modified} |`)}

The seeded and reference columns cover both visible and hidden tests. The pilot runs separately.`
const intro=`# Scorecard

[Overview](../README.md) · [Protocol](../docs/method.md) · [Follow-up tests](FIELD.md) · [JSON](results.json) · [Pilots](#pilots) · [Subagents](#one-endpoint-study) · [Memory](#memory) · [Android](#android) · [Calibration](#fixture-calibration)

## Paired tasks

${summary}

${scoreTable}

${scored(primary)}

${failures(primary)}

“First hidden” grades the first edited tree after freezing the entire block. “Final hidden” measures functional correctness. A task may still fail because the solver supplied an invalid regression test, did not submit, or lacked fresh evidence. Interruptions count abandoned in-flight turns. A partial response has no measured output token total. Times exclude queueing, setup and compilation.

## Clean repeats

${scored(repeats)}

${failures(repeats)}

A second run starts with an empty task directory. It does not replace the first attempt or add another project to the main denominator.

${study.report}

${combined.report}

## Pilots

The independent pilot [relay](../fixtures/relay.mjs) exercises offline queue recovery. Only the high-effort pilot below had two completed submissions. The protocol changed after calibration.

| Arm | Accepted | Hidden | Edits | Checks run | Calls | Format errors | Output tokens | Recorded time |
|---|---|---:|---:|---:|---:|---:|---:|---:|
${mdRows(d.pilot,r=>`| ${r.arm} | ${verdict(r.accepted)} | ${r.pass}/${r.total} | ${r.edits} | ${r.tests} | ${r.calls} | ${r.protocolErrors} | ${fmt(r.tokens)} | ${(r.ms/1000).toFixed(1)} s |`)}

| Excluded run | Arm | Effort | Calls | Output tokens | Accepted | Reason for excluding the pair |
|---|---|---|---:|---:|---|---|
${mdRows(d.otherPilots,r=>`| ${r.run} | ${r.arm} | ${r.effort} | ${r.calls} | ${fmt(r.tokens)} | ${verdict(r.accepted)} | ${r.reason==='stream-error'?'Control stream ended early':'Early protocol imposed an output cap'} |`)}

The low-effort full arm passed its own 36 hidden checks. The matching control did not finish. Counts cover receipts that arrived in full. An open run has no final score.

## Memory

### State across restarts

| Node | Round | Context before selection | Compacted | Prompt sent | Generated | Fields | Time |
|---|---:|---:|---|---:|---:|---:|---:|
${mdRows(auditRows,r=>`| ${r.host} | ${r.phase} | ${fmt(r.history)} | ${r.compacted?'Yes':'No'} | ${r.promptTokens} | ${r.tokens} | ${r.pass}/${r.checks} | ${r.inferenceMs} ms |`)}

Round zero is a short control. The selector adds a guard and per-item costs to its estimate. The two large rounds tokenize history before selection and exercise crash recovery. Prompt counts come from the server. They show how little needed to reach inference.

### Archive retrieval

| Protocol | Node | Rows | Estimated history | Largest prompt sent | Looked up value | Compactions | Calls | Final checks | Accepted |
|---|---:|---:|---:|---:|---|---:|---:|---:|---|
${mdRows(d.retrieval,r=>`| ${r.version} | ${r.n} | ${fmt(r.lines)} | ${fmt(r.measured)} | ${fmt(r.peak)} | ${r.received?'Yes':'No'} | ${r.compactions} | ${r.steps} | ${r.checks}/2 | ${verdict(r.closed)} |`)}

A fresh value is available only in the archived event. The lookup must precede exposure of that value. A run can find the value and still fail to submit it. The revised tool reports exact matching lines alongside the query and highlights repeated reads. The initial attempt on node 1 yielded before a reply arrived.

### Backend prefix reuse

| Node | Change | Input | Cached | Evaluated | Generated | Time | Current answer |
|---|---|---:|---:|---:|---:|---:|---|
${mdRows(cache,r=>`| ${r.n} | ${r.type} | ${fmt(r.input)} | ${r.cached??'—'} | ${r.processed??'—'} | ${r.generated} | ${r.time} ms | ${verdict(r.correct)} |`)}

Each request changes its nonce. The head mutation changes the session near the start. The file mutation changes the active revision after the shared prefix. Cached and evaluated counts are independent server counter deltas on an otherwise idle test endpoint. This probe uses thinking off. It measures reuse and correctness, with no speedup inferred from elapsed time.

## Android

The model operates a synthetic fixture on an isolated Android emulator. The final retest passed **${flows} flows**, with **${uiFrames} frames** passing layout checks. The independent image-only probe scored **${obs}**. Each attempt reports local persisted state and a separate visual decision. A passing edit may still have a bad frame. The first protocol repeated an unchanged action. A subsequent run exposed stale geometry after scrolling.

| Run | Case | Persisted | Good frames | Crash injected | Reconciled | Accepted | Calls | Output tokens |
|---|---|---|---:|---|---|---|---:|---:|
${Object.entries(d.ui).map(([stage,values])=>mdRows(values,r=>`| ${stage} | ${r.k} | ${verdict(r.verified)} | ${r.visual}/${r.frames} | ${r.crash?'Yes':'No'} | ${r.reconciled?'Yes':'—'} | ${verdict(r.accepted)} | ${r.calls} | ${fmt(r.tokens)} |`)).join('\n')}

| Build | Profile | Resolution | Font scale | Regions | Lowest contrast | Layout | Violations |
|---|---|---|---:|---:|---:|---|---|
${mdRows(d.matrix,r=>`| ${r.variant} | ${r.screen} | ${r.width} × ${r.height} | ${r.font} | ${r.sampled} | ${r.minimumContrast.toFixed(2)} | ${verdict(r.passed)} | ${r.violations.join(', ')||'—'} |`)}

The fixture matrix compares two deliberately different builds. The separate scrolling control passed ${fraction(d.scrolled,'pass')} frames.

### Image-only probes

| Frame | Title matched | Ellipsis classification | Wrap classification | Correct | Output tokens |
|---|---|---|---|---|---:|
${mdRows(d.blind,r=>`| ${r.n} | ${verdict(r.title)} | ${verdict(r.ellipsisOK)} | ${verdict(r.wrapOK)} | ${verdict(r.correct)} | ${r.tokens} |`)}

These seven images cover specific labels in one app. The probe received no layout tree or answer key. See the [limitations](../docs/android.md).

${catalog}`
write('bench/RESULTS.md',intro)
console.log('Verified',compared,'primary pairs,',held,'held-out checks per arm,',repeats.length/2,'repeat pairs.')
