# Native trials

[Home](../README.md) · [Autonomy protocol](../docs/autonomy.md) · [Raw counters](native.json) · [Kernels](KERNELS.md)

## Development runs

These are diagnostic tasks on successive revisions of the C++20 loop. They include known examples, different tasks, and retries. They do not form a sample of new independent projects. Each run used a single local Qwen4 35B A3B endpoint with high effort. Only a separate evaluation after the attempt could approve delivery.

![Every recorded C++ pilot, with workers, calls, hidden results and delivery](../art/native.svg)

**5 / 8 accepted.** 8 / 8 passed every hidden case. 3 passed the hidden cases without a submission. 0 claimed completion and failed the independent decision.

| Build | Task | Mode | Accepted | Hidden | Submitted | Review | Workers | Calls | Tokens | Invalid | Resumed |
|---|---|---|---|---:|---|---|---:|---:|---:|---:|---|
| C1 | Buoys | Solo | Pass | 1/1 | Yes | pass | 0 | 9 | 7,328 | 1 | Yes |
| C1 | Buoys | Team | Fail | 1/1 | No | pass | 2 | 15 | 10,297 | 4 | No |
| C1 | Folio | Team | Pass | 8/8 | Yes | pass | 2 | 12 | 12,209 | 2 | No |
| C2 | Buoys | Team | Pass | 1/1 | Yes | pass | 2 | 10 | 8,556 | 0 | Yes |
| C2 | Loom | Solo | Fail | 32/32 | No | — | 0 | 7 | 135,287 | 4 | No |
| C2 | Loom | Team | Fail | 32/32 | No | — | 0 | 7 | 129,677 | 4 | No |
| C3 | Buoys | Team | Pass | 1/1 | Yes | pass | 2 | 11 | 10,534 | 0 | No |
| C4 | Pagination | Solo | Pass | 2/2 | Yes | pass | 0 | 26 | 262,927 | 7 | No |

Calls, output tokens and invalid actions include workers. A team run enables delegation. A zero in Workers means that no worker acted. Resumed marks a deliberate interruption exercise. A later clean retry has a separate row.

* **C1** First native loop.
* **C2** Revised query preview and graceful resume.
* **C3** Separate requirement review and recovery.
* **C4** Source diagnostics, contrast checks and the isolated C++ calculator.

### Final checks and recovery

| Build | Task | Audit groups | Authored test | Prediction | Anchored requirements | Repeatable calculations | Adopted drafts | Recoveries | Lost requests |
|---|---|---:|---|---|---:|---:|---:|---:|---:|
| C4 | Pagination | 2/2 | — | — | 5 | 5/5 | 1 | 0 | 3 |

Audit groups include any required regression test. Hidden counts above measure behavior only. Repeatable calculations returned identical bytes in two isolated executions. Adopting a draft requires another explicit model decision. A lost request had no durable response. Its output token count is unknown. These counters start with C4.

## What failed

* **Buoys** uses two small output files. In C1 the team got the answer right but stopped after repeated invalid query previews. In C2 the controller understood the preview format. The same task completed after a deliberate restart. This is a regression check on a known issue.
* **Folio** requires one consistent publication package. The C++ replay is separate from the [original solo and team study](ARCHIVE.md#one-endpoint-study).
* **Loom** is a multi-file C++ calendar and allocator. Its offline generator uses separate implementations of the scheduling rules. At seed 678340542 the hidden suite has 32 traces, 13,645 commands and 2,766 requests for an answer. Both C2 attempts passed the behavioral checks and stopped before submission. The team option was available on the second attempt, but the coordinator made no assignments. In both attempts the reviewer quoted the clarification exactly and labeled it as the initial request. The controller rejected that attribution three times per attempt. A later offline replay resolved all six citations to a unique original passage. No files or verdicts changed.

## Reproduce the setup

Build the test targets as described in the [quickstart](../docs/quickstart.md). Set the deployment fingerprint and choose a fresh trial name for each run. A single endpoint handles the coordinator and any workers. The generation backend can be nondeterministic.

```sh
build/bin/proofloop work examples/buoys buoys-1 8080 "$PIN"
build/bin/proofloop work examples/buoys buoys-2 8080 "$PIN" --team
build/bin/proofloop solve folio folio-1 8080 "$PIN" --team
build/loom fresh-loom 678340542
build/bin/proofloop work fresh-loom loom-1 8080 "$PIN"
build/bin/proofloop work fresh-loom loom-2 8080 "$PIN" --team
```

[Generator](loom.cpp) · [Independent test control](../tests/native/loom.cpp) · [Host loop](../src/native/engine.cpp) · [Recovery](../src/native/recovery.cpp)

### Isolated computation

**Pagination** asks for the minimum penalty and the exact line breaks for 6,144 words. The request names the C++ tool explicitly. This tests whether the model can use the tool and deliver both outputs. It does not test tool discovery. The [generator](pagination.cpp) compares forward and backward dynamic programming against exhaustive short examples. Four faulty submissions pass the open checks and fail the audit.

```sh
build/pagination --write fresh-pages
build/bin/proofloop work fresh-pages pages-1 8080 "$PIN" --assure
```
