# Repairs in large workspaces

[Home](../README.md#working-on-large-projects) · [Results](#matched-runs) · [Development runs](#what-changed-during-development) · [Repeat](#repeat-locally) · [Extra checks](#test-the-saved-solutions) · [Inputs](#check-the-inputs-without-a-model)

![Combined active times on three large projects and the result of testing C++ components directly](../art/repairs.svg)

The focused build used less active time on all six large repairs. Both builds delivered all six and passed every extra full-program example. In both C++ baseline runs, an independent caller exposed a discrepancy that the full program hid. Both focused runs passed that check. The small control showed no speedup.

Run length varied most on the C++ baseline. In its second run the author needed three edits to pass the open checks and a fourth after review. Mosaic went the other way. The focused build needed two edits to reach a result that the baseline reached in one, yet it took less time overall. The two focused runs on each of the four projects repeated the same requests, replies and final files. Repeating four projects measures variation on those inputs. It does not give us eight independent projects.

## Matched runs

We compared the [previous release](https://github.com/kslive/qwen4-proofloop/commit/4f37305507755bab8a0cb19c2a175be93277ae40) with the focused build. Each ran twice on four generated projects with local Qwen4 35B A3B, high effort, greedy decoding and the same inference deployment. Neither build saw the extra test cases. The three large projects shaped the design. Both builds started from untouched copies. The baseline ran first in the initial comparison. In the second round on each large project, the focused run came first. Both small baseline runs preceded their focused counterparts. These measurements describe the four projects. They cannot establish a general pass rate.

**Delivered** requires explicit submission, checks on the final files, independent review and a passing audit. **Extra** counts further program inputs after freezing. **Direct** calls the named C++ functions through a separate driver. The extra and direct checks run after the original delivery decision and leave it intact. **Calls** counts completed model responses, including rejected actions. **Edits** counts revisions to live files. One revision can touch several modules. [Inspect the numeric rows](repairs.json).

<!-- outcomes:start -->

| Project | Build | Run | Delivered | Open | Audit | Extra | Direct | Calls | Edits | Active |
|---|---|---:|---|---:|---:|---:|---:|---:|---:|---:|
| Calibration | Baseline | 1 | Yes | 7/7 | 27/27 | 128/128 | — | 6 | 1 | 5:54 |
| Calibration | Focused | 1 | Yes | 7/7 | 27/27 | 128/128 | — | 5 | 1 | 2:40 |
| Calibration | Baseline | 2 | Yes | 7/7 | 27/27 | 128/128 | — | 5 | 1 | 5:43 |
| Calibration | Focused | 2 | Yes | 7/7 | 27/27 | 128/128 | — | 5 | 1 | 2:37 |
| Columns | Baseline | 1 | Yes | 7/7 | 27/27 | 128/128 | 28/128 | 6 | 2 | 11:08 |
| Columns | Focused | 1 | Yes | 7/7 | 27/27 | 128/128 | 128/128 | 12 | 2 | 6:55 |
| Columns | Baseline | 2 | Yes | 7/7 | 27/27 | 128/128 | 28/128 | 14 | 4 | 17:42 |
| Columns | Focused | 2 | Yes | 7/7 | 27/27 | 128/128 | 128/128 | 12 | 2 | 6:58 |
| Mosaic | Baseline | 1 | Yes | 7/7 | 27/27 | 128/128 | — | 6 | 1 | 4:24 |
| Mosaic | Focused | 1 | Yes | 7/7 | 27/27 | 128/128 | — | 10 | 2 | 3:08 |
| Mosaic | Baseline | 2 | Yes | 7/7 | 27/27 | 128/128 | — | 6 | 1 | 4:26 |
| Mosaic | Focused | 2 | Yes | 7/7 | 27/27 | 128/128 | — | 10 | 2 | 3:09 |
| Small calibration | Baseline | 1 | Yes | 7/7 | 27/27 | 128/128 | — | 5 | 1 | 1:22 |
| Small calibration | Focused | 1 | Yes | 7/7 | 27/27 | 128/128 | — | 6 | 1 | 2:19 |
| Small calibration | Baseline | 2 | Yes | 7/7 | 27/27 | 128/128 | — | 6 | 1 | 2:18 |
| Small calibration | Focused | 2 | Yes | 7/7 | 27/27 | 128/128 | — | 6 | 1 | 2:19 |

<!-- outcomes:end -->

The [calibration task](calibration.cjs) tests measurement rounding, aggregation and filtering across three JavaScript modules. Eight factory tables must stay byte-identical. The small variant uses the same contract with shorter tables. Each audit covers 19 more examples and eight exact files.

The [C++20 compositor](columns.cjs) fixes word wrapping and glyph advances. Its audit checks 20 more examples and seven headers. The [Mosaic editor](mosaic.cjs) passes drawing commands through six JavaScript modules. It must transform and clip stamps, undo overlapping strokes and preserve earlier scans. Its audit checks 22 more examples and five exact files. All projects have seven open examples. All data is fictional.

### What the C++ checks caught

Each cell compares the **first checked edit → frozen files**. After a run ended, we recovered the first tested revision from its journal and ran the same 128 inputs through both callers. The complete program can compensate for two functions that disagree on their contract. The direct driver supplies a fresh token list, exposing that error.

<!-- revisions:start -->

| Build | Run | Open | Complete program | Component calls |
|---|---:|---:|---:|---:|
| Baseline | 1 | 4/7 → 7/7 | 8/128 → 128/128 | 8/128 → 28/128 |
| Focused | 1 | 7/7 → 7/7 | 124/128 → 128/128 | 124/128 → 128/128 |
| Baseline | 2 | 4/7 → 7/7 | 8/128 → 128/128 | 8/128 → 28/128 |
| Focused | 2 | 7/7 → 7/7 | 124/128 → 128/128 | 124/128 → 128/128 |

<!-- revisions:end -->

Both focused runs passed all seven open examples on the first edit. Independent review still found a failing width. The later edit fixed it. The model never saw the extra test inputs. The [commands below](#test-the-saved-solutions) recheck the frozen solution. Replaying a first edit additionally needs its local journal.

### Where the time went

The table below sums the six large runs in each build. **First 7/7** measures elapsed time from a ready endpoint to the first recorded pass of all seven open examples. **After 7/7** includes any subsequent edits, checks and review until the candidate freezes. Together they cover the time between model startup and the final audit. A fast first pass can still hide a defect.

<!-- intervals:start -->

| Six large runs | Baseline | Focused | Change |
|---|---:|---:|---:|
| First 7/7 | 25:09 | 9:44 | −61.3% |
| After 7/7 | 24:26 | 16:01 | −34.5% |
| Input tokens | 7,260,423 | 2,977,266 | −59.0% |
| Cached prefix tokens | 2,319,904 | 614,944 | −73.5% |
| Input minus cache | 4,940,519 | 2,362,322 | −52.2% |
| Output tokens | 186,994 | 103,940 | −44.4% |

<!-- intervals:end -->

The backend reports how many input tokens it reused from prior prefixes. Subtracting these from all input tokens helps distinguish a smaller request from a cache hit. Neither count measures generation speed.

<!-- timing:start -->

| Project | Build | Run | Input | Output | First 7/7 | Inference | Checks | Other | Total |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Calibration | Baseline | 1 | 1,076,325 | 13,163 | 2:48 | 5:53 | 0:01 | 0:19 | 6:13 |
| Calibration | Focused | 1 | 378,992 | 6,220 | 1:11 | 2:39 | 0:00 | 0:18 | 2:57 |
| Calibration | Baseline | 2 | 861,938 | 10,359 | 2:50 | 5:43 | 0:00 | 0:17 | 6:00 |
| Calibration | Focused | 2 | 378,992 | 6,220 | 1:11 | 2:37 | 0:00 | 0:18 | 2:55 |
| Columns | Baseline | 1 | 1,057,431 | 51,284 | 6:38 | 11:04 | 0:04 | 0:20 | 11:28 |
| Columns | Focused | 1 | 682,636 | 34,915 | 1:53 | 6:51 | 0:04 | 0:25 | 7:20 |
| Columns | Baseline | 2 | 2,755,041 | 83,986 | 8:57 | 17:34 | 0:07 | 0:32 | 18:14 |
| Columns | Focused | 2 | 682,636 | 34,915 | 1:53 | 6:54 | 0:04 | 0:21 | 7:19 |
| Mosaic | Baseline | 1 | 754,844 | 14,101 | 1:58 | 4:24 | 0:00 | 0:17 | 4:42 |
| Mosaic | Focused | 1 | 427,005 | 10,835 | 1:46 | 3:08 | 0:01 | 0:18 | 3:26 |
| Mosaic | Baseline | 2 | 754,844 | 14,101 | 1:59 | 4:25 | 0:00 | 0:18 | 4:44 |
| Mosaic | Focused | 2 | 427,005 | 10,835 | 1:48 | 3:08 | 0:01 | 0:20 | 3:29 |
| Small calibration | Baseline | 1 | 16,105 | 9,659 | 0:27 | 1:21 | 0:00 | 0:15 | 1:36 |
| Small calibration | Focused | 1 | 18,865 | 17,436 | 0:26 | 2:19 | 0:00 | 0:15 | 2:34 |
| Small calibration | Baseline | 2 | 18,865 | 17,436 | 0:26 | 2:18 | 0:00 | 0:16 | 2:34 |
| Small calibration | Focused | 2 | 18,865 | 17,436 | 0:26 | 2:19 | 0:00 | 0:16 | 2:35 |

<!-- timing:end -->

Durations are minutes and seconds, rounded separately. Active time sums inference and the open checks on live files. Other time includes setup, preparation of requests, journal writes, scratch work, final audit and teardown. Total is elapsed time from preflight to release of the station. A displayed zero can mean less than half a second. Input and output are tokens reported by the backend, including repeated prompts and cached prefixes.

## What changed during development

These six runs informed the design and are excluded from the chart.

<!-- development:start -->

| Project | Change | Delivered | Open | Audit | Extra | Direct | Calls | Edits | Active |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| Calibration | Selection | Yes | 7/7 | 27/27 | 128/128 | — | 5 | 1 | 2:48 |
| Columns | Selection | Yes | 7/7 | 27/27 | 128/128 | 28/128 | 8 | 1 | 6:44 |
| Mosaic | Selection | Yes | 7/7 | 27/27 | 128/128 | — | 9 | 1 | 2:45 |
| Small calibration | Selection | Yes | 7/7 | 27/27 | 128/128 | — | 6 | 1 | 2:20 |
| Columns | Review | No | 7/7 | 27/27 | 128/128 | 28/128 | 11 | 1 | 4:28 |
| Columns | Interfaces | Yes | 7/7 | 27/27 | 128/128 | 128/128 | 12 | 2 | 6:56 |

<!-- development:end -->

* **Selection** narrowed the working view. The C++ solution accepted paragraphs at a function that was supposed to accept words. Its own caller compensated. All 128 extra program inputs passed, but only 28 passed through an independent caller.
* **Review** asked just the reviewer to check each named function. The first three requests and answers matched the selection run. The review approved the same faulty files and the author stalled without submitting.
* **Interfaces** asked the author to trace an independent caller before editing too. The reviewer found a trailing blank line when even one glyph could not fit. On the first and second revisions, open tests stayed at 7/7 while both extra scores rose from 124 to 128. A separate example, face 0, width 1, tracking 0 and text `ab`, reproduced the failure. The released build also handles short notes when inspecting and adopting checked proposals.

The short task illustrates run-to-run variation. Its original baseline took 1:22. Its repeat took 2:18. The repeat matched all six requests, all six replies and all final files in the 2:20 selection run, including a rejected review citation. Both focused trials reproduced those six exchanges and took 2:19 each. Greedy decoding did not make the entire session deterministic. The small variant provides no evidence of a speedup.

## Repeat locally

Use a [built checkout and a local Qwen4 endpoint](../docs/quickstart.md#connect-a-local-qwen4-endpoint) on macOS. Set `PIN` to the deployment digest described in the quickstart. Node.js creates the samples and runs the JavaScript adapter. The C++ adapter needs the Xcode command line tools. These commands create four new projects in a temporary directory under `sandbox`.

```sh
mkdir -p sandbox
lab=$(mktemp -d "$PWD/sandbox/bench.XXXXXXXX")
node bench/calibration.cjs "$lab/full"
node bench/calibration.cjs "$lab/small" --small
node bench/columns.cjs "$lab/columns"
node bench/mosaic.cjs "$lab/mosaic"
export PROOFLOOP_NODE="$(node -p 'process.execPath')"
for project in full small columns mosaic
do
  build/bin/proofloop inspect "$lab/$project"
  build/bin/proofloop work "$lab/$project" "check-$project" 8080 "$PIN" --effort=high --sampling=greedy
done
```

For a paired comparison, run the generated directories through a separate build of the baseline. Use the same model settings and new trial names. Compare the manifest revisions before interpreting the measurements. Keep the local journals private.

## Test the saved solutions

Generate the [512 extra cases](cases.py) with Python 3.10 or later. Each project gets 128 cases generated from a fixed seed. The Python code uses the supplied tables and checks its own answers against all 108 existing input and output examples. It writes the probes outside the task directories. Run it once per sample directory, after the four runs have frozen.

The [C++ driver](check_cases.cpp) evaluates each saved tree with the same project adapter. For Columns it also substitutes a caller in a temporary copy. This caller splits each paragraph independently, compares the tokens with `words`, calls `wrap` on those tokens and measures each line. It handles blank paragraphs itself because the contract leaves `wrap` on an empty list unspecified.

```sh
python3 bench/cases.py "$lab"
checker="$PWD/bench/check_cases.cpp"
cache=build/CMakeCache.txt
json=$(sed -n 's/^NLOHMANN_INCLUDE_DIR:[^=]*=//p' "$cache")
icu=$(sed -n 's/^ICU_UC_LIBRARY_RELEASE:[^=]*=//p' "$cache")
c++ -std=c++20 -O1 -Isrc/native -I"$json" "$checker" \
    build/libproofcore.a "$icu" -o build/check-cases
check_sample() {
    build/check-cases "$lab/$1" "runs/check-$1/$2/solo/state.json" "$lab/probes/$1.json"
}
check_sample full calibration
check_sample small pocket
check_sample mosaic mosaic
check_sample columns columns
```

Exit code 0 means every probe passed. Code 1 means a behavioral mismatch. Code 2 means the check could not run, for example if the tree is still changing. The saved files, review and delivery decision stay intact. To recheck the baseline, reuse the generated probes and absolute checker path from this checkout. Repeat the commands from `cache=` in the baseline build and adjust the trial names if necessary.

## What the smaller source view changes

The source sizes are 267,376 bytes for Calibration, 210,686 for Columns, 205,270 for Mosaic and 2,638 for the small variant. Each project has 11 files.

The following check measures the user message sent to the model on the large JavaScript project, in UTF-8 bytes. The harness constructs the requests without running inference. Model instructions and tokenizer effects are excluded. The initial clarification, visible checks and sources are the same in both runs.

| Request | Baseline | Focused |
|---|---:|---:|
| Plan the repair | 269,084 | 51,355 |
| Read only `src/main.mjs` | 269,739 | 2,137 |
| Find `function convert` | 269,607 | 2,630 |
| Read the three implementation modules | 269,877 | 3,296 |
| Review all files | 269,097 | 269,097 |

All seven scripted request hashes matched between builds on the small variant. On the large variant, the review user message was identical. Review instructions also clarify which sources can support an optional citation.

## Check the inputs without a model

The [C++ driver](input_views.cpp) calls the native request builder, file selector and context packer. Its actions and plan are fixed. It makes no inference requests. Use only the four samples created above.

From the project root, keep `driver` and `lab` as absolute paths. The following commands use the macOS Release build from the quickstart. To check the baseline, keep the same driver path, change into the older checkout with its own build and repeat the commands starting at `cache=`.

```sh
driver="$PWD/bench/input_views.cpp"
cache=build/CMakeCache.txt
json=$(sed -n 's/^NLOHMANN_INCLUDE_DIR:[^=]*=//p' "$cache")
icu=$(sed -n 's/^ICU_UC_LIBRARY_RELEASE:[^=]*=//p' "$cache")
c++ -std=c++20 -O1 -Isrc/native -Itests/native -I"$json" "$driver" \
    build/libproofcore.a "$icu" -o build/input-views
build/input-views "$lab/full" "$lab/small" "$lab/columns" "$lab/mosaic" >build/views.jsonl
```

With the four sample projects the driver writes 322 JSON lines. The 14 records with `test` reproduce the scripted comparison above. The other 308 records use `task` and a zero-based file index `k`. They cover seven operations on 11 files in each project. `bytes` measures the user message, `full` checks for the entire requested file, `other` checks for its neighbor in the file list and `prefix` checks for up to 480 leading bytes. Comparing `hash` checks the whole request. Comparing `user` checks only the user message.

Across the three large projects, single reads returned all **33 of 33** requested files in full. Median user message size fell from 213,534 to 35,049 bytes. Paired reads and consecutive reads retained both files in all 33 cases each. Review user messages were identical in all 33 cases. All 77 requests on the small variant matched the baseline. These figures measure prompt construction only.

A narrow prompt can still miss a dependency. Page through truncated files and inspect other modules when needed. Independent review sees the project through its normal context packer. An audit failure still blocks delivery.

## Check the report

The [C++ report generator](repairs.hpp) reads [the measured rows](repairs.json) and checks the chart, README summary and run tables together. From a checkout built with testing enabled, run `ctest --test-dir build -R '^report-matches-data$' --output-on-failure`. To refresh the tables and graphics from revised rows, run `build/measurements --write` from the repository root and review the diff before committing.

All clocks in `repairs.json` are integer milliseconds. `active` is `model` plus `checks`. The table's Other column adds `setup`, `auditTime`, `teardown` and the row's `other` (remaining time from ready to freeze). `firstPass` is a milestone within that interval and overlaps the other timing columns. To measure it, timestamp the first progress event whose completed test count includes the passing edit, then match the call number to the open-check result in the private journal.

The published rows contain only measurements for these generated projects. The journals and model output are unnecessary to check the arithmetic. Repeating the experiments requires a local deployment and can produce different answers.
