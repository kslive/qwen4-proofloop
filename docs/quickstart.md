# Run Proofloop

[Overview](../README.md) · [Bring a project](projects.md) · [Task protocol](design.md) · [Method](method.md) · [Android](android.md)

## Build

Use a POSIX host, CMake 3.20 or newer, a C++20 compiler, Node.js 24 and development headers for json-c, SQLite, libcurl and libpng. Non-Apple hosts also need OpenSSL Crypto. On macOS, install the Command Line Tools first. The published test run used macOS. Linux support for the native core is unverified.

```sh
# macOS with Homebrew
brew install cmake json-c sqlite curl libpng node@24
export PATH="$(brew --prefix node@24)/bin:$PATH"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
node bin/proofloop.mjs demo
node bin/proofloop.mjs list
```

`-DPROOFLOOP_PIXELS=OFF` skips the optional libpng program and its frame test. For a different build directory, set `PROOFLOOP_BIN` to its `bin` subdirectory. The demo plays a fixed tape through the real loop, rejects the first completion claim and cleans up its temporary directory. The CLI test uses a mock server on loopback. Neither is counted as a model trial.

### Optional file calculations

The build detects SQLite 3.38 or newer with JSON support and the hard heap guard. The optional `proofquery` tool uses this library. If the system SDK omits the guard, select an upstream SQLite installation in a fresh build directory. Use `-DPROOFLOOP_QUERY=ON` to require this feature. Use `-DPROOFLOOP_QUERY=OFF` for a smaller build. Exact artifact checks work in either configuration.

```sh
cmake -S . -B build-query -DSQLite3_ROOT="$(brew --prefix sqlite)" -DPROOFLOOP_QUERY=ON
cmake --build build-query --parallel
export PROOFLOOP_BIN="$PWD/build-query/bin"
node bin/proofloop.mjs inspect examples/dawn
```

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

Use an operator-selected loopback port or a private Unix socket named `/tmp/q4-XXXXXX/model.sock`. Replace the six Xs with the actual alphanumeric suffix of a new owner-only directory. The C++ client validates socket ownership, refuses redirects and ignores proxy variables. The optional CLI bridge targets only `127.0.0.1` and the routes above.

Verify the weights and serving configuration outside the CLI. Supply a SHA-256 digest of a local deployment manifest that pins the weights, draft model, tokenizer and server configuration. The CLI checks that this operator-provided value stays the same across runs. An HTTP alias alone cannot attest to model identity.

```sh
# Use a private manifest that you have already verified. Keep it outside the repository.
PIN=$(shasum -a 256 "$DEPLOYMENT_MANIFEST" | awk '{print $1}')
node bin/proofloop.mjs solve folio independent 8080 "$PIN"
node bin/proofloop.mjs solve folio team 8080 "$PIN" --team
node bin/proofloop.mjs status folio team
```

A standalone `solve` freezes its project and immediately applies the external audit. Read the final `accepted` and `reason` fields. An orderly process exit can also mean a rejected candidate. With `--team`, a model can request any number of disjoint assignments. Add `--jobs=1` to serialize execution even on a server with several slots. The coordinator uses the same server and waits for proposals before resuming. See [subagent isolation](delegation.md).

## Compare two policies

Use separate trial names for standalone work and benchmarking. Each `run` command below freezes a candidate, and `score` waits for both candidates before displaying their audit results.

```sh
node bin/proofloop.mjs run postcards first full 8080 "$PIN"
node bin/proofloop.mjs status postcards first
node bin/proofloop.mjs run postcards first control 8080 "$PIN"
node bin/proofloop.mjs score postcards first
```

`postcards` is a minimal, unscored example. For a multi-file artifact task try `boardwalk`, `canopy`, `mosaic` or `portage`. Use a fresh trial name for each repetition. Rerunning the same command after interruption resumes the committed state if the source, binaries, task, arm and model pin still match. Run one writer per trial. A second terminal can use `status` while a turn is in flight.

Each arm writes beneath `runs/<trial>/<project>/<arm>/`. The SQLite journal owns progress. `frozen.json` contains the proposed tree. `verdict.json` is generated only by the separate score command. A frozen tree can still be rejected. Keep this directory private.

## Optional code projects on macOS

The reference runner uses `/usr/bin/sandbox-exec`, the included [profiles](../policies/) and the Command Line Tools SDK. It fails closed on unsupported systems. Run synthetic code inside a disposable account or VM without personal data, credentials or sensitive mounts. The filters are designed for bounded benchmark fixtures. They are unsuitable for hostile programs.

* **JavaScript** needs Node.js. The adapter runs an ES module against several inputs.
* **Swift** needs Swift 6 with the Command Line Tools SDK. The fixture runs as a command-line executable.
* **Kotlin** needs JDK 21 and a Kotlin 2.2 distribution with the coroutines JAR. Put the JDK bundle at `kits/jdk` with `Contents/Home/bin/java` and the compiler distribution at `kits/kotlin` with `lib/kotlin-compiler.jar`. Symlinks to dedicated local installs work.
* **React Native** uses a TypeScript check and a mounted component in Jest. Install the pinned direct dependencies in a separate directory. Transitive resolution may differ across installations.

```sh
mkdir -p kits/rn
cp policies/rn.package.json kits/rn/package.json
npm install --prefix kits/rn --ignore-scripts --no-audit --no-fund
node tests/drivers.mjs js
node tests/drivers.mjs swift
node tests/drivers.mjs kt
node tests/drivers.mjs rn
```

Run each driver only after installing its toolchain. The full benchmark uses separate isolated workspaces. The public CLI runs a single project per command. The operator chooses the local inference service. The harness has no machine inventory or deployment layer.
