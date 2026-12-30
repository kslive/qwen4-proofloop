# What the harness should prove

[Overview](../README.md) · [Design](design.md) · [Evaluation method](method.md) · [Results](../bench/RESULTS.md)

These are design influences and testable hypotheses. Results from other models or benchmarks are not measurements of Proofloop.

## Keep the job recoverable

[Anthropic's long-running agent experiments](https://www.anthropic.com/engineering/effective-harnesses-for-long-running-agents) use explicit handoffs between contexts. [OpenHands](https://docs.openhands.dev/sdk/guides/convo-persistence) records the current execution state and events. Proofloop keeps an authoritative SQLite journal for each context and binds every acknowledgement to the request that produced it. The recovery test kills the host while a proposal is frozen. A repeat inference for a committed child is a failure.

## Separate proposals from proof

[OpenAI's harness engineering account](https://openai.com/index/harness-engineering/) describes encoding rules in tools and making failures observable. [Anthropic's application harness](https://www.anthropic.com/engineering/harness-design-long-running-apps) separates generation from evaluation. Here a fresh Qwen4 context can challenge a patch, but only a host-owned checker can accept a delivered tree. Changing one file invalidates evidence about the previous revision.

[SWE-agent](https://arxiv.org/abs/2405.15793) studies the interface an agent uses to work. [Agentless](https://arxiv.org/abs/2407.01489) breaks repair into localization, change and validation. [Aider](https://aider.chat/docs/repomap.html) ranks code context using relationships between symbols. These motivate a controlled comparison between another full reread and a targeted diagnostic that identifies the smallest failing input and relevant change. The diagnostic must never expose an unannounced test.

## Test collaboration as an option

[Qwen Code](https://github.com/QwenLM/qwen-code/blob/main/docs/users/features/sub-agents.md) describes separate agent contexts and tool access. The [agent scaling study](https://arxiv.org/abs/2512.08296) motivates measuring coordination costs and error propagation across different task structures. Proofloop gives each file a single owner and makes the coordinator accountable for the final combined result. A comparison must record both the number of submitted assignments and the actual files they touched.

## Give routine computation to tools

[KEEL](https://arxiv.org/abs/2612.27703) explores typed execution and verification for a specific small-model data workload. Its improvements do not establish that the approach transfers to software maintenance. A separate experiment here asks whether local, deterministic transformations of allowed input files help on large, unfamiliar projects without giving the model task-specific tools or access to the evaluator.

## Stress the checker as well as the solver

[SWT-Bench](https://arxiv.org/abs/2406.12952) evaluates tests that distinguish a bug from its fix. [Mutation-guided evaluation](https://arxiv.org/abs/2604.01518) motivates checking whether a plausible faulty submission can escape a suite. For each new family, test an independently constructed correct outcome, deliberately damaged outputs and cases that pass the disclosed checks while violating the contract. Keep these calibration scores separate from live model statistics.

[WorkArena++](https://arxiv.org/abs/2407.05291) and [SkillHorizon](https://arxiv.org/abs/2610.14966) motivate composing dependent steps in changing environments. [τ-bench](https://arxiv.org/abs/2406.12045) highlights final state and reliability across repeated attempts. Report completed tasks over the original set, visible passes that failed the audit, first submissions and repeat success. A changed brief or a newly exposed problem becomes development evidence. Use fresh tasks for the next generalization claim.

## Decide what to keep

A candidate needs independent evaluation with the same model, tools and inputs as its baseline. [Pairing Matters](https://arxiv.org/abs/2610.32131) motivates checking interactions between a particular model and its harness. Inspect task-level wins, losses and ties before pooling rates. Keep failures and unfinished attempts visible. A clean run on one synthetic project is a capability demonstration.

## Testing completion and recovery

[Rethinking Verification in Agent Harnesses](https://arxiv.org/abs/2610.34577) compares instructions, reminders, final gates and separate critics. Its results motivate a comparison with an isolated review on local Qwen4. The published gains apply to other models and benchmarks.

[VeriHarness](https://veriharness.com/assets/paper.pdf) distinguishes resolving explicit disagreements from looking for errors in apparently unanimous results. Here the second question is whether every requirement has evidence in the exact files being submitted. Agreement between contexts alone cannot settle it.

[Anthropic's long-running application experiments](https://www.anthropic.com/research/harness-design-long-running-apps) describe restarting context and changing direction when iterations stop helping. The local experiment retains measured revisions so a new attempt can inspect regressions without inheriting the entire previous conversation. See the [evaluation rules](autonomy.md).

## Comparing behaviors without answer keys

[Spec-Driven PBT](https://arxiv.org/abs/2611.15920) motivates deriving properties from a specification before inspecting an implementation. [PBT-Bench](https://arxiv.org/abs/2605.15229) motivates checking the properties themselves against defective implementations. [MR-Coupler](https://arxiv.org/abs/2604.10126) studies relations between executions.

Proofloop's [independent comparisons](projects.md#independent-comparisons) use a separate context and a deliberately small vocabulary of matching or differing observations. The same mechanism supports executable inputs and read-only document queries. A hypothesis can fail, be irrelevant or yield no observable result. These are design influences. The papers' performance numbers do not transfer to local Qwen4.

## Following a change through a long input

[Zeller and Hildebrandt](https://www.st.cs.uni-saarland.de/publications/files/zeller-tse-2002.pdf) study reducing a failing input while retaining the failure. Our [trace](design.md#tracing-a-stateful-example) addresses a narrower question. A reviewer can see where two revisions start producing different outputs without a trusted oracle. It looks at intact prefixes, preserves the full example and makes no claim of minimality or correctness.

A separate issue concerned counting rows in temporary query results. The [SQLite authorizer](https://www.sqlite.org/c3ref/set_authorizer.html) can report a read without a named column. The [query tool](../src/query.cpp) recognizes a restricted set of declared common table expressions and excludes named [database objects](https://www.sqlite.org/c3ref/table_column_metadata.html) and registered modules before evaluating a read. The exception only applies to an empty column without a schema. Database metadata remains outside the query interface.

## What could close the gap to a stronger agent?

The target is reliable task completion with the original Qwen4 weights. [Claude Opus 5.5](https://www.anthropic.com/claude-opus-5-5) reports results on Terminal-Bench 4.0. The [Qwen4 model card](https://huggingface.co/Qwen/Qwen4-35B-A3B) cites Terminal-Bench 4.1. The [maintainers changed the graders](https://www.tbench.ai/news/terminal-bench-4-1). The local benchmark has different projects, tools and acceptance rules. Comparing these three percentages would give a misleading estimate of the gap. A claim of parity needs the same tasks, environment, independent scoring and retry rules.

### Four experiments worth separating

| Change | Evidence that motivates it | What would count as success here |
|:--|:--|:--|
| Vary one generation setting at a time | The [model card](https://huggingface.co/Qwen/Qwen4-35B-A3B) recommends `xhigh` for difficult work and nonzero temperature in thinking mode. [The original client](../src/q4.cpp) used greedy decoding. | Keep weights, tasks, verifier and endpoint fixed. Check request handling, then compare greedy and recommended sampling at the same effort. Test effort in a separate contrast. |
| Spend extra turns on a genuinely different decision | [Agentic coding at test time](https://arxiv.org/abs/2604.16529) describes comparing compact summaries of attempts. [A study of harness components](https://arxiv.org/abs/2609.20804) finds that planning and tool design interact with model capability. | When a patch repeats, show its contents and evidence once. Require an explicit decision before any edit. Measure accepted tasks, repeated transitions and lost passes. |
| Cross-check candidates by execution | [CodeMonkeys](https://arxiv.org/abs/2501.14723) combines generated tests and selection. [TEX](https://arxiv.org/abs/2610.27290) shares execution outcomes across candidates. [The verification trap](https://arxiv.org/abs/2610.05170) explains how several contexts can inherit the same false premise. | Derive the expected outcome without showing the author’s proposal. Run the same check against competing solutions. Measure false complaints on valid alternatives and misses on independent defects. Preserve the final audit. |
| Test the value of context recovery | [Matched context experiments](https://arxiv.org/abs/2608.26218) find larger effects under tight windows. [A component study](https://arxiv.org/abs/2609.32459) reports that generic delegation and compression can hurt on some tasks. | Force a real interruption and replay the pending action. Keep the latest request, artifact identity and unresolved obligations intact. Report stale checks, lost work and accidental repeats. |

The cited effects come from different tasks and models. No improvement is transferable by assumption. In particular, [training a harness adapter](https://huggingface.co/blog/qwen4-harness-adapters) changes the effective model. These experiments keep the model weights fixed. No remote model writes, reviews or scores a solution.

The [client options](quickstart.md#keep-the-model-fixed-and-vary-generation) request the model card's thinking or non-thinking settings. The client uses the [llama.cpp server](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md) spelling `repeat_penalty`. Transport tests check the request fields. Only a separate, matched trial can tell whether a configuration improves task completion.

### Measure reliable delivery

Following [Anthropic's evaluation guide](https://www.anthropic.com/research/demystifying-evals-for-ai-agents), distinguish at least one successful attempt from success on every attempt. Keep the first attempt, every repeat, disagreements and any help from a human visible. A replay after diagnosing an error measures recoverability. Only a fresh run on an unseen task measures transfer. Count a failed attempt even if another attempt later solves the same problem.

A solo controller can run separate contexts serially. If subagents are available, report actual calls, the evidence they produced and any regressions. Use the same tasks and permissions for the solo comparison. Do not treat available parallelism or context length as a quality result.

## Harness Hub snapshot

[Compare the results](../bench/COMPARISONS.md#public-harness-results) · [Aggregated counts](../bench/harnesses.json)

The external benchmark uses [Harness Hub's published scoring rules](https://huggingface.co/spaces/harness-hub/harness-leaderboard/blob/main/README.md). The source is release 0.1.25, snapshot 20261229T073602Z. The release includes an [index](https://huggingface.co/buckets/harness-hub/harness-leaderboard/resolve/releases/v0.1.25/20261229T073602Z/index.json) and a [compressed attempt table](https://huggingface.co/buckets/harness-hub/harness-leaderboard/resolve/releases/v0.1.25/20261229T073602Z/trials.csv.gz). Both SHA-256 digests are recorded in the aggregate file.

1. Select the Qwen4 35B A3B FP8 model with high effort. Keep scored attempts from the same provider. Count infrastructure exclusions separately.
2. Within each harness and benchmark, group by task and verify one scored record for each attempt number from one through three. Require identical task sets across harnesses.
3. Count tasks with zero, one, two or three successes in that order. Multiply each count by its number of successes and divide the sum by the number of scored attempts. The last count divided by the number of tasks gives the all-three rate.
4. Sum agent seconds over scored attempts, round the total to milliseconds and divide by the attempt count for the mean. Check the counts against the published index before rendering.

The repository carries aggregate counts only. The native renderer checks the fixed input digest, histograms, sample sizes and figures offline. Downloading the release is only necessary to recalculate the aggregates. Proofloop did not take part in this public comparison.
