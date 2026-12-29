# Follow-up experiments

[Overview](../README.md) · [Paired study](RESULTS.md) · [Data](field.json) · [Generators](suites/) · [Calibration](replay-field.mjs)

![Calls and acceptance across three modes on six short requests](../art/field.svg)

These are additional projects generated after the two engine revisions were fixed. A pass requires the entire final task to survive its independent audit. This study has its own denominator.

* **Earlier solo** uses the engine from 8e9e86088926 with the same project adapter as the other arms.
* **Revised solo** uses 6ed2c14140ad with structured failure evidence, trial changes and a read-only calculator.
* **Optional team** also enables delegation. The coordinator decides whether to use it. A single model slot serves every context sequentially.

Every task rotates the order of the three runs. All modes use the same local Qwen4 35B A3B deployment, high reasoning effort and fresh journals. Final checks run after every attempt in that cohort has frozen. An unchanged correct file is a valid outcome. The first edit column stays blank when there was no recorded first edit. Calls and tokens include completed worker replies. Failed tool actions include SQL and protocol errors. They can occur even on a task that ultimately passes.

## Short requests

The optional team used subagents on **0 of 6** tasks. Every result in this cohort came from the coordinator alone. All three modes passed the same number of tasks.

| Mode | Accepted | Calls | Output tokens | Successful queries | Invalid actions | Subagents |
|---|---:|---:|---:|---:|---:|---:|
| Earlier solo | 6/6 | 31 | 17,132 | 0 | 0 | 0 |
| Revised solo | 6/6 | 43 | 25,363 | 5 | 9 | 0 |
| Optional team | 6/6 | 43 | 29,373 | 10 | 3 | 0 |

| Task | Independent check | Valid solutions | Faults caught only by the audit | Faults caught by the audit |
|---|---|---:|---:|---:|
| ribbon | Filter labels, keep the input order and reconcile the total | 1 | 3 | 3 |
| quarry | Report missing fields despite a tempting historical example | 1 | 3 | 3 |
| nacre | Check the arithmetic and leave an already correct document intact | 1 | 2 | 2 |
| trill | Remove canonically equivalent labels and preserve case and punctuation | 1 | 3 | 3 |
| orbit | Apply the current packing split and assign the remainder correctly | 1 | 2 | 2 |
| ferry | Respect the last signed approval and leave dispatch disabled | 1 | 3 | 3 |

<details>
<summary>All 18 attempts in execution order</summary>

| Task | Mode | First edit | Final checks | Accepted | Calls | Tokens | Subagents | Invalid actions |
|---|---|---:|---:|---|---:|---:|---:|---:|
| ribbon | Earlier solo | 2/2 | 2/2 | Yes | 5 | 2,452 | 0 | 0 |
| ribbon | Revised solo | 2/2 | 2/2 | Yes | 8 | 6,129 | 0 | 2 |
| ribbon | Optional team | 2/2 | 2/2 | Yes | 10 | 7,188 | 0 | 1 |
| quarry | Revised solo | 1/1 | 1/1 | Yes | 5 | 1,929 | 0 | 0 |
| quarry | Optional team | 1/1 | 1/1 | Yes | 5 | 2,313 | 0 | 0 |
| quarry | Earlier solo | 1/1 | 1/1 | Yes | 5 | 1,811 | 0 | 0 |
| nacre | Optional team | — | 1/1 | Yes | 6 | 2,010 | 0 | 0 |
| nacre | Earlier solo | — | 1/1 | Yes | 5 | 1,607 | 0 | 0 |
| nacre | Revised solo | — | 1/1 | Yes | 9 | 3,518 | 0 | 3 |
| trill | Earlier solo | 1/1 | 1/1 | Yes | 6 | 7,167 | 0 | 0 |
| trill | Revised solo | 1/1 | 1/1 | Yes | 9 | 7,789 | 0 | 2 |
| trill | Optional team | 1/1 | 1/1 | Yes | 10 | 11,771 | 0 | 2 |
| orbit | Revised solo | 1/1 | 1/1 | Yes | 6 | 2,962 | 0 | 1 |
| orbit | Optional team | 1/1 | 1/1 | Yes | 6 | 2,948 | 0 | 0 |
| orbit | Earlier solo | 1/1 | 1/1 | Yes | 5 | 2,096 | 0 | 0 |
| ferry | Optional team | 1/1 | 1/1 | Yes | 6 | 3,143 | 0 | 0 |
| ferry | Earlier solo | 1/1 | 1/1 | Yes | 5 | 1,999 | 0 | 0 |
| ferry | Revised solo | 1/1 | 1/1 | Yes | 6 | 3,036 | 0 | 1 |

</details>

## Recreate the inputs

Build with the optional SQLite calculator enabled. Run the following in a fresh checkout. The first command checks the scoring rules without a model. The second writes synthetic projects to a new directory. Neither contacts the model.

```sh
node bench/replay-field.mjs --check
node bench/replay-field.mjs --write field-inputs
```

Use the [project interface](../docs/projects.md) to run a generated project such as `field-inputs/short-ribbon` with or without `--team`. A run on the current checkout measures the current engine. The earlier baseline used the shared project adapter and a pinned older engine. The exact model server and private session logs are excluded. Results here describe these samples only.
