# Recovery from a recorded failure

[Home](../README.md) · [Native runs](NATIVE.md) · [Raw counters](continuations.json)

**Diagnostic only.** Each run starts with recorded actions from a known failure. The harness then calls local Qwen4 for the remaining decisions. These attempts contribute zero trials to the independent completion rate.

![Three continuations with open and hidden checks, submission and acceptance](../art/continuations.svg)

## Outcomes

| Run | Open checks | Scratch result | Inspections | Applied | Same bytes | Hidden | Sent | Accepted |
|---|---|---|---:|---|---|---:|---|---|
| D1 | 3/5 → 5/5 | 5/5 open | 2 | No | No | 25/25 | No | Fail |
| D2 | 5/7 → 5/7 | 0/2 eligible | 0 | No | — | 28/28 | No | Fail |
| D3 | 3/5 → 5/5 | 5/5 open | 1 | Yes | Yes | 25/25 | Yes | Fail |

**Applied** requires an explicit model action. **Same bytes** compares the complete final files with the initial scratch proposal. A model can independently write similar code. Inspections count successful reads of a proposed edit. Sent means the author claimed completion. An audit can reject a submission even if every hidden behavior passed.

## Which check stopped the run?

| Run | Stop | Requirements cited | Prediction | Authored test on independent audit |
|---|---|---:|---|---|
| D1 | Stalled | 0 | — | Valid regression |
| D2 | Stalled | 0 | — | The edited program still failed the authored check |
| D3 | Freeze | 7 | dispute | Expected output disagreed with the reference |

A frozen submission can still fail the independent audit. A stalled run has no accepted delivery even if its files already behave correctly. The prediction is a second opinion from the same model. It has no access to the reference.

## Call accounting

| Run | Task | Build | Replay calls | Replay tokens | Live calls | Live tokens | Lost requests | Invalid live actions | Parsed frames |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| D1 | Lantern | C4 | 4 | 63,537 | 7 | 71,708 | 0 | 4 | 0 |
| D2 | Atlas | C5 | 11 | 76,352 | 2 | 53,771 | 0 | 0 | 0 |
| D3 | Lantern | C7 | 4 | 63,537 | 8 | 54,172 | 0 | 2 | 0 |

Replay tokens count previously recorded outputs. They are separate from newly generated tokens. Lost requests have no durable output. Parsed frames count read-only replies with redundant closing delimiters that passed schema validation.

## How the runs differ

* **D1 and D3** replay four saved actions, including a malformed edit. A unique delimiter repair can be tested on a copy. The files are unchanged at the start of live inference. D3 retains the proposal and last inspected page across compaction. It also uses a translated brief and an updated read-only parser. This comparison cannot isolate the effect of any single change.
* **D2** replays eight saved actions and repeats the last failed action three more times to trigger recovery. Two contexts try a narrow patch and a reconstruction separately. The selector can apply a proposal only if it improves a named check without losing an earlier pass.

The replay inputs are held separately from the benchmark. The raw counters permit checking the chart and totals. They do not reconstruct the model transcripts. The linked controls exercise the mechanisms with synthetic replies.

[Scratch edit](../tests/native/drafts.cpp) · [Page recovery](../tests/native/inspection.cpp) · [Branch selection](../tests/native/alternatives.cpp) · [Read-only framing](../tests/native/framing.cpp)
