# Can the agent finish without help?

[Home](../README.md) · [Attempt data](autonomy.json) · [Report source](autonomy.cpp) · [Original protocol](../docs/method.md)

**100 attempts in 8 separate studies.** We tested the same local Qwen4 35B A3B on synthetic coding and data tasks. These results apply to the research builds tested. The controller shipped here differs from some of those builds.

Start with a small implementation and a reproducible check. Preserve the last working files before acting on criticism. A useful review gives a new example that separates a proposed repair from the saved version. Recheck the exact files before delivery.

## What would an early stop have delivered?

![Independent results at four visible milestones, and all five changes to Carousel](../art/autonomy.svg)

The C8 trial paired four projects. Both modes required review and coverage evidence. The verify reviewer could additionally run examples or read-only queries. It exercised that permission three times on two projects. Both modes delivered all four projects and passed 53/53 independent cases. The two arms first produced identical files on each project. We evaluated all 16 saved edits after the attempts finished.

| First visible milestone | Versions passing every case | Cumulative active time across eight attempts |
|---|---:|---:|
| Open tests | 6/8 | 30m 34s |
| Review | 7/8 | 1h 38m 29s |
| First claim | 7/8 | 1h 42m 27s |
| Final files | 8/8 | 2h 57m 43s |

On Carousel all five edits in verify passed local checks. The first review approval and submission referred to edit two. It passed only one of three independent cases. The final files matched edit one. On Shuttle both modes first passed open tests at 5/22. Both reached 22/22 after another repair. Earlier scores were unavailable during inference. Changing the stopping policy would need a separate trial.

| Project | Setting | Reviewer tool calls | Independent cases at each edit | Calls | Active time |
|---|---|---:|---|---:|---:|
| Umbra | reason | 0 | 3/3 | 21 | 20m 20s |
| Umbra | verify | 0 | 3/3 | 22 | 17m 51s |
| Waypost | verify | 0 | 25/25 | 7 | 4m 32s |
| Waypost | reason | 0 | 25/25 | 6 | 4m 02s |
| Carousel | verify | 1 | 3/3 → 1/3 → 0/3 → 0/3 → 3/3 | 70 | 1h 22m 09s |
| Carousel | reason | 0 | 3/3 | 32 | 22m 58s |
| Shuttle | reason | 0 | 0/22 → 5/22 → 22/22 | 12 | 12m 27s |
| Shuttle | verify | 2 | 0/22 → 5/22 → 22/22 | 12 | 13m 23s |

## What to compare

- **Short and large projects.** Legacy is the earlier controller. Solo and team enable guidance and calculation tools. Team allowed delegation. No run here used a delegate. Only the team-enabled Meridian attempt passed the independent audit. This data task cannot establish an effect on coding.
- **Authored checks.** Project supplied open tests. Brief required the model to write checks before implementation. The endpoint is an offered candidate passing every independent case. Model-written tests alone cannot authorize delivery.
- **Repeatability, C3.** Six projects, two clean rounds and reversed order in round two. Standard completed 11/12, assured 12/12. Both passed 132/132 cases. One Cirrus repeat stopped in review. Assured adds recovery and explicit coverage checks.
- **Paired observations, C11.** Compare an assured baseline with a requirement to predict related outputs. Both settings have review tools.
- **Review tools, C8.** Compare reason and verify with the same project files and acceptance rules.
- **SQL feedback, C16 and C17.** Both settings use the same tool policy. C17 adds a masked excerpt and a location for eligible rejected queries. All four projects count even when the feedback is unused.
- **Generation, C15.** Compare two effort levels and two sampling recipes on the same four projects. These are client requests. The logs do not establish which options the inference server implemented.

## Completion by setting

Compare within a group. Tasks, controllers and acceptance rules differ between groups, and projects can recur. Complete means an accepted delivery except in Authored checks. Cases only counts attempts that passed every case without completing. The next column counts individual cases. A small project and a large one each count once per scheduled attempt.

| Group | Setting | Complete | Cases only | Cases passed | Active median | Elapsed median |
|---|---|---:|---:|---:|---:|---:|
| Short projects | legacy | 6/6 | 0 | 7/7 | 0m 17s | 0m 18s |
| Short projects | solo | 6/6 | 0 | 7/7 | 0m 27s | 0m 28s |
| Short projects | team | 6/6 | 0 | 7/7 | 0m 25s | 0m 26s |
| Large projects | legacy | 1/2 | 0 | 6/9 | 1h 28m 34s | 3h 00m 47s |
| Large projects | solo | 1/2 | 0 | 6/9 | 3m 42s | 3m 45s |
| Large projects | team | 2/2 | 0 | 9/9 | 11m 08s | 11m 38s |
| Authored checks | project | 6/6 | 0 | 115/115 | 0m 50s | 0m 53s |
| Authored checks | brief | 4/6 | 0 | 108/115 | 55m 17s | 1h 07m 43s |
| Repeatability | standard | 11/12 | 1 | 132/132 | 6m 52s | 6m 53s |
| Repeatability | assured | 12/12 | 0 | 132/132 | 13m 20s | 14m 19s |
| Paired observations | assured | 3/4 | 1 | 56/56 | 12m 08s | 16m 38s |
| Paired observations | relations | 1/4 | 2 | 36/56 | 10m 10s | 10m 13s |
| Review tools | reason | 4/4 | 0 | 53/53 | 16m 24s | 16m 40s |
| Review tools | verify | 4/4 | 0 | 53/53 | 15m 37s | 16m 03s |
| SQL feedback | c16 | 1/4 | 2 | 9/12 | 21m 05s | 21m 12s |
| SQL feedback | c17 | 3/4 | 0 | 9/12 | 19m 23s | 34m 55s |
| Generation | high-greedy | 3/4 | 1 | 64/64 | 13m 35s | 13m 46s |
| Generation | high-sampled | 3/4 | 0 | 61/64 | 19m 49s | 20m 25s |
| Generation | xhigh-greedy | 2/4 | 0 | 61/64 | 38m 12s | 38m 53s |
| Generation | xhigh-sampled | 3/4 | 0 | 62/64 | 25m 26s | 25m 51s |

## Changes on matched attempts

Each arrow leads from the reference to the alternative. The last column counts how often the alternative took less active time among common successes. All stops and missing submissions count as unsuccessful. Repeated attempts on a project are dependent.

| Group | Comparison | Gains | Losses | Both | Neither | Faster on common successes |
|---|---|---:|---:|---:|---:|---:|
| Short projects | legacy → solo | 0 | 0 | 6 | 0 | 0/6 |
| Short projects | legacy → team | 0 | 0 | 6 | 0 | 0/6 |
| Short projects | solo → team | 0 | 0 | 6 | 0 | 2/6 |
| Large projects | legacy → solo | 0 | 0 | 1 | 1 | 1/1 |
| Large projects | legacy → team | 1 | 0 | 1 | 0 | 0/1 |
| Large projects | solo → team | 1 | 0 | 1 | 0 | 0/1 |
| Authored checks | project → brief | 0 | 2 | 4 | 0 | 0/4 |
| Repeatability | standard → assured | 1 | 0 | 11 | 0 | 1/11 |
| Paired observations | assured → relations | 0 | 2 | 1 | 1 | 0/1 |
| Review tools | reason → verify | 0 | 0 | 4 | 0 | 1/4 |
| SQL feedback | c16 → c17 | 2 | 0 | 1 | 1 | 1/1 |
| Generation | high-greedy → high-sampled | 0 | 0 | 3 | 1 | 0/3 |
| Generation | high-greedy → xhigh-greedy | 0 | 1 | 2 | 1 | 0/2 |
| Generation | high-sampled → xhigh-sampled | 1 | 1 | 2 | 0 | 1/2 |
| Generation | xhigh-greedy → xhigh-sampled | 1 | 0 | 2 | 1 | 1/2 |

## How much work was recorded?

Active time includes saved model calls and harness checks. Elapsed time in the first table spans the first recorded state through frozen files, including interruptions. Neither includes waiting before the first state or independent grading after freeze. Missing counts refer to saved calls without output counts. Lost requests never produced a durable response, so the active budget omits an unknown cost. Rejected actions include malformed or unsupported operations.

| Group | Setting | Total active | Model time | Calls | Output tokens | Missing counts | Lost requests | Rejected actions |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Short projects | legacy | 2m 31s | 2m 31s | 31 | 17,132 | 0 | 0 | 0 |
| Short projects | solo | 3m 31s | 3m 31s | 43 | 25,363 | 0 | 0 | 9 |
| Short projects | team | 4m 02s | 4m 02s | 43 | 29,373 | 0 | 0 | 3 |
| Large projects | legacy | 2h 57m 08s | 2h 57m 08s | 26 | 1,905,498 | 0 | 1 | 2 |
| Large projects | solo | 7m 24s | 7m 24s | 16 | 63,058 | 0 | 0 | 6 |
| Large projects | team | 22m 15s | 22m 15s | 41 | 172,280 | 1 | 0 | 14 |
| Authored checks | project | 23m 25s | 23m 25s | 37 | 245,941 | 0 | 0 | 3 |
| Authored checks | brief | 4h 58m 23s | 4h 58m 23s | 323 | 2,156,272 | 2 | 2 | 51 |
| Repeatability | standard | 1h 22m 55s | 1h 22m 50s | 117 | 684,311 | 0 | 1 | 39 |
| Repeatability | assured | 3h 02m 14s | 3h 02m 08s | 166 | 1,497,634 | 2 | 0 | 37 |
| Paired observations | assured | 1h 06m 06s | 1h 06m 00s | 69 | 571,156 | 0 | 0 | 20 |
| Paired observations | relations | 37m 44s | 37m 40s | 42 | 296,283 | 1 | 1 | 18 |
| Review tools | reason | 59m 47s | 59m 28s | 71 | 522,218 | 0 | 0 | 23 |
| Review tools | verify | 1h 57m 56s | 1h 57m 35s | 111 | 1,031,732 | 0 | 1 | 35 |
| SQL feedback | c16 | 1h 33m 43s | 1h 33m 43s | 104 | 906,497 | 0 | 0 | 49 |
| SQL feedback | c17 | 1h 23m 31s | 1h 23m 31s | 90 | 820,577 | 0 | 6 | 34 |
| Generation | high-greedy | 1h 13m 04s | 1h 12m 48s | 55 | 637,191 | 0 | 0 | 17 |
| Generation | high-sampled | 1h 22m 26s | 1h 22m 09s | 86 | 609,629 | 0 | 0 | 37 |
| Generation | xhigh-greedy | 2h 47m 22s | 2h 47m 04s | 90 | 1,370,935 | 0 | 0 | 25 |
| Generation | xhigh-sampled | 2h 42m 18s | 2h 41m 58s | 96 | 1,206,460 | 0 | 0 | 34 |

## Does writing tests help?

The project setting offered six correct candidates. Brief offered four. Two projects stopped before implementation. Writing the tests took 4h 55m 34s across 303 calls, or 99.1% of active time in brief. Every supplied correct variant for a completed authored suite passed (5/5). Three others had no authored suite available.

We tested the same 27 seeded defects in both modes. A detection requires a rule passing every known correct alternative on that project. Both suites caught 5, supplied tests alone caught 3, authored tests alone caught 12 and both missed 7. Missing suites contribute zero detections. Coverage over planted defects is distinct from task completion.


## Did feedback fix the SQL?

**Every pair produced identical final files.** C16 delivered 1/4 and C17 delivered 3/4. Both passed 9/12 independent cases. C16 stalled on Signal and Switchback even though their final files passed. Both builds delivered Corridor. On Keystone, both passed local checks and review but failed all three independent cases.

| Build | Queries | Rejected | SQL errors | Eligible | Next query | Valid next | Read-only next |
|---|---:|---:|---:|---:|---:|---:|---:|
| c16 | 31 | 19 | 14 | 8 | 4 | 3 | 3 |
| c17 | 31 | 15 | 13 | 10 | 7 | 4 | 4 |

Eligible means the same role returned to the same files after a recognized SQL error and the recorded response could support a hint. We applied this rule retrospectively to C16. Only C17 could show the hint. Next query counts eligible events immediately followed by another query. Valid means the tool accepted it.

Of the two gains, only Switchback involved a chance to show feedback. Neither Signal attempt used SQL. C17 also had six interrupted requests without saved answers. Counting those interruptions, its median elapsed time was longer. The extra deliveries alone cannot establish that the hint caused an improvement.

## Generation settings

![Independent checks and final decisions by project and client settings](../art/settings.svg)

Parcel is C++ and Pebble is Swift. Quartz and Mural are structured data tasks. Each project used all four settings once. Launch order varied by project. To isolate one change, compare sampling at a fixed effort or effort at a fixed sampling policy. One run per cell cannot estimate sampling variance.

The greedy policy requested temperature 0 and top-p 1. Sampling with thinking on requested temperature 1, top-p 0.95 and no presence penalty. With thinking off it requested temperature 0.7, top-p 0.8 and presence penalty 1.5. Both sampling configurations requested top-k 20, min-p 0 and repeat penalty 1. The counts below refer to individual calls. An attempt can include calls with different requested effort.

| Setting | Off | Low | High | Xhigh | Total calls |
|---|---:|---:|---:|---:|---:|
| high-greedy | 0 | 0 | 55 | 0 | 55 |
| high-sampled | 0 | 0 | 86 | 0 | 86 |
| xhigh-greedy | 0 | 0 | 0 | 90 | 90 |
| xhigh-sampled | 0 | 0 | 0 | 96 | 96 |

**The same files can receive different decisions.** On Mural, high-greedy and xhigh-sampled produced identical final files. The former claimed completion but stalled during coverage verification. The latter delivered. The reverse risk appeared on Quartz, where xhigh-greedy passed review with just one of three independent checks.

### What would one retry cost?

A separate calculation starts with high-sampled and charges for a fresh xhigh-sampled attempt only when there was no submission. This rule would retry Mural once. Combining the recorded attempts yields 4/4 in 1h 48m 06s. Always using xhigh-sampled delivered 3/4 in 2h 42m 18s. Times are totals for four projects. The choice of this pairing followed inspection of the outcomes. These are reused attempts. A live evaluation on new projects is still needed. The rule would miss a stalled claim such as high-greedy on Mural.

## Attempts by project

File set numbers group identical final contents within each project and study. They restart at one for every project. The build label describes the client at evaluation time. Active and elapsed times are defined above.

| Project | Build | Setting | File set | Delivered | Cases | Calls | Lost | Active | Elapsed |
|---|---|---|---:|---|---:|---:|---:|---:|---:|
| signal | c16 | c16 | 1 | No | 3/3 | 15 | 0 | 19m 03s | 19m 09s |
| signal | c17 | c17 | 1 | Yes | 3/3 | 12 | 2 | 18m 22s | 49m 21s |
| switchback | c17 | c17 | 1 | Yes | 3/3 | 39 | 4 | 30m 58s | 4h 02m 39s |
| switchback | c16 | c16 | 1 | No | 3/3 | 44 | 0 | 38m 03s | 39m 03s |
| corridor | c17 | c17 | 1 | Yes | 3/3 | 23 | 0 | 20m 24s | 20m 29s |
| corridor | c16 | c16 | 1 | Yes | 3/3 | 31 | 0 | 23m 06s | 23m 15s |
| keystone | c16 | c16 | 1 | No | 0/3 | 14 | 0 | 13m 30s | 13m 37s |
| keystone | c17 | c17 | 1 | No | 0/3 | 16 | 0 | 13m 48s | 14m 13s |
| parcel | c15 | high-greedy | 1 | Yes | 29/29 | 8 | 0 | 15m 37s | 15m 38s |
| parcel | c15 | high-sampled | 2 | Yes | 29/29 | 15 | 0 | 34m 59s | 35m 39s |
| parcel | c15 | xhigh-sampled | 3 | Yes | 29/29 | 9 | 0 | 25m 13s | 25m 31s |
| parcel | c15 | xhigh-greedy | 4 | Yes | 29/29 | 8 | 0 | 17m 31s | 17m 48s |
| quartz | c15 | high-sampled | 1 | Yes | 3/3 | 20 | 0 | 18m 00s | 18m 21s |
| quartz | c15 | xhigh-greedy | 2 | No | 1/3 | 43 | 0 | 1h 13m 27s | 1h 14m 33s |
| quartz | c15 | high-greedy | 1 | Yes | 3/3 | 13 | 0 | 11m 33s | 11m 55s |
| quartz | c15 | xhigh-sampled | 3 | No | 1/3 | 60 | 0 | 1h 36m 39s | 1h 38m 03s |
| pebble | c15 | xhigh-greedy | 1 | Yes | 29/29 | 9 | 0 | 17m 34s | 17m 35s |
| pebble | c15 | xhigh-sampled | 2 | Yes | 29/29 | 10 | 0 | 14m 46s | 16m 07s |
| pebble | c15 | high-sampled | 3 | Yes | 29/29 | 7 | 0 | 7m 49s | 7m 49s |
| pebble | c15 | high-greedy | 4 | Yes | 29/29 | 8 | 0 | 6m 34s | 6m 58s |
| mural | c15 | xhigh-sampled | 1 | Yes | 3/3 | 17 | 0 | 25m 40s | 26m 10s |
| mural | c15 | high-greedy | 1 | No | 3/3 | 26 | 0 | 39m 20s | 40m 18s |
| mural | c15 | xhigh-greedy | 2 | No | 2/3 | 30 | 0 | 58m 50s | 59m 57s |
| mural | c15 | high-sampled | 3 | No | 0/3 | 44 | 0 | 21m 38s | 22m 30s |

## Reproducibility

Build the native report target and run the check from the repository root.

```sh
cmake --build build --target measurements
build/measurements --check
```

The report validates matched arms, time counters, paired changes, edit milestones and control outcomes from aggregate records. Raw model responses, private task inputs and live inference services are excluded. There is no matched Opus run on these tasks.
