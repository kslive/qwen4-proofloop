# Proofloop

![Proofloop — a mechanical hare carrying a loop of film across the mountains](art/cover.png)

**A C++20 agent harness for local Qwen4 35B A3B.** Work solo or delegate to other contexts of the same model. Both modes use a single endpoint. The harness tests the final files before accepting a task.

[Run it](#run-it) · [Subagents](#subagents) · [Results](#results) · [Recovery](#recovery) · [Projects](#projects) · [Architecture](docs/design.md) · [MIT](LICENSE)

![Scope, plan, edit, check, review and freeze. A failure sends the task back for repair.](art/workflow.svg)

## Run it

The demo runs a scripted task offline. An early completion claim fails, the author repairs the work, and the verifier grades the new files. Install the [build dependencies](docs/quickstart.md) first.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build/bin/proofloop demo
```

[Dependencies and live inference](docs/quickstart.md) · [Bring a project](docs/projects.md) · [Start without tests](docs/brief.md) · [Read the project loader](src/native/project.cpp) · [Browse the fixtures](fixtures/)

The CLI, model client, planner, editing tools, verifier, journal, context manager and benchmark renderer use C++20. ARM64 and x86-64 builds can use assembly for byte comparison. Node.js is needed only to execute JavaScript or React Native code under test.

## Subagents

A solo run keeps planning, edits and review in one loop. Enable delegation and the coordinator can ask for independent reviews or assign exclusive files to each worker. One available slot is sufficient. With more slots, the same server can process independent assignments concurrently.

```sh
# Use a verified local deployment digest as described in the quickstart.
build/bin/proofloop solve folio solo-run 8080 "$PIN"
build/bin/proofloop solve folio team-run 8080 "$PIN" --team
```

![One Qwen4 endpoint serves both the solo and delegated Folio workflows.](art/contexts.svg)

The same Qwen4 endpoint handled both runs. Two subagents reviewed rights and audio takes in separate contexts, one at a time. The coordinator edited all three files. The two frozen file trees were identical. The solo run took **5 calls** and the delegated run **10**. One project cannot establish which mode is more reliable.

On **Estuary**, the coordinator assigned two modules to subagents. The first merged version passed 60/90 withheld checks. The first solo version passed 69/90. Both finished at **90/90**. The solo run used 8 calls and the delegated run used 14. [See the integration checks](bench/ARCHIVE.md#integrating-two-worker-edits)

[Isolation and restart](docs/delegation.md) · [Study details](bench/ARCHIVE.md#one-endpoint-study) · [Research notes](docs/research.md)

## Results

[Fixed baseline](bench/RESULTS.md) · [Native attempts](bench/NATIVE.md) · [Field tests](bench/FIELD.md) · [Prediction](bench/PREDICTION.md) · [Recovery](bench/CONTINUATIONS.md) · [Microbenchmarks](bench/KERNELS.md) · [Earlier studies](bench/ARCHIVE.md)

Every chart below comes from the same checked input as its table. The fixed baseline predates the C++ port. [Input language and revisions](docs/method.md#input-language-and-revision)

<!-- metrics:start -->

### Fixed baseline study

**12 of 20 projects scored.** Proofloop passed **9 / 12** and control passed **9 / 12**. Both passed 8. Only Proofloop passed 1, only control passed 1, and neither passed 2. These are interim results.

![Accepted projects by stack and functional checks on 12 matched pairs](art/quality.svg)

| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |
|---|---:|---:|---:|---:|
| Main | 12 / 12 | 9 | 9 | 352 |
| Holdout | 0 / 8 | — | — | — |

Across all functional checks, the control passed **284/352** and Proofloop passed **328/352**. A whole task also needs a successful submission and every required check. These pairs use the original frozen build. Later changes have separate evaluations. [Scorecard](bench/RESULTS.md) · [Method](docs/method.md) · [Data](bench/results.json)

**Active time per project** · 4:00 control and 7:23 full loop (median minutes and seconds). [Times and outcomes](bench/TIMING.md)

### Native development runs

![Every recorded C++ pilot, with workers, calls, hidden results and delivery](art/native.svg)

**5 / 8 accepted.** 8 / 8 passed every hidden case. 3 passed the hidden cases without a submission. 0 claimed completion and failed the independent decision.

These runs cover diagnostics and retries on different builds. [Attempt log and setup](bench/NATIVE.md) · [Scoring rules](docs/autonomy.md) · [C++ and assembly measurements](bench/KERNELS.md)

### New tasks under frozen rules

![Short requests in three modes. Each column represents one complete task.](art/field.svg)

**Short requests**

Earlier solo **6/6** · Revised solo **6/6** · Optional team **6/6**

The coordinator used subagents on 0 of 6 team attempts.

[All attempts, seeded defects and task files](bench/FIELD.md)

### Independent prediction

[Stage diagram and attempt log](bench/PREDICTION.md) · [Raw counters](bench/prediction.json)

| Cohort | Review accepted | Predict accepted | Usable predictions | Review hidden | Predict hidden |
|---|---:|---:|---:|---:|---:|
| C2 · Prior failures | 1/2 | 0/2 | 0/2 | 53/53 | 53/53 |
| C6 · New projects | 1/2 | 1/2 | 1/2 | 28/30 | 28/30 |

The predict arm derives an answer in a fresh context before review. Cases that never reached that stage remain in the denominator.

### Recovery diagnostics

[Recovery diagram and attempt log](bench/CONTINUATIONS.md) · [Trace of four failures](bench/CONTINUATIONS.md#the-cost-of-stopping-early) · [Counters](bench/continuations.json)

Qwen4 made **23 fresh calls** after the saved actions. **1 / 4** continuations passed the full audit. These diagnostics are excluded from the autonomous results.

<!-- metrics:end -->

## Recovery

![The controller compacts a long event history and retrieves one archived record after restart](art/recovery.svg)

* **36 / 36 state checks passed.** The journal kept the full history. The largest history spanned 2,053,873 estimated tokens across multiple turns. The model received only the selected working set.
* **2 / 2 revised retrievals passed.** In the first attempt the model found the record but repeated the same lookup. The next protocol paired the completed query with its result and flagged redundant reads.
* **12 / 12 cache probes returned current values.** The server reused 10,240 prefix tokens on tail-only changes. Every model response and final audit runs afresh.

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

Synthetic research only. These experiments do not establish reliability on arbitrary codebases. The repository excludes model weights, user sessions, raw prompts from runs, credentials, signing files and deployment settings. [Rebuild the figures](bench/report.cpp) · [License](LICENSE)
