# Scorecard

[Overview](../README.md) · [Protocol](../docs/method.md) · [Follow-up tests](FIELD.md) · [Native trials](NATIVE.md) · [JSON](results.json) · [Pilots and memory](ARCHIVE.md) · [Calibration](#fixture-calibration)

## Paired tasks

**12 of 20 projects scored.** Proofloop passed **9 / 12** and control passed **9 / 12**. Both passed 8. Only Proofloop passed 1, only control passed 1, and neither passed 2. These are interim results.

![Complete tasks and functional checks](../art/quality.svg)

| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |
|---|---:|---:|---:|---:|
| Main | 12 / 12 | 9 | 9 | 352 |
| Holdout | 0 / 8 | — | — | — |

Across all functional checks, the control passed **284/352** and Proofloop passed **328/352**. A whole task also needs a successful submission and every required check.

| Project | Arm | Accepted | First hidden | Final hidden | Submitted | Local | Review | Edits | Calls | Output tokens |
|---|---|---|---:|---:|---|---|---|---:|---:|---:|
| [atlas](../fixtures/atlas.json) | control | Fail | 28/28 | 28/28 | Yes | Pass | — | 3 | 6 | 175,083 |
| [atlas](../fixtures/atlas.json) | full | Fail | 28/28 | 28/28 | No | Fail | — | 4 | 12 | 239,392 |
| [cabin](../fixtures/cabin.json) | control | Pass | 34/34 | 34/34 | Yes | Pass | — | 1 | 3 | 20,298 |
| [cabin](../fixtures/cabin.json) | full | Pass | 34/34 | 34/34 | Yes | Pass | pass | 1 | 5 | 33,122 |
| [fern](../fixtures/fern.json) | control | Pass | 0/28 | 28/28 | Yes | Pass | — | 4 | 8 | 74,677 |
| [fern](../fixtures/fern.json) | full | Pass | 28/28 | 28/28 | Yes | Pass | pass | 1 | 5 | 43,218 |
| [opal](../fixtures/opal.json) | control | Pass | 31/31 | 31/31 | Yes | Pass | — | 1 | 3 | 28,892 |
| [opal](../fixtures/opal.json) | full | Pass | 31/31 | 31/31 | Yes | Pass | pass | 2 | 7 | 58,821 |
| [tide](../fixtures/tide.json) | control | Pass | 0/24 | 24/24 | Yes | Pass | — | 3 | 9 | 91,394 |
| [tide](../fixtures/tide.json) | full | Pass | 24/24 | 24/24 | Yes | Pass | pass | 2 | 7 | 48,695 |
| [copper](../fixtures/copper.json) | control | Pass | 28/28 | 28/28 | Yes | Pass | — | 1 | 3 | 28,242 |
| [copper](../fixtures/copper.json) | full | Pass | 28/28 | 28/28 | Yes | Pass | pass | 2 | 6 | 44,519 |
| [lantern](../fixtures/lantern.json) | control | Pass | 25/25 | 25/25 | Yes | Pass | — | 2 | 6 | 45,782 |
| [lantern](../fixtures/lantern.json) | full | Fail | 0/25 | 25/25 | Yes | Pass | pass | 3 | 15 | 272,231 |
| [panorama](../fixtures/panorama.json) | control | Fail | 0/36 | 0/36 | Yes | Pass | — | 2 | 4 | 36,214 |
| [panorama](../fixtures/panorama.json) | full | Pass | 36/36 | 36/36 | Yes | Pass | pass | 1 | 5 | 28,464 |
| [sundial](../fixtures/sundial.json) | control | Pass | 28/28 | 28/28 | Yes | Pass | — | 1 | 3 | 21,433 |
| [sundial](../fixtures/sundial.json) | full | Pass | 28/28 | 28/28 | Yes | Pass | pass | 2 | 8 | 70,185 |
| [harbor](../fixtures/harbor.json) | control | Fail | 0/32 | 0/32 | No | Fail | — | 1 | 5 | 25,004 |
| [harbor](../fixtures/harbor.json) | full | Fail | 8/32 | 8/32 | Yes | Pass | pass | 1 | 5 | 32,510 |
| [pollen](../fixtures/pollen.json) | control | Pass | 24/24 | 24/24 | Yes | Pass | — | 2 | 4 | 25,082 |
| [pollen](../fixtures/pollen.json) | full | Pass | 24/24 | 24/24 | Yes | Pass | pass | 1 | 5 | 57,166 |
| [switchyard](../fixtures/switchyard.json) | control | Pass | 13/34 | 34/34 | Yes | Pass | — | 2 | 5 | 31,127 |
| [switchyard](../fixtures/switchyard.json) | full | Pass | 34/34 | 34/34 | Yes | Pass | pass | 1 | 10 | 112,115 |

| Arm | Accepted | Hidden checks | Rejected after claiming done | Stalled | Format errors | Interrupted calls | Model time |
|---|---:|---:|---:|---:|---:|---:|---:|
| control | 9 / 12 | 284 / 352 | 2 | 1 | 1 | 3 | 78.8 min |
| full | 9 / 12 | 328 / 352 | 2 | 1 | 7 | 3 | 142.2 min |

### Why submissions fell short

| Project | Arm | Held-out behavior | What prevented acceptance |
|---|---|---:|---|
| [atlas](../fixtures/atlas.json) | control | 28/28 | authored regression failed independent validation |
| [atlas](../fixtures/atlas.json) | full | 28/28 | no progress after changing strategy, no final submission, open checks failed, authored regression failed independent validation |
| [lantern](../fixtures/lantern.json) | full | 25/25 | authored regression failed independent validation |
| [panorama](../fixtures/panorama.json) | control | 0/36 | held-out behavior failed |
| [harbor](../fixtures/harbor.json) | control | 0/32 | no progress after changing strategy, no final submission, open checks failed, held-out behavior failed, authored regression failed independent validation |
| [harbor](../fixtures/harbor.json) | full | 8/32 | held-out behavior failed, authored regression failed independent validation |

“First hidden” grades the first edited tree after freezing the entire block. “Final hidden” measures functional correctness. A task may still fail because the solver supplied an invalid regression test or never submitted the work. Neither arm sees hidden scores during a trial.

## Fresh repeats

No complete pairs in this cohort yet.

## Fixture calibration

The benchmark covers **20 synthetic projects** with 626 checks, including 519 held out from the agent. Each arm uses the same standard Qwen4 weights, task files and editing tools. No cloud model grades the work.

| Project | Set | Stack | Seeded | Reference | Hidden |
|---|---|---|---:|---:|---:|
| [archipelago](../fixtures/archipelago.json) | holdout | js | 1 | 43 | 36 |
| [atlas](../fixtures/atlas.json) | main | swift | 1 | 34 | 28 |
| [boardwalk](../fixtures/boardwalk.json) | holdout | artifact | 9 | 16 | 11 |
| [cabin](../fixtures/cabin.json) | main | kt | 0 | 39 | 34 |
| [canopy](../fixtures/canopy.json) | holdout | artifact | 0 | 15 | 11 |
| [copper](../fixtures/copper.json) | main | kt | 1 | 34 | 28 |
| [fern](../fixtures/fern.json) | main | rn | 0 | 33 | 28 |
| [gallery](../fixtures/gallery.json) | holdout | rn | 0 | 30 | 24 |
| [harbor](../fixtures/harbor.json) | main | kt | 1 | 37 | 32 |
| [lantern](../fixtures/lantern.json) | main | rn | 0 | 29 | 25 |
| [mosaic](../fixtures/mosaic.json) | holdout | artifact | 3 | 20 | 16 |
| [opal](../fixtures/opal.json) | main | js | 1 | 35 | 31 |
| [panorama](../fixtures/panorama.json) | main | js | 0 | 42 | 36 |
| [pollen](../fixtures/pollen.json) | main | rn | 0 | 29 | 24 |
| [portage](../fixtures/portage.json) | holdout | artifact | 2 | 17 | 13 |
| [riverbed](../fixtures/riverbed.json) | holdout | swift | 1 | 34 | 28 |
| [sundial](../fixtures/sundial.json) | main | swift | 0 | 34 | 28 |
| [switchyard](../fixtures/switchyard.json) | main | js | 0 | 40 | 34 |
| [terminus](../fixtures/terminus.json) | holdout | kt | 6 | 34 | 28 |
| [tide](../fixtures/tide.json) | main | swift | 2 | 31 | 24 |
