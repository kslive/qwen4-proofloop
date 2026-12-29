# Predict before review

[Home](../README.md) · [Data](prediction.json) · [External probes](../docs/projects.md#predict-an-answer-before-reading-the-work) · [Source](../src/native/forecast.cpp)

The **review** arm checks the work directly. The **predict** arm first asks a new context of the same model for an expected result. The second context sees the instructions, the immutable files and a stimulus. The host withholds the author's work. A separate review handles disagreements.

![Every task and arm, including unreached stages and unaccepted work](../art/prediction.svg)

| Cohort | Review accepted | Predict accepted | Usable predictions | Review hidden | Predict hidden |
|---|---:|---:|---:|---:|---:|
| C2 · Prior failures | 1/2 | 0/2 | 0/2 | 53/53 | 53/53 |
| C6 · New projects | 1/2 | 1/2 | 1/2 | 28/30 | 28/30 |

A usable prediction means the host parsed at least one valid reply to the forecast request. A revision can still change after that reply. The hidden column counts functional examples. An authored regression test or another independent check may also fail. The same files label means all final outputs matched byte for byte.

## Attempt log

| Build | Project | Mode | Order | Task | Open | Prediction | Review | Hidden | Audit | Submitted | Calls | Tokens | Invalid | Lost |
|---|---|---|---:|---|---:|---|---|---:|---|---|---:|---:|---:|---:|
| C2 | Atlas | Review | 1 | Fail | 5/7 | Off | No call | 28/28 | Fail | No | 8 | 65,051 | 2 | 0 |
| C2 | Atlas | Predict | 2 | Fail | 5/7 | No call | No call | 28/28 | Fail | No | 10 | 87,169 | 0 | 0 |
| C2 | Lantern | Review | 2 | Pass | 5/5 | Off | Pass | 25/25 | Pass | Yes | 6 | 85,116 | 0 | 0 |
| C2 | Lantern | Predict | 1 | Fail | 5/5 | Invalid | No call | 25/25 | Pass | No | 7 | 125,229 | 3 | 0 |
| C6 | Marquee | Review | 2 | Fail | 0/3 | Off | No call | 0/2 | Fail | No | 10 | 46,002 | 2 | 0 |
| C6 | Marquee | Predict | 1 | Fail | 0/3 | No call | No call | 0/2 | Fail | No | 9 | 27,353 | 1 | 0 |
| C6 | Cairn | Review | 1 | Pass | 3/3 | Off | Pass | 28/28 | Pass | Yes | 9 | 33,363 | 2 | 0 |
| C6 | Cairn | Predict | 2 | Pass | 3/3 | Agree | Pass | 28/28 | Pass | Yes | 9 | 45,987 | 2 | 0 |

Invalid counts refused actions. Lost counts requests abandoned before a durable reply. The token total covers recorded responses. One endpoint served each attempt at high effort.

## Why the first two pairs matter

* **Atlas** stopped on visible integration and regression failures before either arm reached review. The hidden functional examples all passed. A comparison of the two review methods is impossible on this task.
* **Lantern** ended with identical files in both arms. Normal review accepted them. In the other arm all three prediction replies had an extra closing bracket and brace. That version of the parser rejected them. The work never reached review or submission.

A later [data parser](../src/native/framing.cpp) isolated exactly one complete prediction in each of the three Lantern replies. When replayed offline, one agreed with the proposed expectation and two disputed it. That is a diagnostic on existing data. The original failed attempt stays failed. Neither the agreement nor a majority of predictions can prove the answer correct.

## What the public questions caught

The two new projects were generated before any agent saw them. Both attempts on both projects were frozen before scoring. One project reached the prediction stage. The other stopped earlier.

| Project | Hidden cases | Faulty controls | Passed open checks | Different probe answers | Correct forecasts |
|:--|--:|--:|--:|--:|--:|
| Marquee | 2 | 6 | 6 | 4 | Not reached |
| Cairn | 28 | 7 | 6 | 5 | 3/3 |

**Cairn.** Both arms solved the editor task. The independent context predicted all 3 outputs correctly after a cycle and a malformed reply. The oracle agreed with the predictions and the edited program. The editor had 4,414 operations in the separate audit.

**Marquee.** Neither arm applied the schedule to the working files. Repeated scratch versions passed the visible checks. No forecast was made and both attempts failed. The workload contained 118 shows and 555 amendments.

In calibration, public probes separated **9 / 12** of the faulty controls that passed open checks from the reference. These counts measure the sensitivity of the chosen inputs. The model forecasts are evaluated separately. There was no gain in tasks delivered in this block. [Audit counters](probe-audit.json)

To regenerate the calibration with the optional toolchains, use `build/questions --write new-cases 731138312 --programs`. The command regenerates the tasks. Model replies can vary.

## One forecast on different solutions

![Cairn replay with both real implementations and the faulty controls](../art/cross-check.svg)

This diagnostic reuses the original blind forecast. We ran its inputs against both frozen editor programs in both orders. The programs were different and both matched every prediction. Marquee produced no usable forecast, so the comparison covered one of the two projects.

The second panel counts synthetic controls that survived the open checks. A comparison can identify a discrepancy only where the inputs exercise one. A tie cannot certify a program. No model call or score was changed by this analysis.

Run `build/cross-check --measure new-cases blind` after scoring both arms of `blind-cairn` and `blind-marquee` with the same build. The tool validates the frozen files and original forecast, repeats the observations, then opens the controls. [Counters](cross-check.json) · [Comparison](questions/contrast.hpp) · [Replay](questions/cross.cpp)

## Repeat a comparison

Build with the [quickstart](../docs/quickstart.md). These development runs used earlier builds and the original task language. The public fixtures now use English. The commands exercise the current loop.

```sh
build/bin/proofloop profile lantern second-look forecast 8080 "$PIN"
build/bin/proofloop profile lantern second-look review 8080 "$PIN"
build/bin/proofloop compare lantern second-look
```

For new files, use [public inputs](../docs/projects.md#predict-an-answer-before-reading-the-work) and the `profile-work` and `compare-work` commands. The [calibration generator](questions/main.cpp) is compiled separately from the controller.
