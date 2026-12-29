# Proofloop

![Proofloop — a mechanical hare carrying a loop of film across the mountains](art/cover.png)

**A C++20 agent harness for local Qwen4 35B A3B.** Run a project on a single endpoint. Planning, editing and review use separate contexts on the same model. The host checks the submitted files against the task contract before accepting them.

[Run it](#run-it) · [Results](#results) · [Recovery](#recovery) · [Projects](#projects) · [Architecture](docs/design.md) · [All measurements](bench/RESULTS.md) · [MIT](LICENSE)

![Scope, plan, edit, check, review and freeze. A failure sends the task back for repair.](art/workflow.svg)

## Run it

Build the controller, context selector, journal and screenshot sampler. The included replay is offline and scripted. Its first completion claim fails and triggers repair.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
node bin/proofloop.mjs demo
```

[Dependencies and live inference](docs/quickstart.md) · [Write an adapter](examples/manifest.mjs) · [Browse the fixtures](fixtures/)

The C++ core handles verification, streaming, context selection and durable checkpoints. Node.js hosts the adapters and CLI. One local endpoint is sufficient for the full loop. Independent trials can run on separate endpoints.

## Results

The benchmark covers **20 synthetic projects** with 626 checks, including 519 held out from the agent. Each arm uses the same standard Qwen4 weights, task files and editing tools. No cloud model grades the work.

**The paired trial is running.** The chart shows suite calibration. Each seeded project failed at least one check. The reference fixes passed 626 of 626. No model success rate is available for this cohort yet.

![Fixture calibration. Seeded versions pass 28 of 626 checks and reference fixes pass all of them](art/quality.svg)

| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |
|---|---:|---:|---:|---:|
| Main | 0 / 12 | — | — | — |
| Transfer | 0 / 8 | — | — | — |

A project counts once. One failed hidden check rejects it. A pass in one arm does not carry over to the other. The [full scorecard](bench/RESULTS.md) separates pilots, false completion claims, first edits, repeats and partial runs. [Method](docs/method.md) · [Data](bench/results.json)

## Recovery

![The controller compacts a long event history and retrieves one archived record after restart](art/recovery.svg)

* **36 / 36 state checks passed.** The journal kept the full history. The largest history spanned 2,053,873 estimated tokens across multiple turns. The model received only the selected working set.
* **2 / 2 revised retrievals passed.** In the first attempt the model found the record but repeated the same lookup. The next protocol paired the completed query with its result and flagged redundant reads.
* **12 / 12 cache probes returned current values.** The server reused 10,240 prefix tokens on tail-only changes. Every model response and final audit runs afresh.

[Context packing](src/compact.cpp) · [Transactional journal](src/ledger.cpp) · [Cache boundaries](docs/design.md#cache-boundaries)

## Projects

The same controller works with different validators. Each adapter describes what can change, which evidence the task needs and how to check the delivered files.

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
