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
