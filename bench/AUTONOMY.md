# Can the agent finish without help?

[Home](../README.md) · [Attempt data](autonomy.json) · [Report source](autonomy.cpp) · [Original protocol](../docs/method.md)

**76 attempts in 6 separate studies.** We tested the same local Qwen4 35B A3B on synthetic coding and data tasks. These results apply to the research builds tested. The controller shipped here differs from some of those builds.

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

## Does writing tests help?

The project setting offered six correct candidates. Brief offered four. Two projects stopped before implementation. Writing the tests took 4h 55m 34s across 303 calls, or 99.1% of active time in brief. Every supplied correct variant for a completed authored suite passed (5/5). Three others had no authored suite available.

We tested the same 27 seeded defects in both modes. A detection requires a rule passing every known correct alternative on that project. Both suites caught 5, supplied tests alone caught 3, authored tests alone caught 12 and both missed 7. Missing suites contribute zero detections. Coverage over planted defects is distinct from task completion.

## Reproducibility

Build the native report target and run the check from the repository root.

```sh
cmake --build build --target measurements
build/measurements --check
```

The report validates matched arms, time counters, paired changes, edit milestones and control outcomes from aggregate records. Raw model responses, private task inputs and live inference services are excluded. There is no matched Opus run on these tasks.
