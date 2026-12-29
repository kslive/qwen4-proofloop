# The acceptance loop

[Overview](../README.md) · [Run locally](quickstart.md) · [Measurements](../bench/RESULTS.md)

## Who decides what

The local Qwen4 endpoint serves all roles. Roles receive separate prompts. They share the task contract and relevant files, but no private reasoning trace. A second call to the same model can repeat its mistakes. Executable checks remain necessary.

| Responsibility | Implementation | What crosses the boundary |
|---|---|---|
| Action selection | [C++ state machine](../src/loop.inc) | Required IDs, current specification and tree fingerprints, sealed receipts |
| Generation | [C++ streaming client](../src/q4.cpp) | Fixed alias, allowed role, system and user message, effort |
| Workspace | [Editing protocol](../src/native/workspace.cpp) | Explicitly writable files and read-only resources |
| Working set | [C++ selector](../src/compact.cpp) and [assembler](../src/native/context.cpp) | Pinned text, costs, identifiers and retrieval priorities |
| Persistence | [C++ journal](../src/ledger.cpp) and [host interface](../src/native/journal.cpp) | Committed state, outstanding effect intents and proof of settlement |
| Evaluation | [Adapter](../src/native/project.cpp) and [isolated runner](../src/native/runner.cpp) | Test inputs enter the sandbox. Expected results remain with the host. |

The core has no task-name branches. A trusted adapter supplies the scope, acceptance criteria, verifier and audit. The controller checks that the current version and exactly the required criterion IDs appear in each receipt. It rejects missing, duplicated, stale and unsuccessful checks. A model cannot submit its own receipts through the edit protocol.

## One task

1. Read the initial request, file tree and tool syntax. If a synthetic follow-up exists, it arrives after the first response in both arms. A premature completion is discarded.
2. In full mode a fresh planner proposes criteria, risks and a new test. The editing role can read, search, page through history, propose atomic replacements, request tests and offer a result. It cannot issue an arbitrary shell command.
3. A changed tree invalidates the review and old checks. The host applies a group of edits only if every path and replacement is valid. In full mode every revision triggers local checks. A failure includes bounded diagnostics.
4. After visible checks pass, a separate review gets the current files, the contract and check results. It can flag a concrete issue. The editor may repair it or present a reasoned counterexample for another review.
5. The host freezes the proposed version. The scorer sees a frozen pair and evaluates independent hidden conditions. These results never feed back into the evaluated attempts. A rejected or stalled task remains visible.

The live runner uses the service context window. There is no cumulative output-token or turn budget. Tool pages, finite context, process isolation, stall detection and a transport inactivity timeout still apply. The model can ask for more pages.

## Independent checks

In `--assure` mode, a fresh context must account for every clause of the brief and every output. Each item cites actual bytes from the current revision. A missing file, wrong quote or stale review keeps the task open. The model may still have misunderstood the requirement. Only the operator's separate audit can accept delivery.

For tasks with an authored regression test, [prediction](../src/native/forecast.cpp) hides the proposed expectation and implementation from another context. A disagreement requires an explanation grounded in the brief or its immutable inputs. The host can also run the same stimulus on the original and modified program. A difference alone cannot establish which behavior is correct.

[Measurement policy](autonomy.md) · [Coverage](../src/native/coverage.cpp) · [Recovery logic](../src/native/recovery.cpp) · [Trial edits](../src/native/workspace.cpp)

## Checking a counterexample

In `--assure` mode, the reviewer can check a calculation or run a concrete example before deciding. Each request describes the question and selects exactly one operation. Read-only SQLite can inspect declared files. Isolated C++ can recompute a result from those files. For a program, the reviewer can send inputs through its test driver. Available operations depend on the build and project.

For example, suppose a table looks correct but the reviewer suspects duplicate names.

```json
{"check":{"purpose":"Look for repeated names in the proposed index","query":"SELECT value, count(*) FROM json_each((SELECT content FROM files WHERE path='index.json')) GROUP BY value HAVING count(*)>1"}}
```

The reviewer receives the results as untrusted data and must give a separate verdict. An empty result only addresses this particular question. A failed calculation never clears a requirement. The protocol rejects combined edits, submissions and verdicts.

The [C++ implementation](../src/native/inquiry.cpp) records each observation against the task, file revision, edit sequence and review context. A retry of the same question can reuse the recorded output by reading the current prompt. A rebuttal starts a separate review. A restored file with identical bytes also starts a new review. The author sees the verdict and its evidence. The final coverage check receives no private review transcript.

The [protocol tests](../tests/native/inquiry.cpp) exercise live tools with fixed model replies. Use [paired runs](quickstart.md#compare-two-policies) to measure whether a live model benefits.

## Independent repair attempts

With `--assure`, a second stall on the same visible failures can open two [scratch branches](../src/native/alternatives.cpp). One checks the smallest failing step and the other rebuilds the rule from the request. Each sees the same starting revision. Neither sees the other proposal. A separate context chooses a candidate or discards both.

A candidate must fix at least one named check and preserve every previously passing one. Another run must reproduce this result before the host changes the workspace. The ordinary review, evidence requirements and final audit still apply. The branch mechanism has [scripted controls](../tests/native/alternatives.cpp). They measure the controller's decisions. Only a live trial can test a model's ability to propose a useful change.

### Handling damaged replies

The strict parser rejects duplicate keys, raw null bytes and multiple actions. For read-only lookups and independent predictions, the host can recognize one [complete data object](../src/native/framing.cpp) followed by redundant closing delimiters. It records both the raw reply and the exact boundary, then applies the normal schema checks. A write, a review verdict, a worker assignment or a submission cannot use this exception. A damaged edit can produce a separately checked [draft](../src/native/draft.cpp). Only a new explicit action can adopt it.

## Recovery

Before sending a request the host commits a waiting state. The answer is written atomically with the request fingerprint. A restart can replay a matching, fully received answer. If no answer arrived, the request is abandoned and may be regenerated. A mismatch fails closed.

A local journal uses SQLite WAL, checksums and a compare-and-swap head. A stale writer cannot append to the current revision. The state JSON file is a convenient mirror. A damaged mirror can be rebuilt from the journal. Nothing in that design protects against a malicious operator with write access to the entire machine.

For a real effect, persist the intent before acting. Reconcile against an independent observation before retrying an ambiguous action. An unresolved intent alone cannot prove success or guarantee exactly-once delivery. See the [failure injection tests](../tests/native/ledger.cpp) and [Android example](android.md).

## Context and liveness

The request, latest clarification, current progress and open obligations stay pinned. UTF-8 bytes give a conservative first estimate on the tested tokenizer. Near the window boundary the runner asks the actual tokenizer for counts, reserves room for a response, selects relevant items and checks the packed prompt again. The journal retains omitted items. A caller can search for matching lines or request a page by event ID and offset. A summary cannot clear a pending check.

If unchanged actions repeat, the full loop asks for a different hypothesis. Repeated reversals or no new evidence after a strategy change can end a task as stalled. During streaming, the client can abandon a long exactly periodic reasoning suffix. It uses in-memory fragment fingerprints, without storing the reasoning text. A retry of that revision can use thinking off. A stall counts as a failure even if some tests passed. These detectors are heuristics and may miss non-identical loops.

## Cache boundaries

* Keep the request, contract, tool instructions, plan and file order stable. Mutable progress follows the evidence. A server may reuse matching KV prefixes. Its eviction and allocation policy is external to the harness.
* [Token counts](../src/native/context.cpp) live with the trial, under its model, build and deployment identity. Each entry stores a content digest and a number. The harness keeps up to 8,192 entries. It checks the assembled request before inference.
* Scratch calculations run twice. A proposed edit needs explicit adoption. The final audit runs against the frozen tree, including a fresh comparison with the original code on an authored regression input where applicable.
* Model generations do not enter an answer cache. The only replay is recovery of a previously received response at its exact journal position. Fresh tests, a separate review and a terminal audit remain distinct.

## Extend the harness

Start with [the JSON adapter](../examples/dawn/proofloop.json). Define a deterministic specification identifier, a set of initial files, readable resources and two disjoint lists of required checks. Keep verification and any effectful tools under trusted host control. Never embed credentials in a manifest. The model only sees data exposed by the adapter. The supplied interface supports synthetic, scoped projects. Adapting a real workspace requires a separate isolation and permission design.

## Retrying a verification error

A reviewer can mistype a citation even when the file is correct. The host identifies the output and item number. When a long snippet matches a single location after collapsing spaces, tabs or line breaks, the next independent review receives the exact source bytes as a hint. It must check the meaning again and return a complete, exact set of citations. Spacing can be significant. A hint cannot satisfy an obligation.

For program predictions, the host enforces the public interface before comparing values. Line-oriented programs return an array of output strings. A component trace includes an initial snapshot and one snapshot after each operation. The shape check receives the stimulus and the proposed result. It cannot see the expected answer. JavaScript and document values retain their unrestricted JSON types.

When a repeated C++ calculation reproduces every requested file byte for byte, the host records the match and leaves the workspace, independent review and any pending draft intact. Matching outputs require no adoption. A second calculation can share the same wrong assumption. It never grants acceptance.

## Tracing a stateful example

A reviewer can ask for a [trace](../src/native/trace.cpp) over a complete, ordered input. The runner compares the starting program to the candidate after each prefix and always runs the full input on the same page. It repeats both sets in reverse order. A failure to run, inconsistent results or missing observations make that comparison unavailable. The entire trace stays outside the agent's writable files.

The observation records where the two programs first differ on the page, the intervals where they return different outputs and the difference at the end. Intermediate differences can disappear and return. A page may cover only part of the sequence. A reviewer can request the next page without changing the full input. There is no assumption that a difference is a defect. The reviewer must reason from the public instructions and check the end state.

The [diagnostic replay](../bench/CONTINUATIONS.md#the-cost-of-stopping-early) uses references only after the attempts have ended. During a task, neither the trace nor a model context can access these answers. A prefix cannot replace the authored regression case or clear an obligation.

## Deciding on a repeated patch

In a guided author turn, two scratch experiments may produce exactly the same patch, passing check counts and observations without changing the working files. The [decision step](../src/native/decision.cpp) presents the public request, the actual files and the proposed replacements in a fresh context. The author can apply the patch, discard it or defer the choice. This path is unavailable to workers and cannot call another agent, submit a result or waive a check.

A decision is bound to the task, starting revision and proposed revision. Each such transition gets at most one focused decision. Identical read-only results, different observations, failed trials and an already verified working copy do not trigger it. Applying the patch requires the author's explicit choice. It invalidates former checks and opens the usual validation path. If an interruption occurs, the journal binds a saved choice to its exact request. See the [restart and rejection controls](../tests/native/decision.cpp), including a candidate that passes every visible check and still fails the independent audit.
