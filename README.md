# Proofloop

![Proofloop — a mechanical hare carrying a loop of film across the mountains](art/cover.png)

**An experimental C++20 harness for one local Qwen4 35B A3B.** The model edits files, runs checks and answers review findings. A separate verifier decides whether the exact version submitted meets the task contract.

[Run it](#run-it) · [Results](#results) · [Recovery](#recovery) · [Android](#android) · [Architecture](docs/design.md) · [All measurements](bench/RESULTS.md) · [MIT](LICENSE)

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

The native tools handle admission, streaming, context selection, durable checkpoints and pixel samples. Node.js hosts the task adapters and CLI. Code execution uses an isolated macOS runner. The offline demo and JSON projects need no mobile SDK.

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
* **1 / 1 revised retrievals passed.** In the first attempt the model found the record but repeated the same lookup. The next protocol paired the completed query with its result and flagged redundant reads.
* **12 / 12 cache probes returned current values.** The server reused 10,240 prefix tokens on tail-only changes. Every model response and final audit runs afresh.

[Context packing](src/compact.cpp) · [Transactional journal](src/ledger.cpp) · [Cache boundaries](docs/design.md#cache-boundaries)

## Android

The compact screen exposes clipped text and small touch targets. The two captures below come from separate builds of a synthetic app. Run the [frame test](tests/visual.mjs) to check the PNGs against view geometry and sampled pixels.

<table>
<tr><th>Seeded defects</th><th>Corrected layout</th></tr>
<tr><td align="center"><img src="art/before.png" width="270" alt="Compact screen with clipped labels and small buttons"></td><td align="center"><img src="art/after.png" width="270" alt="The same synthetic route list with larger touch targets and readable labels"></td></tr>
</table>

The final device retest passed **2 / 2 flows** across **21 / 21 frames**. A separate image-only probe classified **7 / 7 screenshots** correctly. The controller reconciled a crash after a save before deciding whether another tap was needed. [What the model saw and what the tests checked](docs/android.md)

---

Synthetic research only. These experiments do not establish reliability on arbitrary codebases. The repository excludes model weights, user sessions, raw prompts from runs, credentials, signing files and deployment settings. [Rebuild the figures](bench/render.mjs) · [License](LICENSE)
