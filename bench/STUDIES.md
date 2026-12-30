# Earlier studies

[Home](../README.md) · [Autonomy](AUTONOMY.md) · [Comparisons](COMPARISONS.md)

These reports describe earlier builds. The original paired study enrolled 20 projects and scored 12. The remaining eight have no score under that protocol.

### Fixed baseline study

**12 of 20 projects scored.** Proofloop passed **9 / 12** and control passed **9 / 12**. Both passed 8. Only Proofloop passed 1, only control passed 1, and neither passed 2. These are interim results.

![Accepted projects by stack and functional checks on 12 matched pairs](../art/quality.svg)

| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |
|---|---:|---:|---:|---:|
| Main | 12 / 12 | 9 | 9 | 352 |
| Holdout | 0 / 8 | — | — | — |

Across all functional checks, the control passed **284/352** and Proofloop passed **328/352**. A whole task also needs a successful submission and every required check. These pairs use the original frozen build. Later changes have separate evaluations. [Scorecard](../bench/RESULTS.md) · [Method](../docs/method.md) · [Data](../bench/results.json)

**Active time per project** · 4:00 control and 7:23 full loop (median minutes and seconds). [Times and outcomes](../bench/TIMING.md)

### Native development runs

![Every recorded C++ pilot, with workers, calls, hidden results and delivery](../art/native.svg)

**5 / 8 accepted.** 8 / 8 passed every hidden case. 3 passed the hidden cases without a submission. 0 claimed completion and failed the independent decision.

These runs cover diagnostics and retries on different builds. [Attempt log and setup](../bench/NATIVE.md) · [Scoring rules](../docs/autonomy.md) · [C++ and assembly measurements](../bench/KERNELS.md)

### New tasks under frozen rules

![Short requests in three modes. Each column represents one complete task.](../art/field.svg)

**Short requests**

Earlier solo **6/6** · Revised solo **6/6** · Optional team **6/6**

The coordinator used subagents on 0 of 6 team attempts.

[All attempts, seeded defects and task files](../bench/FIELD.md)

### Independent prediction

[Stage diagram and attempt log](../bench/PREDICTION.md) · [Raw counters](../bench/prediction.json)

| Cohort | Review accepted | Predict accepted | Usable predictions | Review hidden | Predict hidden |
|---|---:|---:|---:|---:|---:|
| C2 · Prior failures | 1/2 | 0/2 | 0/2 | 53/53 | 53/53 |
| C6 · New projects | 1/2 | 1/2 | 1/2 | 28/30 | 28/30 |

The predict arm derives an answer in a fresh context before review. Cases that never reached that stage remain in the denominator.

### Recovery diagnostics

[Recovery diagram and attempt log](../bench/CONTINUATIONS.md) · [Trace of four failures](../bench/CONTINUATIONS.md#the-cost-of-stopping-early) · [Counters](../bench/continuations.json)

Qwen4 made **23 fresh calls** after the saved actions. **1 / 4** continuations passed the full audit. These diagnostics are excluded from the autonomous results.
