# Evaluation protocol

[Scorecard](../bench/RESULTS.md) · [Raw numeric export](../bench/results.json) · [Task sources](../fixtures/) · [Architecture](design.md)

## Question

Can a stronger local control loop help the same Qwen4 model finish more multi-step projects? The primary unit is an independently verified project. Hidden scenario counts provide additional information about partial progress. A project with 35 successful cases out of 36 still fails.

## Input language and revision

The fixed baseline and the early C++ diagnostics used the original synthetic requests in Russian. The English catalog is a new presentation of those tasks. Program sources, reference answers and test values are unchanged. Some visible labels changed with the instructions. The language can affect how the agent performs, so keep new English runs in a separate series.

The earlier task definitions remain in Git history at `8b69f49`. To inspect one, run `git show 8b69f49:fixtures/atlas.mjs`. For the current catalog, `build/test-catalog all` runs the seeded and reference programs with the [required toolchains](quickstart.md#optional-code-projects-on-macos). A reference pass verifies the task and driver, and contributes no model success.

## Model and hardware

The lab runs two AMD Ryzen AI Max+ 395 systems with Radeon 8060S integrated GPUs and 128 GB of unified memory per system. Each available node hosts a separate standard Qwen4 35B A3B deployment, Gufo, Q4_K_XL weights and the Q4_K_M DFlash2 draft. The draft accelerates decoding. It does not evaluate a project.

A trial uses one active inference per available node. The same alias, base checkpoint, draft and server configuration are verified across nodes. Independent tasks may run simultaneously. This is a quality experiment using two independent endpoints. Its timings do not measure tensor-parallel throughput or the effect of using two machines for one response.

Temperature is zero, top-p is one, and the window is 1,048,576 tokens. Main and transfer tasks request high reasoning. Recovery may change effort on an incomplete or exactly repeating generation. Service interruptions yield to other workloads. Only completed responses contribute output counts. A trial resumes against the same immutable specification and build. No per-project wall-clock, total-token or turn budget determines a pass.

## Cohorts

| Cohort | Composition | Use |
|---|---|---|
| Pilot | One offline queue with retry and reconnect failures | Calibrate tools, stream handling and feedback |
| Main | Three projects each in Swift, Kotlin, React Native and JavaScript | Paired task completion |
| Transfer | One new project per code stack plus four structured artifact tasks | Check transfer to unseen tasks and other deliverable types |
| Repeat | First mixed block replayed with empty journals | Report stability separately |

All projects are synthetic. They include existing files, defects, dependencies, examples, acceptance rules and changes of scope. Project-specific test inputs, oracles and reference fixes stay in the trusted adapter. The model sees only the request, visible workspace and explicit tool results. The fixed selection and seeded generators make reconstruction possible. Public test fixtures are inspectable by humans, so this is not a permanent secret benchmark.

## What changes between arms

| Behavior | Control | Proofloop |
|---|---|---|
| Same task and follow-up, file and test operations, context selection and journal | Yes | Yes |
| Can autonomously read, edit and test across multiple turns | Yes | Yes |
| Separate planning call before implementation | No | Yes |
| Re-run visible checks after each changed revision | On request | Automatic |
| Require a fresh independent review before submission | No | Yes |
| Send a premature completion back for repair | No | Yes |
| Grade frozen result using the same acceptance tests | Yes | Yes |

The control is an autonomous tool-using baseline. Several controls change together, so a difference cannot be attributed to C++, the extra planning call or a single prompt change. The two arms have independent workspaces. Reversed launch order across pairs and identical server pins reduce some sources of bias, but interruptions can change node assignment. A separate context from the same model is a reviewer with correlated errors.

## Evidence

1. Calibrate every project. Run the initial broken tree and reference fix. Require at least one failure on the former and all checks passing on the latter.
2. Freeze the shared controller, fixtures and checker identities. In the lab, the pair runner hashes each saved candidate and records calls, edits and verification status. Progress can be inspected without reading protected tests.
3. Exercise the visible contract. Code tasks include a fresh regression input that must fail on the original tree and pass on the edited version. The final scorer also compares the proposed expectation to a trusted oracle. Structured artifacts use explicit consistency checks.
4. Freeze all submissions in a block before scoring. A stalled run can be frozen for analysis but cannot claim success. Match the journal, file tree, task identity and received responses before running the terminal audit.
5. Score the first edit and submitted tree separately. If the hashes match, the same final audit supplies both counts. Hidden outcomes never select the next edit. Record all rejections and interruption counts in the scorecard.

The current [CLI](../src/native/main.cpp) supports the same comparison and scores one pair at a time. The frozen baseline predates the native port. A run on a newer binary belongs to a separate cohort. The laboratory groups pairs into blocks, also scores first edits, and records recovery probes. Physical node allocation and private runtime logs are excluded here.

## What the counters mean

* A **claimed completion** is a final request to submit. A rejected claim may have passed the visible examples.
* **Accepted** requires an explicit submission, current local receipts, the full arm's planning and review criteria where applicable, a clean freeze, all functional tests and the extra agreement checks.
* **Hidden passed** counts correct executions. The audit can reject an otherwise functional change with a malformed or false regression.
* **Model time** sums recorded generation calls within an arm. The earlier pilot's recorded time also includes visible tests. Neither is wall time across concurrent workers. Generation interrupted before final usage is excluded.
* **Transfer** and **repeats** are separate from prompt development. The sample is small and correlated. Descriptive paired counts are more informative here than a claim about all coding tasks.

## Regenerate and verify

```sh
build/measurements --write
build/measurements --check
```

The renderer checks the project inventory, group sizes, arm pairing, held-out denominators and acceptance conditions before regenerating the README, images and [detailed measurement tables](../bench/RESULTS.md). A new run needs a sanitized export with the same schema. Keep sensitive paths, user content and generation transcripts out of public data.
