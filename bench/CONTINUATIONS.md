# Recovery from a recorded failure

[Home](../README.md) · [Native runs](NATIVE.md) · [Raw counters](continuations.json)

**Diagnostic only.** Each run starts with recorded actions from a known failure. The harness then calls local Qwen4 for the remaining decisions. These attempts contribute zero trials to the independent completion rate.

![Recorded continuations with open and hidden checks, submission and acceptance](../art/continuations.svg)

## Outcomes

| Run | Open checks | Scratch result | Inspections | Applied | Same bytes | Hidden | Sent | Accepted |
|---|---|---|---:|---|---|---:|---|---|
| D1 | 3/5 → 5/5 | 5/5 open | 2 | No | No | 25/25 | No | Fail |
| D2 | 5/7 → 5/7 | 0/2 eligible | 0 | No | — | 28/28 | No | Fail |
| D3 | 3/5 → 5/5 | 5/5 open | 1 | Yes | Yes | 25/25 | Yes | Fail |
| D4 | 5/7 → 7/7 | 1/3 eligible | 0 | Yes | — | 28/28 | Yes | Pass |

**Applied** requires an explicit model action. **Same bytes** compares the complete final files with the initial scratch proposal. A model can independently write similar code. Inspections count successful reads of a proposed edit. Sent means the author claimed completion. An audit can reject a submission even if every hidden behavior passed.

## Was the final proposal valid?

| Run | Stop | Requirements cited | Prediction | Authored test on independent audit |
|---|---|---:|---|---|
| D1 | Stalled | 0 | — | Valid regression |
| D2 | Stalled | 0 | — | The edited program still failed the authored check |
| D3 | Freeze | 7 | dispute | Expected output disagreed with the reference |
| D4 | Freeze | 7 | agree | Valid regression |

A frozen submission can still fail the independent audit. A stalled run has no accepted delivery even if its files already behave correctly. The prediction is a second opinion from the same model. It has no access to the reference.

## Call accounting

| Run | Task | Build | Replay calls | Replay tokens | Live calls | Live tokens | Lost requests | Invalid live actions | Parsed frames |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| D1 | Lantern | C4 | 4 | 63,537 | 7 | 71,708 | 0 | 4 | 0 |
| D2 | Atlas | C5 | 11 | 76,352 | 2 | 53,771 | 0 | 0 | 0 |
| D3 | Lantern | C7 | 4 | 63,537 | 8 | 54,172 | 0 | 2 | 0 |
| D4 | Atlas | C9 | 13 | 130,123 | 6 | 92,607 | 0 | 0 | 1 |

Replay tokens count previously recorded outputs. They are separate from newly generated tokens. Lost requests have no durable output. Parsed frames count read-only replies with redundant closing delimiters that passed schema validation.

## How the runs differ

* **D1 and D3** replay four saved actions, including a malformed edit. A unique delimiter repair can be tested on a copy. The files are unchanged at the start of live inference. D3 retains the proposal and last inspected page across compaction. It also uses a translated brief and an updated read-only parser. This comparison cannot isolate the effect of any single change.
* **D2** replays eight saved actions and repeats the last failed action three more times to trigger recovery. Two contexts try a narrow patch and a reconstruction separately. The selector can apply a proposal only if it improves a named check without losing an earlier pass.

* **D4** starts with all 13 actions from D2, including both proposed rewrites. The host tested 2 of 10 possible restorations on isolated copies. Candidate 2 restored a source fragment and improved 3 named outcomes, with no lost passes. The counter includes individual observations inside a test group. The model chose this third proposal. The [isolation controls](../tests/native/isolation.cpp) test this selection path. Replaying a known failure does not measure independent success on new tasks.

The replay inputs are held separately from the benchmark. The raw counters permit checking the chart and totals. They do not reconstruct the model transcripts. The linked controls exercise the mechanisms with synthetic replies.

[Scratch edit](../tests/native/drafts.cpp) · [Page recovery](../tests/native/inspection.cpp) · [Branch selection](../tests/native/alternatives.cpp) · [Read-only framing](../tests/native/framing.cpp)

## The cost of stopping early

The model wrote a regression test that agreed with its own program on four selected failures. In each case an early prefix would have shown a genuine improvement while hiding a later error. The [review tool](../src/native/trace.cpp) always retains the entire input.

![Where each sequence started failing against an independent reference](../art/traces.svg)

| Saved example | Steps | First change | First error | Correct changes | Wrong changes |
|:--|--:|--:|--:|--:|--:|
| Lantern · d3 · replay | 16 | 1 | 8 | 7 | 9 |
| Lantern · main-02 · full | 18 | 1 | 14 | 13 | 5 |
| Harbor · main-03 · full | 33 | 5 | 25 | 20 | 9 |
| Atlas · main-01 · control | 18 | 5 | 15 | 10 | 4 |

Across **85** prefixes, **50** changed the original output and agreed with the reference, **27** changed the output and disagreed, and **8** left the original output unchanged. A change means any difference in the observed result. The first error is the first prefix where the edited program disagreed with the reference. None of these four cases had a later return to agreement.

The live tool compares the starting and edited programs in both execution orders. Only this offline audit adds reference outputs. The examples were selected after failure and include one continuation. They provide no estimate of how often the tool helps on new tasks.

[Trace counters](traces.json) · [Reviewer protocol](../docs/design.md#tracing-a-stateful-example) · [Controls](../tests/native/trace.cpp)
