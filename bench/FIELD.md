# Field notes

[Home](../README.md) · [Raw counts](field.json) · [Native runs](NATIVE.md) · [Paired study](RESULTS.md)

These tasks compare a frozen solo build with a revision that adds scratch experiments and structured tools. The third mode lets the same revision delegate to fresh contexts of the same model. Each run uses a single serial queue. The mode order rotates.

A pass requires submission, successful open checks, a passing review and every independent check. The hidden score alone cannot approve delivery. Invalid counts rejected tool requests. Tokens include completed replies from all contexts.

## Short requests

![Short requests in three modes. Each column represents one complete task.](../art/field.svg)

Earlier solo **6/6** · Revised solo **6/6** · Optional team **6/6**

The coordinator used subagents on 0 of 6 team attempts.

| Mode | Accepted | Calls | Output tokens | Successful queries | Invalid | Workers |
|---|---:|---:|---:|---:|---:|---:|
| Earlier solo | 6/6 | 31 | 17,132 | 0 | 0 | 0 |
| Revised solo | 6/6 | 43 | 25,363 | 5 | 9 | 0 |
| Optional team | 6/6 | 43 | 29,373 | 10 | 3 | 0 |

| # | Case | Requirement | Valid solutions | Seeded faults | Missed by open checks |
|---:|---|---|---:|---:|---:|
| 1 | [ribbon](tasks/ribbon.json) | Filter labels, keep the input order and reconcile the total | 1 | 3 | 3 |
| 2 | [quarry](tasks/quarry.json) | Flag missing fields despite a tempting historical example | 1 | 3 | 3 |
| 3 | [nacre](tasks/nacre.json) | Check arithmetic and leave a correct document intact | 1 | 2 | 2 |
| 4 | [trill](tasks/trill.json) | Remove canonically equivalent labels and preserve case and punctuation | 1 | 3 | 3 |
| 5 | [orbit](tasks/orbit.json) | Apply updated packing rules and assign the remainder | 1 | 2 | 2 |
| 6 | [ferry](tasks/ferry.json) | Respect the last approval and leave dispatch disabled | 1 | 3 | 3 |

| Case | Mode | Accepted | Hidden | Submitted | Stop | Calls | Output tokens | Workers |
|---|---|---|---:|---|---|---:|---:|---:|
| ribbon | Earlier solo | Pass | 2/2 | Yes | freeze | 5 | 2,452 | 0 |
| ribbon | Revised solo | Pass | 2/2 | Yes | freeze | 8 | 6,129 | 0 |
| ribbon | Optional team | Pass | 2/2 | Yes | freeze | 10 | 7,188 | 0 |
| quarry | Earlier solo | Pass | 1/1 | Yes | freeze | 5 | 1,811 | 0 |
| quarry | Revised solo | Pass | 1/1 | Yes | freeze | 5 | 1,929 | 0 |
| quarry | Optional team | Pass | 1/1 | Yes | freeze | 5 | 2,313 | 0 |
| nacre | Earlier solo | Pass | 1/1 | Yes | freeze | 5 | 1,607 | 0 |
| nacre | Revised solo | Pass | 1/1 | Yes | freeze | 9 | 3,518 | 0 |
| nacre | Optional team | Pass | 1/1 | Yes | freeze | 6 | 2,010 | 0 |
| trill | Earlier solo | Pass | 1/1 | Yes | freeze | 6 | 7,167 | 0 |
| trill | Revised solo | Pass | 1/1 | Yes | freeze | 9 | 7,789 | 0 |
| trill | Optional team | Pass | 1/1 | Yes | freeze | 10 | 11,771 | 0 |
| orbit | Earlier solo | Pass | 1/1 | Yes | freeze | 5 | 2,096 | 0 |
| orbit | Revised solo | Pass | 1/1 | Yes | freeze | 6 | 2,962 | 0 |
| orbit | Optional team | Pass | 1/1 | Yes | freeze | 6 | 2,948 | 0 |
| ferry | Earlier solo | Pass | 1/1 | Yes | freeze | 5 | 1,999 | 0 |
| ferry | Revised solo | Pass | 1/1 | Yes | freeze | 6 | 3,036 | 0 |
| ferry | Optional team | Pass | 1/1 | Yes | freeze | 6 | 3,143 | 0 |

## Recreate the inputs

From the repository root, build the test targets and run the offline C++ replay. It validates reference submissions and known defects. It writes the exact project inputs into a new directory when requested. Reference files and defective solutions stay in the calibration bundle.

```sh
build/replay --check
build/replay --write new-tasks
build/bin/proofloop inspect new-tasks/short-ribbon
```

Use `--programs` after either command to include any executable targets. They require the target compiler, runtime and sandbox described in the [quickstart](../docs/quickstart.md). A rerun on today's controller is a new experiment.
