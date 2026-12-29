# Run Proofloop

[Overview](../README.md) · [Bring a project](projects.md) · [Task protocol](design.md) · [Method](method.md) · [Independent checks](autonomy.md)

## Build

Use a POSIX host, CMake 3.20 or newer, a C++20 compiler and development headers for nlohmann/json, json-c, ICU (uc), SQLite, libcurl and optionally libpng. Non-Apple hosts also need OpenSSL Crypto. On macOS, install the Command Line Tools first. The published test run used macOS. Linux support for the native core is unverified.

```sh
# macOS with Homebrew
brew install cmake nlohmann-json json-c icu4c sqlite curl libpng
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build/bin/proofloop demo
build/bin/proofloop list
```

`-DPROOFLOOP_PIXELS=OFF` skips the optional libpng program and its frame test. `-DPROOFLOOP_ASM=OFF` uses the portable byte comparison. The executable finds sibling tools in its own directory. Run it from the source root. The demo plays a fixed tape through the real loop, rejects the first completion claim and cleans up its temporary directory. The CLI test uses a mock server on loopback. Neither is counted as a model trial.

### Optional file calculations

The build detects SQLite 3.38 or newer with JSON support and the hard heap guard. The optional `proofquery` tool uses this library. If the system SDK omits the guard, select an upstream SQLite installation in a fresh build directory. Use `-DPROOFLOOP_QUERY=ON` to require this feature. Use `-DPROOFLOOP_QUERY=OFF` for a smaller build. Exact artifact checks work in either configuration.

```sh
cmake -S . -B build-query -DSQLite3_ROOT="$(brew --prefix sqlite)" -DPROOFLOOP_QUERY=ON
cmake --build build-query --parallel
build-query/bin/proofloop inspect examples/dawn
```

On macOS, the guided author can also use [isolated C++ calculations](projects.md#isolated-c-calculations). To disable this tool, configure with `-DPROOFLOOP_COMPUTE=OFF`. A single-header installation of nlohmann/json adds an optional `"json.hpp"` include to the calculation sandbox. With a split-header installation, calculations can use standard C++ headers.

[Use a project directory](projects.md) for a new task. The source directory stays unchanged. Each trial gets a separate folder for its working state and verified delivery.

## Connect a local Qwen4 endpoint

Use a private, trusted server that already runs standard Qwen4 35B A3B with a 1,048,576-token context. Serve one alias named `qwen4-local`. The public CLI has no fallback provider and will not select or download a model.

| Endpoint | Required behavior |
|---|---|
| `GET /v1/models` | The only model ID is `qwen4-local`. |
| `POST /v1/chat/completions` | OpenAI-style SSE with model ID, delta text, finish reason, usage and a terminal `[DONE]`. Supports Qwen thinking flags. |
| `POST /tokenize` | Accept `{"content":"…"}` and return an array in `tokens`. Used for larger contexts. |
| `GET /props` | Optional. A positive integer in `total_slots` enables overlapping work on one endpoint. Otherwise the queue is serial. |
| `GET /metrics` | Optional llama.cpp-style prompt counters for diagnostics. |

Use an operator-selected loopback port or a private Unix socket named `/tmp/q4-XXXXXX/model.sock`. Replace the six Xs with the actual alphanumeric suffix of a new owner-only directory. The C++ client validates socket ownership, refuses redirects and ignores proxy variables. Loopback requests go directly from the native client to `127.0.0.1`.

Verify the weights and serving configuration outside the CLI. Supply a SHA-256 digest of a local deployment manifest that pins the weights, draft model, tokenizer and server configuration. The CLI checks that this operator-provided value stays the same across runs. An HTTP alias alone cannot attest to model identity.

```sh
# Use a private manifest that you have already verified. Keep it outside the repository.
PIN=$(shasum -a 256 "$DEPLOYMENT_MANIFEST" | awk '{print $1}')
build/bin/proofloop solve folio independent 8080 "$PIN"
build/bin/proofloop solve folio team 8080 "$PIN" --team
build/bin/proofloop status folio team
```

A standalone `solve` freezes its project and immediately applies the external audit. Read the final `accepted` and `reason` fields. An orderly process exit can also mean a rejected candidate. With `--team`, a model can request any number of disjoint assignments. Add `--jobs=1` to serialize execution even on a server with several slots. The coordinator uses the same server and waits for proposals before resuming. See [subagent isolation](delegation.md).

For a complete task starting from a manifest, use `work` instead of `solve`. Append `--assure` after the team options to request a separate coverage review plus a fresh strategy after a stall. A successful single run exports the checked files. The final JSON records the decision. An orderly refusal to deliver a standalone result exits with code 3. The [brief-only path](brief.md) requires independent verification before delivery.

```sh
build/bin/proofloop inspect examples/buoys
build/bin/proofloop work examples/buoys verified 8080 "$PIN" --team --jobs=1 --assure
build/bin/proofloop progress examples/buoys verified
```

### Keep the model fixed and vary generation

The standalone `work`, `solve` and `brief` commands accept two optional flags at the end of the command. Use a fresh run name for each comparison. The defaults are `--effort=high --sampling=greedy`. Delegates inherit the coordinator's settings. When a reply stops early, a format recovery request can temporarily turn thinking off. The request log records the effective effort for that call. Resume a run with the original options.

```sh
build/bin/proofloop work examples/buoys sampled 8080 "$PIN" --assure --sampling=qwen
build/bin/proofloop work examples/buoys deeper 8080 "$PIN" --assure --sampling=qwen --effort=xhigh
```

| Request | Temperature | Top p | Top k | Min p | Presence penalty | Repeat penalty |
|:--|--:|--:|--:|--:|--:|--:|
| Greedy | 0 | 1 | Server | Server | Server | Server |
| Qwen with low, high or xhigh effort | 1 | 0.95 | 20 | 0 | 0 | 1 |
| Qwen with effort off | 0.7 | 0.8 | 20 | 0 | 1.5 | 1 |

Confirm the effective settings on your server before attributing a change to sampling or effort. These values describe the request. A backend can ignore unsupported options. The locked comparisons below reject these flags to protect the original controls. See the [experiment design](research.md#what-could-close-the-gap-to-a-stronger-agent).

### Compare generation settings on the same project

Use a separate run name for this four-way comparison. All four settings use the same local Qwen4 endpoint, a single coordinator, the same project and the same independent verification loop. The trial fixes the deployment on its first call and refuses manual overrides. For a multi-project study, rotate the order across projects and finish every run before scoring.

```sh
for setting in high-greedy high-sampled xhigh-sampled xhigh-greedy
do
  build/bin/proofloop generation-study examples/buoys experiment "$setting" 8080 "$PIN" || break
done
build/bin/proofloop progress examples/buoys experiment
build/bin/proofloop generation-score examples/buoys experiment
```

A sampled arm uses the Qwen recipe above. Compare greedy against sampled at each effort, then compare high against xhigh within each recipe. The score command checks all four frozen states first. It writes verdicts separately from the work and does not export a delivery. Reuse an interrupted trial by repeating the exact command. To measure variability, start a new trial under a fresh name and retain all failures.

## Compare two policies

Use separate trial names for standalone work and benchmarking. Each `run` command below freezes a candidate, and `score` waits for both candidates before displaying their audit results.

```sh
build/bin/proofloop run postcards first full 8080 "$PIN"
build/bin/proofloop status postcards first
build/bin/proofloop run postcards first control 8080 "$PIN"
build/bin/proofloop score postcards first
```

For a comparison on your own synthetic project, run `study` with `standard` and `assured`, then `evaluate`. Both arms must use the same deployment, task and team setting. Study mode uses one execution slot. For a registered code project with model-authored regression tests, compare `profile` with `review` and `forecast`, then run `compare` offline.

```sh
build/bin/proofloop study examples/buoys coverage standard 8080 "$PIN"
build/bin/proofloop study examples/buoys coverage assured 8080 "$PIN"
build/bin/proofloop evaluate examples/buoys coverage
```

`postcards` is a minimal, unscored example. For a multi-file artifact task try `boardwalk`, `canopy`, `mosaic` or `portage`. Use a fresh trial name for each repetition. Rerunning the same command after interruption resumes the committed state if the source, binaries, task, arm and model pin still match. Run one writer per trial. A second terminal can use `status` while a turn is in flight.

To isolate the effect of [read-only review tools](design.md#checking-a-counterexample), use the same local endpoint twice. Both arms include requirement coverage and recovery. The reviewer in `reason` reads the solution. In `verify` it may also run independent checks. The score for either arm stays unavailable until both proposals are frozen.

```sh
build/bin/proofloop review-study examples/buoys reviewers reason 8080 "$PIN"
build/bin/proofloop review-study examples/buoys reviewers verify 8080 "$PIN"
build/bin/proofloop review-score examples/buoys reviewers
```

A successful command during the paired study means the proposal is recorded. Inspect `accepted` in the offline score. An `inquiries` count of zero means the reviewer never used the additional tools.

## Compare related inputs

With `--relations`, a fresh context reads the public task without seeing the edited files. It proposes pairs of observations and explains why they should match or differ. The host checks both sides and passes any contradictions to review. This includes `--assure`. Use a source project on macOS or a document project with the SQLite helper.

```sh
build/bin/proofloop work examples/buoys linked 8080 "$PIN" --relations
```

For a controlled comparison, keep the same reviewer tools and coverage requirements on both arms. Run the paired commands below in either order. The final command requires two frozen attempts.

```sh
build/bin/proofloop relation-study examples/buoys observations assured 8080 "$PIN"
build/bin/proofloop relation-study examples/buoys observations relations 8080 "$PIN"
build/bin/proofloop relation-score examples/buoys observations
```

Read `comparisons` for the count of proposed, checked, conflicting and unavailable observations. An empty plan means the model explicitly declined to propose a pair. A match provides evidence for that relationship alone. The [comparison protocol](projects.md#independent-comparisons) describes the separate acceptance checks.

Each arm writes beneath `runs/<trial>/<project>/<arm>/`. The SQLite journal owns progress. `frozen.json` contains the proposed tree. Paired verdicts are generated only by the separate scoring command. Send `SIGUSR1` to request a checkpoint at the next safe boundary. Exit 75 means the work yielded. Restart with the identical command. A frozen tree can still be rejected. Keep this directory private.

## Inspect a sequence during review

In an assured review, the model can ask for a read-only trace. For example, a program might accept a list of editing commands.

```json
{"check":{"purpose":"Does undo preserve the preceding edit?","trace":{"input":["insert blue","insert green","undo","show"]}}}
```

For a nested sequence, add `"path":"/operations"` inside `trace`. If the result includes `next`, set `from` to that value to request the next page. Every page includes the full input. See [the trace protocol](design.md#tracing-a-stateful-example) and [four failure replays](../bench/CONTINUATIONS.md#the-cost-of-stopping-early).

## Run the paired input study

The optional [generator](../bench/relations/) builds four synthetic projects. Build and configure the code adapters below before running the program controls. Use a new directory and a fresh trial prefix. The following example assumes a local endpoint with the same model pin for every call.

```sh
(
  set -e
  build/paired-inputs --write paired-cases 51101 --programs
  run_paired_project() {
    for arm in "$2" "$3"
    do
      build/bin/proofloop relation-study "paired-cases/$1" "checks-$1" "$arm" 8080 "$PIN"
    done
  }
  run_paired_project harvest relations assured
  run_paired_project anvil assured relations
  run_paired_project tern assured relations
  run_paired_project ravel relations assured
  for id in harvest anvil tern ravel
  do
    build/bin/proofloop relation-score "paired-cases/$id" "checks-$id"
  done
  build/pair-sensitivity --measure paired-cases checks
)
```

Run the block in a POSIX shell. If interrupted, resume the same case, directory, pin and arm, then finish the remaining cases. Generate the data only once. The seed above is a calibration example. The [study protocol](autonomy.md#two-questions-for-a-proposed-check) separates task acceptance from the ability of proposed checks to detect defects.

## Optional code projects on macOS

The reference runner uses `/usr/bin/sandbox-exec`, the included [profiles](../policies/) and the Command Line Tools SDK. It fails closed on unsupported systems. Run synthetic code inside a disposable account or VM without personal data, credentials or sensitive mounts. The filters are designed for bounded benchmark fixtures. They are unsuitable for hostile programs.

* **C++** needs Clang with C++20. Implement `std::vector<std::string> simulate(const std::vector<std::string>& commands)` in files under `src/`. Use standard headers and sibling `.hpp` files.
* **JavaScript** needs Node.js. Set `PROOFLOOP_NODE` to an absolute executable path if needed. The adapter runs an ES module against several inputs.
* **Swift** needs Swift 6 with the Command Line Tools SDK. The fixture runs as a command-line executable.
* **Kotlin** needs JDK 21 and a Kotlin 2.2 distribution with the coroutines JAR. Put the JDK bundle at `kits/jdk` with `Contents/Home/bin/java` and the compiler distribution at `kits/kotlin` with `lib/kotlin-compiler.jar`. Symlinks to dedicated local installs work.
* **React Native** uses a TypeScript check and a mounted component in Jest. Install the pinned direct dependencies in a separate directory. Transitive resolution may differ across installations.

```sh
mkdir -p kits/rn
cp policies/rn.package.json kits/rn/package.json
npm install --prefix kits/rn --ignore-scripts --no-audit --no-fund
# Pick a registered sample, or check every stack after preparing all toolchains.
build/test-catalog atlas
build/test-catalog all
build/test-examples --programs
```

Node.js is only needed for JavaScript and React Native targets. Run each driver after installing its toolchain. The full benchmark uses separate isolated workspaces. The public CLI runs a single project per command. The operator chooses the local inference service. The harness has no machine inventory or deployment layer.
