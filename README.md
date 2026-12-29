# Proofloop

![Proofloop — a mechanical hare carrying a loop of film across the mountains](art/cover.png)

**A C++20 agent harness for local Qwen4 35B A3B.** Work solo or delegate to other contexts of the same model. Both modes use a single endpoint. The harness tests the final files before accepting a task.

[Run it](#run-it) · [Subagents](#subagents) · [Results](#results) · [Recovery](#recovery) · [Projects](#projects) · [Architecture](docs/design.md) · [All measurements](bench/RESULTS.md) · [MIT](LICENSE)

![Scope, plan, edit, check, review and freeze. A failure sends the task back for repair.](art/workflow.svg)

## Run it

Build the controller, context selector, journal and screenshot sampler. The included replay is offline and scripted. Its first completion claim fails and triggers repair.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
node bin/proofloop.mjs demo
```

[Dependencies and live inference](docs/quickstart.md) · [Bring a project](docs/projects.md) · [Start without tests](docs/brief.md) · [Write an adapter](examples/manifest.mjs) · [Browse the fixtures](fixtures/)

The C++ core handles verification, streaming, context selection and durable checkpoints. Node.js hosts the adapters and CLI.

## Subagents

A solo run keeps planning, edits and review in one loop. Enable delegation and the coordinator can ask for independent reviews or assign exclusive files to each worker. One available slot is sufficient. With more slots, the same server can process independent assignments concurrently.

```sh
# Use a verified local deployment digest as described in the quickstart.
node bin/proofloop.mjs solve folio solo-run 8080 "$PIN"
node bin/proofloop.mjs solve folio team-run 8080 "$PIN" --team
```

![One Qwen4 endpoint serves both the solo and delegated Folio workflows.](art/contexts.svg)

The same Qwen4 endpoint handled both runs. Two subagents reviewed rights and audio takes in separate contexts, one at a time. The coordinator edited all three files. The two frozen file trees were identical. The solo run took **5 calls** and the delegated run **10**. One project cannot establish which mode is more reliable.

On **Estuary**, the coordinator assigned two modules to subagents. The first merged version passed 60/90 withheld checks. The first solo version passed 69/90. Both finished at **90/90**. The solo run used 8 calls and the delegated run used 14. [See the integration checks](bench/RESULTS.md#integrating-two-worker-edits)

[Isolation and restart](docs/delegation.md) · [Study details](bench/RESULTS.md#one-endpoint-study) · [Research notes](docs/research.md)

## Results

The benchmark covers **20 synthetic projects** with 626 checks, including 519 held out from the agent. Each arm uses the same standard Qwen4 weights, task files and editing tools. No cloud model grades the work.

**8 of 20 projects scored.** Proofloop passed **6 / 8** and control passed **6 / 8**. Both passed 5. Only Proofloop passed 1, only control passed 1, and neither passed 1. These are interim results.

![Accepted projects by stack. Proofloop 6 of 8, control 6 of 8](art/quality.svg)

| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |
|---|---:|---:|---:|---:|
| Main | 8 / 12 | 6 | 6 | 234 |
| Transfer | 0 / 8 | — | — | — |

A project counts once. It must pass the hidden checks and meet every delivery requirement, including a valid regression test where requested. The paired study uses a fixed controller. Later features have separate evaluations. The [full scorecard](bench/RESULTS.md) separates pilots, false completion claims, first edits, repeats and partial runs. [Method](docs/method.md) · [Data](bench/results.json)

### Follow-up tests

![Six short requests in three modes. Each column represents one complete task.](art/field.svg)

**All three modes passed all 6 short requests.** The coordinator never delegated. The revised solo mode used 43 calls, compared with 31 for the earlier engine. These tasks show no quality gain from the extra work. [Attempts and scoring rules](bench/FIELD.md)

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
node bin/proofloop.mjs inspect examples/dawn
node bin/proofloop.mjs work examples/dawn first-run 8080 "$PIN"
```

The [Dawn example](examples/dawn/proofloop.json) uses the optional SQLite calculator. The same project also supports `--team`. The catalog below uses the same controller with different validators.

| Area | Example project | What the verifier checks |
|---|---|---|
| Swift | [Text editing](fixtures/atlas.mjs) | Selection ranges, emoji edits and undo |
| Kotlin/JVM | [Booking changes](fixtures/cabin.mjs) | Atomic moves and recovery on failure |
| React Native | [Live search](fixtures/lantern.mjs) | Interaction traces, network changes and stale results |
| JavaScript | [Build scheduler](fixtures/switchyard.mjs) | Dependency ordering and build waves |
| Structured data | [Ledger reconciliation](fixtures/mosaic.mjs) | Agreement between records and a report |

The [device experiment](docs/android.md) is a separate check of screen reading, input and recovery. It contributes no points to the paired benchmark.

---

Synthetic research only. These experiments do not establish reliability on arbitrary codebases. The repository excludes model weights, user sessions, raw prompts from runs, credentials, signing files and deployment settings. [Rebuild the figures](bench/render.mjs) · [License](LICENSE)
