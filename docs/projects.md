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

## Large workspaces

A targeted read should give the author room to reason about the requested file. Guided runs switch to focused source views when the original writable files total at least 128 KiB. The controller checks this threshold once against the original project, so an edit cannot switch policies midway. Control runs and delegated workers keep their existing behavior.

[Run the four samples](../bench/CALIBRATION.md#repeat-locally) · [Check the saved solutions](../bench/CALIBRATION.md#test-the-saved-solutions) · [Read the selection code](../src/native/focus.cpp)

### Which files enter the prompt

The planner gets up to 48 KiB of source across the workspace. It can group a goal, file paths and open check IDs into a stage. The controller ignores invalid groups. Stages only guide file selection. On a shared failing check, the controller can suggest an untouched component before returning to earlier edits. The author can always request a different file.

Working turns allocate up to 144 KiB to the main source view. Small files can fit in full. Partial views show UTF-8 byte offsets so the author can continue with a page request. Search hints, the brief, tool output, recent events and instructions use additional space. The regular context packer still applies. Independent review, forecasts and final grading retain their own input rules.

| Author action | What to expect |
|---|---|
| `{"read":["src/main.mjs"]}` | The current file, or a labeled excerpt if it exceeds its share. |
| `{"find":"function convert"}` | Matching files with excerpts centered on the first hit when needed. A miss keeps source context available. |
| `{"page":{"path":"src/main.mjs","start":0}}` | A byte range aligned to a UTF-8 character boundary. |
| `{"recall":["L0"]}` | An older event from the journal. Check its revision before using it. |

Before the first edit and after a failed check, two consecutive reads can keep both sides of an interface visible. A read of up to eight paths can bring forward complete files from the preceding read on the same revision when space remains. The current request takes priority. A combined file read and history lookup returns both. For large projects the author can add one unverified note to a read, search, page, history, recall or edit action.

```json
{"read":["src/measure.cpp"],"note":"The line breaker passes the full line to measure. Check how the first character is charged."}
```

Keep the note beside the action in the JSON object. A standalone `page` or `history` request also accepts a note inside that field. Use just one location for a note. Both forms share validation and repeat detection.

A note is limited to 800 UTF-8 bytes. It belongs to the event history and cannot authorize access, satisfy a check or erase a repeated lookup. An edit that leaves all files unchanged drops the note. The independent reviewer does not see these notes. After several lookups on one revision, the author gets a reminder to make a small change.

When switching files, the author can see up to six short excerpts for the two most recent successful searches. After three source lookups, a new exact search can also show a short excerpt from the preceding one. The earlier hit is labeled separately. An edit clears these references. A failed search for a compound name can suggest locations for individual terms. Those are navigation hints only. Edits still require an exact unique match or a full replacement. If one match fails, the whole group is rejected and the diagnostic identifies its position.

### How a failed check guides the next edit

When the current open checks fail, Proofloop looks for a listed path and a one-based line number in the diagnostic. If it finds no usable location, it looks for an exact, distinctive phrase in the current files. Short messages need a unique quoted literal. The search considers up to 128 phrases in the first 8 KiB of output. A match can bring a relevant file into view or jump to a later part of a long file. An explicit read or page still takes priority. The search looks only at declared content in memory. A match suggests where to investigate and has no role in grading.

Working prompts shorten JavaScript stack traces when frames name files outside the project. Local frames and failure messages stay visible. The full check event remains available through recall and the reviewer gets the original diagnostic.

When the same message recurs on another revision, the author can also see a change in line number for a matching external frame. For example, two steps in a test can time out with the same message. A shift in the stack trace can help the author investigate a different step. The controller checks the most recent 64 events, ignores ambiguous matches and never counts a location change as a passing check.

If the latest three checked revisions have identical failing results and diagnostics, the controller compares their file digests. When both edits touched only the same file, the author gets a reminder to trace an input through the caller and the code that uses the result. The reminder does not block another edit or change the score.

After three source lookups on a revision with a repeated failure, the controller can flag a JavaScript or TypeScript call whose object argument gained a field. It looks for a unique binding in another file with the former set of three or more names. This check covers a limited set of single-line forms. It skips obvious ambiguity, spread syntax and files that already mention the field. Matching names do not prove a connection.

After five source lookups on a revision with a repeated open failure, the controller can suggest a connection to an untouched file. It looks for two identifiers from the brief near one another on changed lines and in an unmodified output. It shows a short excerpt from the closest match on each side. The search covers at most 8 MiB of original and current text combined. This lexical hint cannot determine whether the files interact at runtime.

A request that combines an edit with `read`, `find` or `page` uses the proposed files for the lookup. The next view refers to the resulting revision. A search can find a name introduced by the edit. A page outside the new file or a request for an unknown file rejects the entire action, leaving the previous files intact.

The author and the reviewer are asked to check each named interface against its own contract. Two functions can agree with each other while breaking a public interface. The [Columns example](../bench/CALIBRATION.md#test-the-saved-solutions) includes an executable test for that case. The prompts alone cannot guarantee it.

The author gets a short recent history. Reordering the same list of paths can trigger a change of strategy. A different literal, byte range or file revision counts as new evidence. If a partial repair stalls, the controller can give it a fresh attempt for that set of open outcomes. The accepted files still need current checks, review and a separate audit. Use `progress` to check the outcome before trying a new approach.

### Reproduce a multi-file repair

The [calibration generator](../bench/calibration.cjs) creates a JavaScript project with three implementation modules and eight factory tables. The task is to correct unit conversion and report repeated samples while preserving the original tables. The small variant has the same contract with fewer calibration entries. The generator needs Node.js and creates a new directory. No package install is required.

```sh
mkdir -p sandbox
lab=$(mktemp -d "$PWD/sandbox/calibration.XXXXXXXX")
node bench/calibration.cjs "$lab/full"
node bench/calibration.cjs "$lab/small" --small
build/bin/proofloop inspect "$lab/full"
build/bin/proofloop inspect "$lab/small"
ctest --test-dir build -R '^focus$' --output-on-failure
```

On macOS, with a [local endpoint and deployment digest](quickstart.md#connect-a-local-qwen4-endpoint), run the two variants under separate trial names.

```sh
export PROOFLOOP_NODE="$(node -p 'process.execPath')"
build/bin/proofloop work "$lab/full" bench-wide 8080 "$PIN" --effort=high --sampling=greedy
build/bin/proofloop work "$lab/small" bench-small 8080 "$PIN" --effort=high --sampling=greedy
```

Each calibration variant has seven open cases. After the candidate freezes, nineteen additional cases check behavior and eight exact comparisons protect the factory tables. The [C++ project](../bench/columns.cjs) tests line wrapping and glyph advances. Generate it with `node bench/columns.cjs "$lab/columns"` and use a separate trial name. Its final audit covers twenty examples and seven headers.

The [stamp editor](../bench/mosaic.cjs) tests six JavaScript modules that share a pipeline for transforming and drawing patterns. Generate it with `node bench/mosaic.cjs "$lab/mosaic"`. Its final audit covers 22 examples and five immutable pattern books. Give this project a distinct trial name. Its project ID `mosaic` also appears in an unrelated catalog entry for stock reconciliation.

Compare accepted deliveries first. For each completed call, the private journal records the input and output token counts reported by the backend. The `sourceView` receipt describes source selection before final context packing. Keep the journal private.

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

### Correct a draft before applying it

On large projects, the author can patch the proposed files in isolation. Use the ID of the current draft and match text in that draft.

```json
{"reviseTrial":"trial-id","changes":[{"path":"src/measure.cpp","old":"width += 1;","new":"width += advance;"}]}
```

The controller checks the combined edit list against the same base and runs the open checks on a copy. A valid revision replaces the draft and returns a new ID, even if a check fails. Invalid edits keep the previous draft. Proposals that include probe inputs require a new trial with those inputs. To use the result, explicitly adopt the new ID. Adoption still requires fresh checks.

A single JSON edit object wrapped in a Markdown `json` block can also become a draft on large projects. The object must be complete, even if the closing fence is missing. Only `changes` and an optional boolean `run` are allowed. Extra text, multiple commands and duplicate keys fail validation. This recovery path never edits the live files.

### When a replacement names the wrong file

After a failed open check on a large project, a rejected edit may yield a separate [scratch proposal](../src/native/draft.cpp). The edit must request a check and contain 2 to 16 exact replacements addressed to one writable file. At least one must match that file. Every missing span must contain at least 24 bytes after trimming and have exactly one match in the same other writable file. An extra match in a read-only input, overlapping edits or a missing plan rules this out. The controller checks the edit order too.

The original action stays rejected. The proposal changes only the affected paths and lists the replacement numbers, starting at one. A rejected note is never copied into the proposal. This feature runs at most once per file revision in solo mode, skips projects over 8 MiB of current source and inputs, and leaves any existing proposal alone.

Inspect the proposal before deciding. A large-project inspection may carry a short `note` alongside `inspect`. Changing a note cannot make an old page count as new.

Only an explicit `adopt` command with the current ID can apply the proposal. On large projects it may carry a short `note` and an optional `"run":true`. A false run flag, extra edits or a submission in the same command invalidate the choice. Every adoption requires a fresh check. A successful scratch check alone can never deliver a project.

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
