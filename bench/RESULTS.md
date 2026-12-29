# Scorecard

[Overview](../README.md) · [Protocol](../docs/method.md) · [Follow-up tests](FIELD.md) · [JSON](results.json) · [Pilots](#pilots) · [Subagents](#one-endpoint-study) · [Memory](#memory) · [Android](#android) · [Calibration](#fixture-calibration)

## Paired tasks

**8 of 20 projects scored.** Proofloop passed **6 / 8** and control passed **6 / 8**. Both passed 5. Only Proofloop passed 1, only control passed 1, and neither passed 1. These are interim results.

| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |
|---|---:|---:|---:|---:|
| Main | 8 / 12 | 6 | 6 | 234 |
| Transfer | 0 / 8 | — | — | — |

| Project | Arm | Accepted | First hidden | Final hidden | Submitted | Local | Review | Edits | Calls | Output tokens |
|---|---|---|---:|---:|---|---|---|---:|---:|---:|
| [atlas](../fixtures/atlas.mjs) | control | Fail | 28/28 | 28/28 | Yes | Pass | — | 3 | 6 | 175,083 |
| [atlas](../fixtures/atlas.mjs) | full | Fail | 28/28 | 28/28 | No | Fail | — | 4 | 12 | 239,392 |
| [cabin](../fixtures/cabin.mjs) | control | Pass | 34/34 | 34/34 | Yes | Pass | — | 1 | 3 | 20,298 |
| [cabin](../fixtures/cabin.mjs) | full | Pass | 34/34 | 34/34 | Yes | Pass | pass | 1 | 5 | 33,122 |
| [fern](../fixtures/fern.mjs) | control | Pass | 0/28 | 28/28 | Yes | Pass | — | 4 | 8 | 74,677 |
| [fern](../fixtures/fern.mjs) | full | Pass | 28/28 | 28/28 | Yes | Pass | pass | 1 | 5 | 43,218 |
| [opal](../fixtures/opal.mjs) | control | Pass | 31/31 | 31/31 | Yes | Pass | — | 1 | 3 | 28,892 |
| [opal](../fixtures/opal.mjs) | full | Pass | 31/31 | 31/31 | Yes | Pass | pass | 2 | 7 | 58,821 |
| [tide](../fixtures/tide.mjs) | control | Pass | 0/24 | 24/24 | Yes | Pass | — | 3 | 9 | 91,394 |
| [tide](../fixtures/tide.mjs) | full | Pass | 24/24 | 24/24 | Yes | Pass | pass | 2 | 7 | 48,695 |
| [copper](../fixtures/copper.mjs) | control | Pass | 28/28 | 28/28 | Yes | Pass | — | 1 | 3 | 28,242 |
| [copper](../fixtures/copper.mjs) | full | Pass | 28/28 | 28/28 | Yes | Pass | pass | 2 | 6 | 44,519 |
| [lantern](../fixtures/lantern.mjs) | control | Pass | 25/25 | 25/25 | Yes | Pass | — | 2 | 6 | 45,782 |
| [lantern](../fixtures/lantern.mjs) | full | Fail | 0/25 | 25/25 | Yes | Pass | pass | 3 | 15 | 272,231 |
| [panorama](../fixtures/panorama.mjs) | control | Fail | 0/36 | 0/36 | Yes | Pass | — | 2 | 4 | 36,214 |
| [panorama](../fixtures/panorama.mjs) | full | Pass | 36/36 | 36/36 | Yes | Pass | pass | 1 | 5 | 28,464 |

| Arm | Accepted | Hidden checks | Rejected after claiming done | Stalled | Format errors | Interrupted calls | Model time |
|---|---:|---:|---:|---:|---:|---:|---:|
| control | 6 / 8 | 198 / 234 | 2 | 0 | 1 | 3 | 65.3 min |
| full | 6 / 8 | 234 / 234 | 1 | 1 | 4 | 1 | 106.1 min |

### Why submissions fell short

| Project | Arm | Held-out behavior | What prevented acceptance |
|---|---|---:|---|
| [atlas](../fixtures/atlas.mjs) | control | 28 / 28 | authored regression failed independent validation |
| [atlas](../fixtures/atlas.mjs) | full | 28 / 28 | no progress after changing strategy, no final submission, open checks failed, authored regression failed independent validation |
| [lantern](../fixtures/lantern.mjs) | full | 25 / 25 | authored regression failed independent validation |
| [panorama](../fixtures/panorama.mjs) | control | 0 / 36 | held-out behavior failed |

“First hidden” grades the first edited tree after freezing the entire block. “Final hidden” measures functional correctness. A task may still fail because the solver supplied an invalid regression test, did not submit, or lacked fresh evidence. Interruptions count abandoned in-flight turns. A partial response has no measured output token total. Times exclude queueing, setup and compilation.

## Clean repeats

No complete pairs in this cohort yet.



A second run starts with an empty task directory. It does not replace the first attempt or add another project to the main denominator.

## One endpoint study

[Project](../examples/folio.mjs) · [Data](folio.json) · [How delegation works](../docs/delegation.md)

| Mode | Subagents | Calls, lead + workers | Output tokens | Hidden | Verdict |
|---|---:|---:|---:|---:|---|
| Solo | 0 | 5 + 0 | 5,007 | 8/8 | Pass |
| Delegated | 2 | 6 + 4 | 9,296 | 8/8 | Pass |

The same Qwen4 endpoint handled both runs. Two subagents reviewed rights and audio takes in separate contexts, one at a time. The coordinator edited all three files. The two frozen file trees were identical. The solo run took **5 calls** and the delegated run **10**. One project cannot establish which mode is more reliable.

The operator asked for two independent reviews when delegation was available. This measures a requested workflow, not spontaneous task decomposition. The model chose read-only scopes. No child was credited for a file edit. The delegated run used 7,815 output tokens for the lead and 1,481 for the workers. Token and call counts cover completed model replies with receipts. The delegated run had 1 interrupted stream before the batch was assigned. Its incomplete token count is unknown.

Both candidates were frozen before scoring. The study first contemplated a third, multi-endpoint arm. It was withdrawn before scoring to keep the comparison on one server. The measured candidate had source fingerprint 513c5348936e. The CLI was then simplified to a single route. This pilot used a serial queue and does not measure simultaneous generation. Eight known-bad submissions also exercise the [validator](../tests/folio.mjs). These test injections are excluded from model results.

## Integrating two worker edits

![Estuary. The modules passed individually, while the combined behavior needed repairs.](../art/estuary.svg)

[Project](../examples/estuary.mjs) · [Calibration](../tests/estuary.mjs) · [Data](estuary.json) · [Run instructions](../docs/delegation.md#try-a-code-project)

On **Estuary**, the coordinator assigned two modules to subagents. The first merged version passed 60/90 withheld checks. The first solo version passed 69/90. Both finished at **90/90**. The solo run used 8 calls and the delegated run used 14.

| Mode | First edit | Final | Open tests after each revision | Calls, lead + workers | Output tokens | Interrupted replies |
|---|---:|---:|---|---:|---:|---:|
| Solo | 69/90 | 90/90 | 10/12 → 10/12 → 12/12 | 8 + 0 | 71,122 | 2 |
| Delegated | 60/90 | 90/90 | 9/12 → 12/12 | 6 + 8 | 80,357 | 1 |

Each revision can pass the library checks and still be wrong as an application. Both first edits passed all tests for availability and priority. The first combined run passed **0/30** integration cases with worker edits and **9/30** in solo mode. Open checks exposed the integration failure. The harness graded both first edits retrospectively, after the final versions were frozen. The model never saw the withheld cases or these scores.

| Worker file | Calls | Output tokens |
|---|---:|---:|
| windows.mjs | 3 | 10,719 |
| queue.mjs | 5 | 4,539 |

The request explicitly assigned both modules when delegation was enabled. Workers ran one at a time through the same model client. The lead retained the integration file and checked the combined result. This comparison measures a requested division of work. It does not show how often a model would delegate by itself.

The data covers one generated task with a pinned engine at 8e9e86088926. Each mode saw the same synthetic inputs and a fresh journal. A resumed run used the same deployment fingerprint. Only replies with complete receipts count toward calls and tokens. The audit includes 30 cases for each of three components. Calibration checked three seeds and rejected 13 deliberately faulty implementations, three of which passed the open tests.

## Pilots

The independent pilot [relay](../fixtures/relay.mjs) exercises offline queue recovery. Only the high-effort pilot below had two completed submissions. The protocol changed after calibration.

| Arm | Accepted | Hidden | Edits | Checks run | Calls | Format errors | Output tokens | Recorded time |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| control | Pass | 36/36 | 1 | 1 | 5 | 2 | 34,731 | 260.3 s |
| full | Pass | 36/36 | 3 | 3 | 9 | 0 | 86,866 | 643.5 s |

| Excluded run | Arm | Effort | Calls | Output tokens | Accepted | Reason for excluding the pair |
|---|---|---|---:|---:|---|---|
| pilot-01 | control | high | 3 | 12,241 | Open | Early protocol imposed an output cap |
| pilot-01 | full | high | 3 | 6,203 | Open | Early protocol imposed an output cap |
| pilot-03 | control | low | 5 | 69,420 | Open | Control stream ended early |
| pilot-03 | full | low | 7 | 32,208 | Pass | Control stream ended early |

The low-effort full arm passed its own 36 hidden checks. The matching control did not finish. Counts cover receipts that arrived in full. An open run has no final score.

## Memory

### State across restarts

| Node | Round | Context before selection | Compacted | Prompt sent | Generated | Fields | Time |
|---|---:|---:|---|---:|---:|---:|---:|
| 1 | 0 | 1,857 | No | 334 | 90 | 6/6 | 1002 ms |
| 1 | 1 | 1,004,850 | Yes | 356 | 90 | 6/6 | 861 ms |
| 1 | 2 | 2,053,872 | Yes | 357 | 62 | 6/6 | 548 ms |
| 2 | 0 | 1,857 | No | 335 | 89 | 6/6 | 1483 ms |
| 2 | 1 | 1,004,853 | Yes | 357 | 89 | 6/6 | 747 ms |
| 2 | 2 | 2,053,873 | Yes | 354 | 92 | 6/6 | 807 ms |

Round zero is a short control. The selector adds a guard and per-item costs to its estimate. The two large rounds tokenize history before selection and exercise crash recovery. Prompt counts come from the server. They show how little needed to reach inference.

### Archive retrieval

| Protocol | Node | Rows | Estimated history | Largest prompt sent | Looked up value | Compactions | Calls | Final checks | Accepted |
|---|---:|---:|---:|---:|---|---:|---:|---:|---|
| initial | 2 | 32,000 | 1,470,802 | 1,776 | Yes | 5 | 6 | 0/2 | Fail |
| revised | 1 | 32,000 | 1,470,823 | 7,821 | Yes | 12 | 14 | 2/2 | Pass |
| revised | 2 | 32,000 | 1,470,822 | 1,977 | Yes | 4 | 6 | 2/2 | Pass |

A fresh value is available only in the archived event. The lookup must precede exposure of that value. A run can find the value and still fail to submit it. The revised tool reports exact matching lines alongside the query and highlights repeated reads. The initial attempt on node 1 yielded before a reply arrived.

### Backend prefix reuse

| Node | Change | Input | Cached | Evaluated | Generated | Time | Current answer |
|---|---|---:|---:|---:|---:|---:|---|
| 1 | cold | 10,956 | 0 | 10956 | 32 | 3274 ms | Pass |
| 1 | tail | 10,954 | 10240 | 714 | 31 | 542 ms | Pass |
| 1 | head | 10,954 | 0 | 10954 | 31 | 3000 ms | Pass |
| 1 | tail-again | 10,956 | 10240 | 716 | 33 | 595 ms | Pass |
| 1 | file | 10,953 | 10240 | 713 | 32 | 661 ms | Pass |
| 1 | return | 10,956 | 10240 | 716 | 32 | 546 ms | Pass |
| 2 | cold | 10,953 | 0 | 10953 | 31 | 3957 ms | Pass |
| 2 | tail | 10,954 | 10240 | 714 | 32 | 566 ms | Pass |
| 2 | head | 10,950 | 0 | 10950 | 28 | 3376 ms | Pass |
| 2 | tail-again | 10,951 | 10240 | 711 | 29 | 567 ms | Pass |
| 2 | file | 10,952 | 10240 | 712 | 29 | 994 ms | Pass |
| 2 | return | 10,952 | 10240 | 712 | 31 | 549 ms | Pass |

Each request changes its nonce. The head mutation changes the session near the start. The file mutation changes the active revision after the shared prefix. Cached and evaluated counts are independent server counter deltas on an otherwise idle test endpoint. This probe uses thinking off. It measures reuse and correctness, with no speedup inferred from elapsed time.

## Android

The model operates a synthetic fixture on an isolated Android emulator. The final retest passed **2 / 2 flows**, with **21 / 21 frames** passing layout checks. The independent image-only probe scored **7 / 7**. Each attempt reports local persisted state and a separate visual decision. A passing edit may still have a bad frame. The first protocol repeated an unchanged action. A subsequent run exposed stale geometry after scrolling.

| Run | Case | Persisted | Good frames | Crash injected | Reconciled | Accepted | Calls | Output tokens |
|---|---|---|---:|---|---|---|---:|---:|
| device1 | small | Pass | 9/9 | Yes | Yes | Pass | 9 | 116 |
| device1 | long | Fail | 3/3 | No | — | Fail | 4 | 69 |
| device2 | long | Pass | 9/9 | No | — | Pass | 9 | 122 |
| device2 | second | Pass | 9/9 | No | — | Pass | 9 | 124 |
| device2 | edge | Pass | 11/12 | No | — | Fail | 11 | 139 |
| device2 | small | Pass | 11/11 | Yes | Yes | Pass | 10 | 138 |
| device3 | edge | Pass | 11/11 | No | — | Pass | 11 | 154 |
| device3 | small | Pass | 10/10 | Yes | Yes | Pass | 10 | 133 |

| Build | Profile | Resolution | Font scale | Regions | Lowest contrast | Layout | Violations |
|---|---|---|---:|---:|---:|---|---|
| broken | regular | 1080 × 2160 | 1 | 19 | 5.82 | Fail | hitbox |
| broken | compact | 864 × 1836 | 1.4 | 15 | 5.82 | Fail | content-height, hitbox, truncated |
| broken | roomy | 1280 × 2280 | 1.25 | 19 | 5.82 | Fail | content-height, hitbox |
| fixed | regular | 1080 × 2160 | 1 | 18 | 5.82 | Pass | — |
| fixed | compact | 864 × 1836 | 1.4 | 14 | 5.82 | Pass | — |
| fixed | roomy | 1280 × 2280 | 1.25 | 19 | 5.82 | Pass | — |

The fixture matrix compares two deliberately different builds. The separate scrolling control passed 9 / 9 frames.

### Image-only probes

| Frame | Title matched | Ellipsis classification | Wrap classification | Correct | Output tokens |
|---|---|---|---|---|---:|
| 0 | Pass | Pass | Pass | Pass | 41 |
| 1 | Pass | Pass | Pass | Pass | 41 |
| 2 | Pass | Pass | Pass | Pass | 41 |
| 3 | Pass | Pass | Pass | Pass | 41 |
| 4 | Pass | Pass | Pass | Pass | 43 |
| 5 | Pass | Pass | Pass | Pass | 41 |
| 6 | Pass | Pass | Pass | Pass | 41 |

These seven images cover specific labels in one app. The probe received no layout tree or answer key. See the [limitations](../docs/android.md).

## Fixture calibration

The benchmark covers **20 synthetic projects** with 626 checks, including 519 held out from the agent. Each arm uses the same standard Qwen4 weights, task files and editing tools. No cloud model grades the work.

| Project | Set | Stack | Seeded checks passed | Reference checks passed | Held out | Files changed in fix |
|---|---|---|---:|---:|---:|---:|
| [archipelago](../fixtures/archipelago.mjs) | holdout | js | 1 / 43 | 43 / 43 | 36 | 4 |
| [atlas](../fixtures/atlas.mjs) | main | swift | 1 / 34 | 34 / 34 | 28 | 3 |
| [boardwalk](../fixtures/boardwalk.mjs) | holdout | artifact | 9 / 16 | 16 / 16 | 11 | 3 |
| [cabin](../fixtures/cabin.mjs) | main | kt | 0 / 39 | 39 / 39 | 34 | 3 |
| [canopy](../fixtures/canopy.mjs) | holdout | artifact | 0 / 15 | 15 / 15 | 11 | 3 |
| [copper](../fixtures/copper.mjs) | main | kt | 1 / 34 | 34 / 34 | 28 | 4 |
| [fern](../fixtures/fern.mjs) | main | rn | 0 / 33 | 33 / 33 | 28 | 3 |
| [gallery](../fixtures/gallery.mjs) | holdout | rn | 0 / 30 | 30 / 30 | 24 | 3 |
| [harbor](../fixtures/harbor.mjs) | main | kt | 1 / 37 | 37 / 37 | 32 | 4 |
| [lantern](../fixtures/lantern.mjs) | main | rn | 0 / 29 | 29 / 29 | 25 | 3 |
| [mosaic](../fixtures/mosaic.mjs) | holdout | artifact | 3 / 20 | 20 / 20 | 16 | 3 |
| [opal](../fixtures/opal.mjs) | main | js | 1 / 35 | 35 / 35 | 31 | 4 |
| [panorama](../fixtures/panorama.mjs) | main | js | 0 / 42 | 42 / 42 | 36 | 5 |
| [pollen](../fixtures/pollen.mjs) | main | rn | 0 / 29 | 29 / 29 | 24 | 3 |
| [portage](../fixtures/portage.mjs) | holdout | artifact | 2 / 17 | 17 / 17 | 13 | 3 |
| [relay](../fixtures/relay.mjs) | pilot | js | 1 / 43 | 43 / 43 | 36 | 4 |
| [riverbed](../fixtures/riverbed.mjs) | holdout | swift | 1 / 34 | 34 / 34 | 28 | 3 |
| [sundial](../fixtures/sundial.mjs) | main | swift | 0 / 34 | 34 / 34 | 28 | 3 |
| [switchyard](../fixtures/switchyard.mjs) | main | js | 0 / 40 | 40 / 40 | 34 | 3 |
| [terminus](../fixtures/terminus.mjs) | holdout | kt | 6 / 34 | 34 / 34 | 28 | 3 |
| [tide](../fixtures/tide.mjs) | main | swift | 2 / 31 | 31 / 31 | 24 | 4 |

The seeded and reference columns cover both visible and hidden tests. The pilot runs separately.
