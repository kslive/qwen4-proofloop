# Measuring independent completion

[Overview](../README.md) · [Research](research.md) · [Paired study](../bench/RESULTS.md) · [Native runs](../bench/NATIVE.md)

## What counts

The unit is the original request, including its last clarification. Use standard Qwen4 35B A3B for every decision. A separate context means another invocation of those weights. Only the operator's offline scorer can release an independently checked result.

One attempt starts with untouched inputs and ends with a frozen proposal or an explicit stop. Recovery inside the same journal belongs to that attempt. A later clean run has its own row. Never replace a failed attempt with a successful rerun.

For each task, report the following separately.

* **Delivered** requires an explicit submission, all visible checks, current review evidence and an independent score on the exact frozen files. A missing deliverable or an invalid test fails the entire request.
* **Behavior** measures the hidden cases that pass. Count each task once in the delivery rate even if it has thousands of transitions.
* **False confidence** counts a claimed completion rejected by an independent check. Also report valid but undelivered work.
* **Intervention** records any human repair, hint, choice of candidate, additional model or peek at a hidden result. Any of these prevents a fully autonomous pass.
* **Recovery** records a resumed job separately from a new attempt. A lost connection remains visible. Report unresolved runs and failed starts against the original denominator.
* **Repeatability** requires every fresh attempt on the same task to pass. Report the first-attempt score alongside this stricter score.

## Before the transfer test

Freeze the controller, prompts, model route policy, scoring rule and generator before drawing new cases. Keep names, task-specific algorithms, correct outputs and scoring functions outside the controller. Match the input files and generation settings between arms. Alternate which arm goes first. An optional team is a mode, not proof of actual delegation. Count workers only when there are receipts.

Exercise independent types of work. Include reconciliation across changing inputs, constraints with several valid answers, stateful programs, preserving already-correct files, and withholding a requested action when evidence is missing. Add a clarification after the first observation. Faulty submissions should include plausible answers that clear the visible checks. Verify at least one correct solution for each case. Withhold scores and reference solutions from every agent until the evaluation block is sealed.

Compare the previous native loop with the added checks. On a fresh repeat, start without prior messages, generated answers or run-specific memory. Do not copy solved examples into agent instructions. Keep a separate diagnostic table for development examples. A change after inspecting a held-out result requires a new transfer set.

## When to rely on a local workflow

Treat any remaining unsupported permission, absent input or failed independent test as unresolved. A safe stop is valuable and still counts as unfinished when a deliverable was required. A task whose actual instruction is to abstain can pass when independent checks confirm that decision and the absence of side effects.

A perfect small batch cannot establish universal reliability. Even 20 successes in 20 independent draws would give a one-sided 95% exact lower bound of about 86% under the same sampling distribution. Repeats, hand-built tasks and related templates are correlated. Never count them as independent projects to narrow that interval. None of the synthetic tasks can certify an unseen production environment.

## Two questions for a proposed check

1. **Did the task finish successfully?** Compare a full run with an assured review to a run that also proposes relations from the immutable brief. Freeze both attempts on all four tasks before grading. Count each task once in each arm. Keep failed attempts and empty plans.
2. **Could the proposed checks catch a plausible mistake?** After grading, replay the proposed relations against the known correct solution and the synthetic faulty programs. Count a detected fault only if the observation holds twice on the reference and conflicts twice on that faulty program. A timeout, missing value, conflict on the reference or disagreement between replays supplies no detection. Report faults detected at least once, counting duplicates once.

The [offline checker](../bench/relations/detect.cpp) reads the recorded plans. It does not repair them. Its correct and faulty programs never enter the solver or reviewer context. A good check might detect a fault the model never made. Conversely, an agent can deliver the correct result without proposing a useful check. Keep these numbers separate. See [the reproduction steps](quickstart.md#run-the-paired-input-study).
