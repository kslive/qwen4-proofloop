# One model, isolated contexts

[Quickstart](quickstart.md) · [Design](design.md) · [Evidence](../bench/ARCHIVE.md#one-endpoint-study) · [Project](../examples/folio.json)

![Folio pilot and its two paths through a single Qwen4 endpoint](../art/contexts.svg)

## Choose a mode

Start with a local model and the deployment digest in the [quickstart](quickstart.md#connect-a-local-qwen4-endpoint). Use a different trial name for each comparison.

| Command after `build/bin/proofloop` | How the work runs |
|---|---|
| `solve folio alone 8080 "$PIN"` | One agent owns every edit. Planning and review have separate contexts. |
| `solve folio serial 8080 "$PIN" --team --jobs=1` | The same agent can delegate. Each child takes a turn on the one client. |
| `solve folio automatic 8080 "$PIN" --team` | The same client can overlap independent assignments if its server advertises capacity. |
| `status folio automatic` | Inspect the frozen revision, current checks and any open proposals. |

The coordinator chooses whether to delegate. Enabling the option does not force any calls. The [Folio brief](../examples/folio.json) explicitly asks for two independent reviews when possible. The run log distinguishes enabling delegation from actually using it.

The controller reads the optional `total_slots` field described in the [llama.cpp server documentation](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md). Missing, invalid and unavailable hints select a serial queue. `--jobs=N` can lower the overlap. It never limits the total number of assignments, reasoning tokens or turns. The hint describes capacity. Availability and performance can vary. Scheduling can change between restarts without changing ownership or the submission.

## Isolate, then integrate

1. The coordinator gets the current brief and plan. It can submit one assignment batch. Each job lists a goal and the files it may change.
2. The [C++ gate](../src/delegate.inc) checks the source revision, model identity and file owners. A file can have one owner in a batch. An empty write list gives read-only access.
3. Each child receives its own context and the same base snapshot. It sees neither the other children's proposals nor the hidden tests. A child can request visible diagnostics. It has no release authority and cannot delegate recursively.
4. The [host](../src/native/delegation.cpp) waits for all children. It verifies every saved turn, file set and revision before applying one staged patch. An incomplete submission discards all edits in the batch. The coordinator treats the reports as untrusted input.
5. The merged revision must pass the usual visible checks and independent review. An external audit reopens the receipts and checks the actual frozen files. A worker's claim of success cannot satisfy it.

A model action can look like this. Only paths already present in the task's writable manifest are eligible.

```json
{
  "delegate": [
    {"goal": "Reconcile the current releases against the policy", "write": ["rights.json"]},
    {"goal": "Select one qualifying take per recording", "write": ["sound.json"]},
    {"goal": "Inspect the final sorting requirements", "write": []}
  ]
}
```

## Recover a partial batch

Repeat the same command with the original trial name, build, model pin and task. The coordinator journals the assignment before starting children. An interrupted, unacknowledged inference may be requested again. A committed result is checked against its original request and reused. A pending external effect blocks progress until reconciled.

`status` reports the parent and child call counts separately. On a completed solve the final `calls` and `tokens` include the children. `peak` counts overlapping worker calls in the client. A value of one is sufficient to support any number of queued assignments. It does not measure simultaneous GPU execution.

[Transport and CLI tests](../tests/native/cli.cpp) run a single local mock server. [Failure injection](../tests/native/delegation.cpp) also exercises process death, overbroad changes, stale copies and altered receipts. These checks cover mechanics only. The [live results](../bench/ARCHIVE.md#one-endpoint-study) show a separate model experiment.

## Try a code project

![The Estuary experiment tests individual modules and the integrated system separately](../art/estuary.svg)

[Estuary](../examples/estuary.json) asks for three ES modules. One tracks changing availability, one orders requests and one schedules visits. When delegation is enabled, the request explicitly asks for two writers. The lead owns the final module. This code example needs the macOS execution sandbox.

```sh
build/bin/proofloop solve estuary estuary-solo 8080 "$PIN"
build/bin/proofloop solve estuary estuary-team 8080 "$PIN" --team --jobs=1
```

Read the [measured comparison](../bench/ARCHIVE.md#integrating-two-worker-edits) for what happened after the two proposals were combined. [Short standalone requests](../bench/FIELD.md) separately test whether the same model decides to delegate when it has a choice.
