![Proofloop. An ivory mechanical hare follows a red film loop across a moonlit mountain range.](art/cover.png)

# Proofloop

**A C++20 coding harness for local Qwen4 35B A3B.** Give it a project and a way to check the result. It edits files, runs tests, reviews its changes and saves a journal so an interrupted run can resume.

[Run the demo](#run-it) · [Coding results](#results) · [Large projects](#working-on-large-projects) · [100 autonomy trials](#how-often-can-qwen4-finish-on-its-own) · [Other harnesses](bench/COMPARISONS.md#public-harness-results) · [Bring a project](#projects) · [Architecture](docs/design.md) · [MIT](LICENSE)

## Results

<!-- metrics:start -->

### Twelve matched coding projects

**Both modes delivered 9/12 projects.** Both could edit and test across turns. Proofloop added planning, automatic checks, review and repair.

The first edit passed 303/352 hidden checks with Proofloop and 211/352 with the autonomous control. By the final edit the gap had narrowed to **93.2% vs 80.7%**. Proofloop took 1.85× as long at the median.

![Both delivered 9 of 12. Proofloop passed 328 of 352 final checks in a median 7:23. Control passed 284 in 4:00.](art/matched.svg)

All 44 extra checks came from two projects. Proofloop gained **Panorama** in JavaScript and lost **Lantern** in React Native to a faulty test expectation. Swift and Kotlin tied on delivery. Proofloop was faster on 3/12 projects. This study predates the C++ port.

[Breakdown by language](bench/COMPARISONS.md) · [Project outcomes](bench/RESULTS.md) · [Timing](bench/TIMING.md) · [Protocol](docs/method.md)

### How often can Qwen4 finish on its own?

**100 attempts in 8 separate studies.** We tested the same local Qwen4 35B A3B on synthetic coding and data tasks. These results apply to the research builds tested. The controller shipped here differs from some of those builds.

Each arrow compares two settings on the same tasks. Some projects recur, and each study has its own acceptance rules.

| Workload | Result | What changed |
|---|---|---|
| Short tasks | 6/6 → 6/6 | From the earlier controller to solo mode, median time rose from 17s to 27s. |
| Large data tasks | 1/2 → 2/2 | Solo missed Meridian. Team mode finished it in 15m 35s. It used SQL and no delegates. |
| Six projects, two rounds | 11/12 → 12/12 | Extra recovery and coverage checks raised median time from 6m 52s to 13m 20s. |
| Test design | 6/6 → 4/6 | Switching from supplied tests to model-written tests yielded two fewer correct candidates. |
| Related inputs | 3/4 → 1/4 | Requiring paired predictions cost two deliveries. |
| Review | 4/4 → 4/4 | Giving the reviewer tools left delivery unchanged. |
| SQL feedback | 1/4 → 3/4 | All four pairs produced identical files. Only one of the two gains involved SQL. [Details](bench/AUTONOMY.md#did-feedback-fix-the-sql) |
| Greedy decoding | 3/4 → 2/4 | High to xhigh effort, with temperature zero. |
| Sampling enabled | 3/4 → 3/4 | High to xhigh effort with sampling. [Four settings by project](bench/AUTONOMY.md#generation-settings) |

**Which setting would we try first?** High effort at temperature zero passed 64/64 checks, delivered 3/4 projects and had a median active time of 13m 35s. At the same temperature, xhigh delivered 2/4 with a median of 38m 12s. All four settings solved both coding projects. Only the data tasks changed outcome. [Results for each project](bench/AUTONOMY.md#attempts-by-project) · [One retry, estimated from saved runs](bench/AUTONOMY.md#what-would-one-retry-cost)

**A passing test can hide a regression.** In eight attempts, six versions passed all independent checks when local tests first turned green. At first review approval, seven passed. At delivery, all eight passed. On Carousel, the reviewer approved a change that broke two of three cases.

![Six of eight first green versions and all eight final versions passed independent checks. Carousel fell from three passes to one and then zero before recovering.](art/autonomy.svg)

[Matched outcomes and costs](bench/AUTONOMY.md#completion-by-setting) · [Every saved edit in the review study](bench/AUTONOMY.md#what-would-an-early-stop-have-delivered) · [Attempt data](bench/autonomy.json)

### How does it compare with other harnesses?

**No public head-to-head score yet.** Harness Hub measured 29 other harnesses using Qwen4 FP8 at high reasoning effort. Our paired study used Q4_K_XL weights and different tasks. The highest pass rate went to DeepSeek Harness on DeepSWE 1.1 and Codex on Terminal-Bench 2.1.

![Independent Harness Hub results for seven harnesses on DeepSWE 1.1 and Terminal-Bench 2.1. Proofloop is unscored.](art/harnesses.svg)

[All 29 harnesses, time and repeatability](bench/COMPARISONS.md#public-harness-results) · [Source and scoring](docs/research.md#harness-hub-snapshot) · [Fair comparison protocol](bench/COMPARISONS.md#how-to-compare-proofloop-fairly)

<!-- metrics:end -->

[Earlier studies](bench/STUDIES.md) · [Blind predictions](bench/PREDICTION.md) · [Recovery trials](bench/CONTINUATIONS.md) · [CPU measurements](bench/KERNELS.md) · [Rebuild the charts](docs/method.md#regenerate-and-verify)

## Run it

Install the [build dependencies](docs/quickstart.md). The offline demo needs no model. Watch the verifier catch an early completion claim and grade the repaired files.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
build/bin/proofloop demo
```

![Plan, edit, check and review. A failed check sends the task back for repair.](art/workflow.svg)

[Dependencies and live inference](docs/quickstart.md) · [Bring a project](docs/projects.md) · [Start without tests](docs/brief.md) · [Read the project loader](src/native/project.cpp) · [Browse the fixtures](fixtures/)

The controller, verifier and report generator use C++20. ARM64 and x86-64 builds can use assembly for byte comparison. Only JavaScript and React Native projects need Node.js.

## Subagents

A solo run keeps planning, editing and review in one loop. With delegation enabled, the coordinator can ask for a fresh review or give a worker exclusive access to selected files. Both modes use one Qwen4 endpoint. Workers take turns if the server has one slot.

```sh
# Use a verified local deployment digest as described in the quickstart.
build/bin/proofloop solve folio solo-run 8080 "$PIN"
build/bin/proofloop solve folio team-run 8080 "$PIN" --team
```

![One Qwen4 endpoint serves both the solo and delegated Folio workflows.](art/contexts.svg)

The same Qwen4 endpoint handled both runs. Two subagents reviewed rights and audio takes in separate contexts, one at a time. The coordinator edited all three files. The two frozen file trees were identical. The solo run took **5 calls** and the delegated run **10**. One project cannot establish which mode is more reliable.

On **Estuary**, the coordinator assigned two modules to subagents. The first merged version passed 60/90 withheld checks. The first solo version passed 69/90. Both finished at **90/90**. The solo run used 8 calls and the delegated run used 14. [See the integration checks](bench/ARCHIVE.md#integrating-two-worker-edits)

[Isolation and restart](docs/delegation.md) · [Study details](bench/ARCHIVE.md#one-endpoint-study) · [Research notes](docs/research.md)

## Working on large projects

On large projects, the model can spend more time reading unrelated files than making the change. Guided runs select files for each turn when writable content starts at 128 KiB or more. The journal keeps the complete project. Review and final grading retain their own inputs.

![Time spent on model calls and checks over two attempts per project, with direct C++ component results](art/repairs.svg)

<!-- large:start -->

| Six runs on three large projects | Baseline | Focused |
|---|---:|---:|
| Delivered | 6/6 | 6/6 |
| Total active time | 49:17 | 25:27 (−48.4%) |
| Median active time (range) | 5:48 (4:24–17:42) | 3:09 (2:37–6:58) |
| Total with setup and teardown | 51:20 | 27:26 (−46.6%) |
| Input tokens | 7,260,423 | 2,977,266 (−59.0%) |
| Extra examples passed | 768/768 | 768/768 |
| Direct C++ calls passed | 56/256 | 256/256 |

<!-- large:end -->

Times are in minutes and seconds. Active time covers model calls and checks on live files. The total adds startup, final audit, cleanup and harness overhead. The two builds used the same local Qwen4 deployment. In Columns, the program could return correct answers while two functions disagreed about the input format. A separate caller tested that boundary directly on the same 128 inputs in both runs. The [run log](bench/CALIBRATION.md) includes the smaller control, development failures and limits of the comparison.

[Repeat the comparison](bench/CALIBRATION.md#repeat-locally) · [How files are selected](docs/projects.md#large-workspaces) · [Source code](src/native/focus.cpp) · [Regression tests](tests/native/focus.cpp)

## Recovery

![The controller compacts a long event history and retrieves one archived record after restart](art/recovery.svg)

* **36 / 36 state checks passed.** The journal kept the full history. The largest history spanned 2,053,873 estimated tokens across multiple turns. The model received only the selected working set.
* **2 / 2 revised retrievals passed.** In the first attempt the model found the record but repeated the same lookup. The next protocol paired the completed query with its result and flagged redundant reads.
* **12 / 12 cache probes returned current values.** The server reused 10,240 prefix tokens on tail-only changes. The solver generates a new response and reruns the final audit each time.

[Context packing](src/compact.cpp) · [Transactional journal](src/ledger.cpp) · [Cache boundaries](docs/design.md#cache-boundaries)

## Projects

[Bring a new project](docs/projects.md) with a brief, a list of files and independent checks. The controller reads the project at runtime. A successful run exports a verified copy and leaves the original files untouched.

**No test suite yet?** [Start with a brief](docs/brief.md). Qwen4 can draft checks in a separate context. Its own checks can produce a candidate. Only independent checks can approve delivery.

```sh
build/bin/proofloop inspect examples/dawn
build/bin/proofloop work examples/dawn first-run 8080 "$PIN"
```

The [Dawn example](examples/dawn/proofloop.json) uses the optional SQLite calculator. The same project also supports `--team`. The catalog below uses the same controller with different validators.

| Area | Example project | What the verifier checks |
|---|---|---|
| Swift | [Text editing](fixtures/atlas.json) | Selection ranges, emoji edits and undo |
| Kotlin/JVM | [Booking changes](fixtures/cabin.json) | Atomic moves and recovery on failure |
| React Native | [Live search](fixtures/lantern.json) | Interaction traces, network changes and stale results |
| JavaScript | [Build scheduler](fixtures/switchyard.json) | Dependency ordering and build waves |
| Structured data | [Ledger reconciliation](fixtures/mosaic.json) | Agreement between records and a report |

The [device experiment](docs/android.md) is a separate check of screen reading, input and recovery. It contributes no points to the paired benchmark.

---

**Scope.** These synthetic projects cannot establish reliability on arbitrary codebases. The repository excludes model weights, user sessions, raw prompts from runs, credentials, signing files and deployment settings. [Rebuild the figures](bench/report.cpp) · [License](LICENSE)
