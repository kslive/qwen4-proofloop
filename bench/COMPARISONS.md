# What does the harness change?

[Home](../README.md) · [Local protocol](../docs/method.md) · [Autonomy](AUTONOMY.md) · [Public results](#public-harness-results)

## Matched local projects

The same local Qwen4 35B A3B model ran in two modes. Both could read files, edit and test across turns. Proofloop added a plan, automatic checks, a separate review and repair after an early submission. This study predates the native port. The 12 scored projects span four stacks. Eight reserved projects have no score in this study.

![First and final checks, delivery and active time for both modes](../art/matched.svg)

| Stack | Mode | Delivered | First edit checks | Final checks | Median active time |
|---|---|---:|---:|---:|---:|
| Swift | Control | 2/3 | 56/80 | 80/80 | 12:54 |
| Swift | Proofloop | 2/3 | 80/80 | 80/80 | 9:39 |
| Kotlin | Control | 2/3 | 62/94 | 62/94 | 3:22 |
| Kotlin | Proofloop | 2/3 | 70/94 | 70/94 | 4:22 |
| React Native | Control | 3/3 | 49/77 | 77/77 | 6:16 |
| React Native | Proofloop | 2/3 | 52/77 | 77/77 | 7:49 |
| JavaScript | Control | 2/3 | 44/101 | 65/101 | 4:13 |
| JavaScript | Proofloop | 3/3 | 101/101 | 101/101 | 8:03 |
| All | Control | 9/12 | 211/352 | 284/352 | 4:00 |
| All | Proofloop | 9/12 | 303/352 | 328/352 | 7:23 |

Time is minutes and seconds per project, including failed attempts. It covers recorded model calls and local checks. The independent audit ran later. Checking each revision retrospectively kept hidden results away from the solver.

### How many projects improved?

Count each project once. Better and worse describe Proofloop relative to the control. A tie includes joint failures.

| Outcome | Better | Tied | Worse |
|---|---:|---:|---:|
| First edit checks | 5 | 6 | 1 |
| Final checks | 2 | 10 | 0 |
| Full delivery | 1 | 10 | 1 |
| Active time | 3 | 0 | 9 |

Across 12 projects the full loop used an additional 63:33 of active time in minutes and seconds. Atlas and Lantern accounted for 68.1% of that difference. Both failed delivery.

### Where did the gains come from?

The difference in final checks was **44 out of 352**. Panorama accounted for 36 extra checks and Harbor for eight. All other projects tied on the final check count. Leaving out one project at a time moves the gap between 2.5 and 13.8 percentage points. That range measures sensitivity to the project mix. Checks within a project are correlated.

| Project | Control | Proofloop | Why it mattered |
|---|---|---|---|
| [panorama](../fixtures/panorama.json) | 0/36 rejected | 36/36 delivered | Only Proofloop delivered this JavaScript project. |
| [lantern](../fixtures/lantern.json) | 25/25 delivered | 25/25 rejected | Only control delivered. Proofloop wrote an incorrect regression expectation. |
| [harbor](../fixtures/harbor.json) | 0/32 rejected | 8/32 rejected | The extra Kotlin cases still left 24 failures. |
| [atlas](../fixtures/atlas.json) | 28/28 rejected | 28/28 rejected | Both passed every functional case. Neither met the full delivery rules. |

Both delivered the other eight. Proofloop gained one project and lost one. Three projects per stack are too few to establish a language advantage. A passing project must also meet the submission and regression requirements. [Every attempt](RESULTS.md) · [Timing](TIMING.md) · [Numeric records](results.json)

## Public harness results

**Proofloop has no entry in this release.** Harness Hub measured Qwen4 35B A3B FP8 at high reasoning effort on hosted endpoints. Our fixed study used local Q4 weights and different tasks. An improvement over the local control cannot establish a lead over these systems.

![Seven harnesses on two public benchmarks](../art/harnesses.svg)

Each harness faced 108 DeepSWE 1.1 tasks and 87 Terminal-Bench 2.1 tasks with three scored attempts per task. The table covers all 29 harnesses and 16,965 scored attempts. The source excluded 96 infrastructure failures. Pass is the share of successful attempts. All three is the share of tasks solved on every attempt. Minutes are mean agent times per attempt on the benchmark infrastructure.

| Harness ID | DeepSWE pass | All three | Min | TB 2.1 pass | All three | Min |
|---|---:|---:|---:|---:|---:|---:|
| antigravity | 51.5% | 23.1% | 23.9 | 63.2% | 41.4% | 11.3 |
| bionic | 50.0% | 19.4% | 22.9 | 65.9% | 46.0% | 11.6 |
| claude-code | 60.5% | 38.9% | 38.8 | 63.2% | 50.6% | 15.1 |
| cline | 48.1% | 20.4% | 18.5 | 66.3% | 48.3% | 10.4 |
| codex | 44.4% | 16.7% | 20.2 | 69.0% | 46.0% | 8.9 |
| copilot-cli | 46.3% | 17.6% | 22.1 | 68.2% | 50.6% | 9.2 |
| crush | 43.2% | 15.7% | 21.1 | 59.4% | 43.7% | 11.3 |
| deepseek-harness | 60.8% | 33.3% | 36.6 | 59.0% | 42.5% | 14.6 |
| freehand | 52.2% | 24.1% | 16.8 | 66.7% | 48.3% | 11.4 |
| freehand-013 | 52.2% | 27.8% | 18.7 | 65.5% | 47.1% | 11.8 |
| fx | 50.0% | 17.6% | 22.6 | 68.2% | 47.1% | 11.5 |
| goose | 53.1% | 27.8% | 24.1 | 64.0% | 46.0% | 11.7 |
| grok-build | 59.0% | 33.3% | 31.8 | 60.5% | 43.7% | 15.2 |
| hermes | 54.9% | 27.8% | 39.0 | 61.7% | 42.5% | 13.2 |
| kimi-code | 50.6% | 25.9% | 23.3 | 67.8% | 52.9% | 10.8 |
| mini-swe-agent | 51.9% | 25.9% | 17.9 | 64.8% | 48.3% | 11.4 |
| minimax-code | 43.8% | 18.5% | 29.2 | 56.7% | 37.9% | 12.3 |
| mistral-vibe | 52.2% | 30.6% | 41.2 | 44.1% | 26.4% | 14.7 |
| oh-my-pi | 55.9% | 27.8% | 31.8 | 59.4% | 42.5% | 12.7 |
| openclaw | 57.4% | 29.6% | 24.1 | 59.4% | 43.7% | 10.9 |
| opencode | 53.1% | 27.8% | 32.2 | 61.3% | 50.6% | 14.6 |
| openhands-sdk | 56.8% | 32.4% | 31.2 | 66.7% | 42.5% | 14.1 |
| oppi | 49.4% | 19.4% | 22.2 | 64.4% | 40.2% | 11.7 |
| pi | 44.8% | 25.9% | 22.1 | 62.5% | 46.0% | 11.0 |
| prime-agent | 47.8% | 18.5% | 23.6 | 60.9% | 41.4% | 9.0 |
| qwen-code | 56.8% | 29.6% | 33.3 | 63.2% | 43.7% | 14.2 |
| reasonix | 48.5% | 17.6% | 28.3 | 63.6% | 47.1% | 12.5 |
| rlm | 2.5% | 0.0% | 15.2 | 47.5% | 29.9% | 11.2 |
| zcode | 56.8% | 29.6% | 30.1 | 61.7% | 46.0% | 14.1 |

**What changes with the workload?** For Qwen4 in Claude Code versus mini-swe-agent, the DeepSWE gap was 8.64 percentage points. On Terminal-Bench 2.1 the gap was -1.53 points. Small differences in observed scores can arise from sampling. The table gives no evidence that one controller always wins.

## How to compare Proofloop fairly

Use the same pinned model, serving settings, tasks, clean workspaces and independent grader. Match time limits, retry policy and tool permissions. Randomize launch order and report every scheduled attempt, including timeouts and missing submissions. Publish paired wins and losses by task, repeated success, wall time and token cost. A comparison with Opus would also change the model.

[Release and counting rules](../docs/research.md#harness-hub-snapshot) · [Aggregated counts](harnesses.json) · [Report source](comparisons.cpp)
