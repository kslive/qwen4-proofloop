# Bring a project

[Overview](../README.md) · [Build and model setup](quickstart.md) · [Subagents](delegation.md) · [Without tests](brief.md) · [Dawn files](../examples/dawn/)

![Dawn. The original observation log stays in place. A private copy goes through open and withheld checks.](../art/workspace.svg)

An operator supplies a brief, a file list and a way to check the result. Proofloop reads the definition at runtime. A new task needs no registration, station inventory or changes to the agent. This interface is for **synthetic, offline projects**. Keep personal files, production code and credentials out of the input.

## First run

The [Dawn project](../examples/dawn/proofloop.json) asks for two consistent products from a night of observations. Its open checks test shape. The audit checks record order and independently calculated totals. It uses the SQLite calculator described below.

```sh
# Inspect file counts, verification groups and the revision without contacting a model.
build/bin/proofloop inspect examples/dawn

# Choose one of these, or run them as separate trials to compare the modes.
build/bin/proofloop work examples/dawn alone 8080 "$PIN"
build/bin/proofloop work examples/dawn team 8080 "$PIN" --team

# Read a saved checkpoint without starting inference.
build/bin/proofloop progress examples/dawn team
```

Use the deployment digest described in the [quickstart](quickstart.md#connect-a-local-qwen4-endpoint). The endpoint, checkpoint and verification rules stay the same in both modes. One server slot can serve all contexts in sequence. Use `--team --jobs=1` to force this even on a larger server.

Run the same command after an interruption. The journal binds the session to the inputs, the model digest, build and execution mode. If any of those changed, choose a new trial name. A frozen attempt can have a negative verdict. Inspect `accepted` and `reason` in the final JSON record.

A successful `work` run writes its checked output under `runs/<trial>/<id>/<solo-or-team>/delivery/`. Source files stay in place. A second export checks any existing delivery byte for byte and refuses to replace conflicting files. Treat the entire `runs` directory as private. It contains model responses, working files and progress records.

## Define the task

Create `proofloop.json` at the project root. The [example directory](../examples/dawn/) is a starting point. Use a UTF-8 JSON object with the following fields.

| Field | Meaning |
|---|---|
| `format` | `"proofloop/1"` |
| `synthetic` | `true`. Only use generated examples you control. |
| `id` | A short lowercase slug with optional digits and hyphens. |
| `request` | What the user wants to receive. |
| `update` | Optional follow-up shown after the initial exploration. |
| `contract` | Rules for valid answers, input formats and allowed assumptions. |
| `inputs` | An array of exact file paths for read-only context. |
| `outputs` | Object mapping each writable path to `"json"`, `"text"` or `"source"`. |
| `stack` | Defaults to `"artifact"`. Code projects use `"cpp"`, `"js"`, `"swift"`, `"kt"` or `"rn"`. |
| `checks` | An array of open checks. Their results can guide repairs. |
| `audit` | An independent set of checks, applied after freezing. |

Every path is relative to this project. Directories, traversal, links, duplicate paths, lists with ambiguous case or normalization and implicit scans are rejected. Only named files enter the snapshot. Include paths from untrusted input only after reviewing their scope. No file may share a name with the task definition. A missing output starts as `null` for JSON or an empty string for other formats. Preexisting JSON outputs must parse.

## Define success

Each verification group needs its own `id`. The following three forms are available. Both open and final verification must be nonempty.

**An exact artifact** checks semantic JSON equality or exact text. Array order matters. Object member order does not.

```json
{"id":"set-and-order","path":"out/keep.json","equals":["F3","F6","F7"]}
```

**A predicate** can accept many valid answers. It must return one row, one column and the number 1. Each call opens a separate in-memory database. Its table `files(path,content,writable)` contains the current snapshot. Its JSON functions can check associations, totals, uniqueness and ordering across files.

```json
{"id":"nonempty-list","sql":"SELECT json_type(content)='array' AND json_array_length(content)>0 FROM files WHERE path='out/keep.json'"}
```

**Execution cases** supply inputs and expected values. A code project must include runnable cases on both sides. Mark all outputs `"source"`, under `src/`, using the existing [driver contracts](../src/native/runner.cpp). Only input values and the candidate code enter the isolated execution. The original [platform requirements](quickstart.md#optional-code-projects-on-macos) apply. The [C++ project test](../tests/native/loom.cpp) checks a generated project using an independent implementation.

```json
{"id":"durations","cases":[{"input":[59,60,61],"expected":[1,1,2]}]}
```

Only describe requirements the user could know. Include boundary conditions and linked artifacts in the audit. Try a correct solution, the original broken state and plausible but incomplete alternatives. A validator that only checks for the existence of files is weak evidence. Proofloop can enforce the supplied rules but cannot supply missing requirements or certify arbitrary behavior.

## Predict an answer before reading the work

A public probe asks a fresh context of the same Qwen4 model to predict an answer from the instructions and read-only files. The host compares that prediction with a specific part of the output or a fresh execution of the program. A blind prediction can challenge an answer even if the visible checks pass. Both sessions can make the same mistake. Keep independent audit cases.

For an artifact, add a `probes` array to `proofloop.json`. This example asks for the disposition of a single record.

```json
{
  "probes": [
    {"from":"requests.json", "select":"/3", "path":"decisions.json", "at":"/3/status"}
  ]
}
```

* `from` must name an immutable input in the manifest. `select` is a JSON Pointer. Omitting it supplies the complete input text for an artifact.
* `path` names a declared output. `at` is a JSON Pointer into that output. An empty pointer means the whole value. A text file can only be checked as a whole.
* For a program, use only `from` and an optional `select`. The chosen JSON value must be valid input for the adapter. The host runs the probes twice in separate processes and rejects unstable output.
* Keep all probes public. Never put withheld answers in an input. An absent output location fails an open check. Every agreed prediction still needs a review and the independent audit.

Compare review alone against prediction followed by review on the same input. Choose a new trial name for each pair.

```sh
build/bin/proofloop profile-work sample pair-1 review 8080 "$PIN"
build/bin/proofloop profile-work sample pair-1 forecast 8080 "$PIN"
build/bin/proofloop compare-work sample pair-1
```

Both variants run the same shape checks. Each starts with a fresh workspace. Scoring waits for both submissions to freeze. The grader repeats the measurements against the frozen files. A disagreement requires the reviewer to cite the original instructions or an immutable source before passing that revision. See the [implementation](../src/native/probes.cpp) and [control cases](../tests/native/probes.cpp).

## Inspection and repair

A solver can ask for a temporary edit with `trial` and run the project's open checks. Code adapters also allow the solver to choose probe inputs and observe the actual outputs without asking for expected answers. A trial changes no active files. `adopt` checks the saved revision and patch, then forces a new verification. A fresh diagnostic context can inspect a repeated failure without inheriting the prior plan. The solver still needs the ordinary checks, review and audit.

When the calculator is available, a solver can ask for a read-only `query`. It can turn rows into JSON, or propose a set of destination files in one operation. Output paths must already belong to the requesting context. The host validates every result before applying the group. A calculation cannot mark a task complete. A Boolean `run` on a query requests fresh open checks. Use `unicode`, `char`, `hex` and `printf` for text inspection and formatting. Column labels count toward the output size budget, so a long expression can still return a single Boolean.

The [C++ query program](../src/query.cpp) uses an in-memory table, an allowlist of functions, SQLite's [authorizer](https://www.sqlite.org/c3ref/set_authorizer.html), [resource limits](https://www.sqlite.org/c3ref/limit.html) and an [interrupt callback](https://www.sqlite.org/c3ref/progress_handler.html). It only receives visible project files. Use current SQLite with JSON functions and the hard heap guard. There is no shell tool in the project format.

### Isolated C++ calculations

For search, simulation and data processing, the guided author can request a [calculation](../src/native/compute.cpp) on macOS. The child receives the selected text values in input order. It reads no project paths from its working directory. Here is a preview action.

```json
{"compute":{"inputs":["data/rows.txt"],"source":"#include <string>\n#include <vector>\nusing namespace std;\nvector<string> calculate(const vector<string>& x){return {to_string(x.at(0).size())};}"}}
```

The example requires a file named `data/rows.txt` in the manifest. To try an edit, add `"outputs":["out/size.json"]` inside `compute` and declare the output in the manifest. Return one UTF-8 string for each destination. Newlines and tabs survive the length-prefixed protocol. The driver accepts up to 4,096 fields, 64 MiB of input and 1,800,000 bytes of framed output. The host checks byte agreement across two executions, validates the entire proposed change and runs open checks on a copy.

Inspect a proposal with `{"inspect":"trial-id"}` and apply it with `{"adopt":"trial-id"}`. Use the actual ID in the response. A different project, clarification, edited file or altered proposal invalidates the ID. Adoption triggers fresh verification. The tool has no shell or delivery action. Disable it at configure time with `-DPROOFLOOP_COMPUTE=OFF`.

The author can read a longer proposal in pages. Pass the next byte offset from the response, for example `{"inspect":"trial-id","start":12000}`. Offsets inside a UTF-8 character snap to its beginning. The prompt carries the next valid offset across restarts and history compaction. A fresh reviewer never receives the scratch file.

Use `{"discardTrial":"trial-id"}` to drop a proposal. Inspection, rejection and adoption each require a separate action. The `pendingTrial` field in progress reports shows open check counts and the last page range without exposing any edit text. Current checks and scratch checks stay separate.

### When a repair breaks another check

The guided loop keeps the identities of passing and failing open checks with each verified revision. For stable groups of examples it tracks individual outcomes. A test written by the model can change with a patch, so it has no stable example number. The controller can flag a loss even at the same total score.

If the current revision fails, the agent can inspect a previous version with `{"compare":"R1"}`. The host reads a checked frame from its local journal, validates the chain through the present head and shows the first differing fragment per file. It never gives the model the database or any hidden results.

The action `{"restore":{"from":"R1","paths":["out/time.json"]}}` restores only the named files. The ordinary edit validator checks the complete group before writing. A successful restore keeps newer changes elsewhere, invalidates the previous review and runs fresh checks. This is a new revision. History and the original source directory stay intact.

### When two attempted repairs stall

With `--assure`, a failed code repair can reach [source isolation](../src/native/isolation.cpp). The runner compares the current implementation with the original writable source. It pairs unique lines using shared names and neighboring lines. It tries one original statement at a time on a copy. In a multiple-file rewrite it can also try restoring a single file. Input files, expected outputs and the separately authored regression test stay untouched.

Each attempt saves its result to the journal. `progress` reports `sourceProbes` separately from model calls and shows `isolating.tried` and `isolating.total` during the search. If the process stops, the next run verifies the same plan and continues at the first unrecorded check.

A candidate must fix at least one named result, retain all previous passes and keep the original checks identifiable. An independent Qwen4 context must see the complete proposal and explicitly choose it. The runner repeats the visible checks before applying the change. The normal review, submission and independent audit are still required. A useful restoration can still remove intended behavior, so the reviewer must consider the full request.

## Scope of the evidence

Independent checks come from the project author. Their definitions are absent from model requests. The same local Qwen4 supplies the optional planning, delegated work and review. A second context can repeat the same mistake. The outside audit remains essential.

The format and restart tests use scripted responses. See the [scorecard](../bench/RESULTS.md) for measurements on a real model. The fixed benchmark uses `run` for comparable experiments. The newer tools in `work` and `solve` do not retroactively change its scores.

## Independent comparisons

The optional [comparison pass](../src/native/relations.cpp) asks a separate context of the same model for a relationship that follows from the user's instructions. It sees the final brief and immutable inputs. It cannot inspect candidate outputs, edit files, delegate, see past decisions or obtain the hidden evaluator's answers.

For example, consider a program that sorts names and retains duplicates. Reversing the input should preserve the full output. Adding a second copy of an existing name should change it. The second check helps catch an implementation that always returns an empty list. Neither observation establishes that the names were sorted correctly.

* A program hypothesis contains two valid inputs. A document hypothesis contains two read-only queries over the same files. Use deterministic row order. For documents, two empty result sets are inconclusive.
* Each hypothesis names a public source, quotes it verbatim, states the expected relationship and explains it. Matching words establish provenance. The reviewer still has to check the inference.
* The runner compares whole results, the last element, or the value at a JSON pointer under either selection. Missing values and tool failures are recorded separately. Two reversed copies of the same comparison count once at most. A model may explicitly give a reason for proposing none.
* A conflict goes to the reviewer with the two observations. To pass anyway, the reviewer must address every contradiction and missing observation, with a specific reason and a source quotation for each. An issue returns to the author. A match never overrides the task's own checks.
* The proposal survives a restart. An edit invalidates all observations and review decisions for the old files. The runner repeats the original pairs on the new revision. Before scoring, it reruns the measurements and checks the result against the saved record.

This is an experimental control for correlated mistakes. A plausible comparison can still be irrelevant or wrong. A reviewer can overlook a conflict even when it quotes a relevant instruction. The hidden task evaluator remains independent. Use [the paired protocol](quickstart.md#compare-related-inputs) to measure the effect on complete submissions.
