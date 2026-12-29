# Start with a brief

[Overview](../README.md) · [Local model setup](quickstart.md) · [Project format](projects.md) · [Example brief](../examples/dawn/brief.json)

![Two separate jobs for Qwen4. The first predicts checks, the second implements the request. An independent verifier decides whether to release the frozen files.](../art/brief.svg)

A user can describe a task without writing a test suite. In this experimental mode, Qwen4 proposes executable checks before working on the solution. Agreement between two contexts of the same model can still reproduce the same mistake. Proofloop therefore distinguishes a **candidate** from a **verified delivery**.

## Try it on synthetic files

The [Dawn folder](../examples/dawn/) contains both an ordinary brief and a separate assessment supplied by the project owner. The first command opens only `brief.json` and its declared files. It cannot read the owner's assessment through the workspace. Set `PIN` to the deployment digest described in the [quickstart](quickstart.md#connect-a-local-qwen4-endpoint). Build with the SQLite calculator for this example.

```sh
node bin/proofloop.mjs brief examples/dawn example 8080 "$PIN"
node bin/proofloop.mjs brief-status examples/dawn example
node bin/proofloop.mjs verify-brief examples/dawn example examples/dawn
```

The last command needs no model server. It takes the source directory, trial name and directory with the independent `proofloop.json`. A verifier may be prepared separately with a copy of the same starting files. It must match the request, updates, contract, project ID, formats, stack and initial file contents.

To allow same-model subagents during implementation, give the experiment its own trial name.

```sh
node bin/proofloop.mjs brief examples/dawn shared 8080 "$PIN" --team --jobs=1
node bin/proofloop.mjs brief-status examples/dawn shared
node bin/proofloop.mjs verify-brief examples/dawn shared examples/dawn
```

One slot is sufficient. Independent contexts take turns on the same connection. More slots allow concurrency. The coordinator decides when to delegate. Re-run the exact command to resume an interrupted phase. Progress is kept separately for assessment, implementation and any workers.

## Write a new task

Use [the project format](projects.md), set `format` to `proofloop/brief-1` and omit `checks` and `audit`. Only the request, an optional update, optional contract, explicitly declared input files and output formats are required alongside the ID and `synthetic: true` marker. Use the same sandbox and supported stacks as a regular project. The tool has no permission to change the source project.

1. **Predict.** A separate context writes `assessment.json`. Each rule cites text in the brief, names output paths and supplies an expected value, a read-only SQL predicate or an executable input with an expected result. The host checks form and coverage. Exact quotes establish where a rule came from. They cannot establish its meaning.
2. **Implement.** A fresh context gets the brief and a workspace. The draft checks are fixed. The implementer receives feedback through the open verification loop. A reviewer can flag issues and send the task back for repair.
3. **Challenge.** For text and JSON artifacts the harness changes each output in isolation and reruns the draft checks. If all attempted changes to any one output go unnoticed it withholds the export. This smoke test can miss bad rules or reject a field with several valid representations. No such mutation score is assumed for executable projects.
4. **Verify.** The offline verifier binds an independent project before checking the frozen bytes. Both its open checks and its audit must pass. Replacing failed tests requires a new trial. A durable decision lets a verified export finish after an interruption.

## Read the result

| Observation | Meaning |
|---|---|
| `accepted: false` with `model-checks-only` | A candidate passed the model's own checks. Independent confirmation is pending. |
| `insensitive-check` | One artifact could be modified in every attempted way without a failure. No candidate was exported. |
| `invalid-assessment` | The model could not establish a usable check set. |
| `failed-independent-checks` | The candidate failed independent verification. |
| `independently-verified` | The pinned owner checks passed on the unchanged submission. |

Candidate files live in `runs/<trial>/<id>/<mode>/work/candidate/`. Only independently confirmed files are copied to `work/delivery/`. Status reports the past verification and the current condition of that copy separately. The journal and local manifest must stay private. Integrity checks detect inconsistent records and copies. They rely on the operator controlling the host.

A verified result is only as good as the supplied checks. The protocol tests include deliberate agreement on a wrong answer, a vacuous rule, a changed verdict, a mismatched project, and termination between a decision and its export. These are engineering checks. They do not measure a model's success rate.
