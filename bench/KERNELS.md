# Finding the first differing byte

[Overview](../README.md) · [Native runs](NATIVE.md) · [All 56 measurements](prefix.json) · [Benchmark](compare.cpp)

![First differing byte, ARM64 timings and the dispatch range](../art/prefix.svg)

The diagnostics compare two saved outputs. The common byte prefix helps locate the first mismatch before computing Unicode offsets. This measures a CPU kernel only. It tells us nothing about the time to generate model tokens or the quality of an answer.

## Method

The table shows nanoseconds per comparison, lower is better. Each length has 16 cases. Four are identical, four differ at the final byte and eight differ at a reproducible random offset. Each process rotates the order of three implementations, warms up for three rounds and records the median of nine timed rounds. Each cell below is the median of four independent process runs. Ratios divide standard C++ time by assembly time before rounding.

`Standard` calls `std::mismatch`. `Portable` compares words with `memcpy`. ARM64 ran natively. AMD64 ran under Rosetta, so those timings do not predict native x86-64 performance. The last column describes a build with assembly enabled. Different hardware may favor another threshold.

| Target | Bytes | Standard ns | Portable ns | Assembly ns | Ratio | Dispatch |
|---|---:|---:|---:|---:|---:|---|
| ARM64 | 32 | 2.73 | 2.82 | 2.72 | 1.00× | Standard |
| ARM64 | 64 | 2.96 | 3.30 | 2.99 | 0.99× | Standard |
| ARM64 | 256 | 4.25 | 7.80 | 4.08 | 1.04× | Standard |
| ARM64 | 1,024 | 11.95 | 23.16 | 9.73 | 1.23× | Assembly |
| ARM64 | 4,096 | 45.43 | 74.81 | 34.20 | 1.33× | Assembly |
| ARM64 | 65,536 | 889.32 | 1207.03 | 889.98 | 1.00× | Standard |
| ARM64 | 1,048,576 | 14881.50 | 17679.69 | 14903.65 | 1.00× | Standard |
| AMD64 under Rosetta | 32 | 3.80 | 3.29 | 3.33 | 1.14× | Standard |
| AMD64 under Rosetta | 64 | 4.48 | 3.96 | 4.01 | 1.12× | Standard |
| AMD64 under Rosetta | 256 | 8.64 | 15.89 | 5.82 | 1.48× | Assembly |
| AMD64 under Rosetta | 1,024 | 30.31 | 49.79 | 14.16 | 2.14× | Assembly |
| AMD64 under Rosetta | 4,096 | 108.13 | 159.52 | 45.84 | 2.36× | Assembly |
| AMD64 under Rosetta | 65,536 | 2171.56 | 2930.66 | 1136.39 | 1.91× | Assembly |
| AMD64 under Rosetta | 1,048,576 | 32374.97 | 43428.40 | 19460.90 | 1.66× | Assembly |

## Reproduce

```sh
ctest --test-dir build -R first-difference --output-on-failure
build/compare-prefix fixtures/fern.json
```

The guard-page test compares aligned and unaligned inputs, unequal lengths, equal buffers and mismatches at boundaries. With `-DPROOFLOOP_ASM=OFF` the harness keeps the standard C++ implementation. Timings can vary with CPU, compiler and load.

[Dispatch](../src/native/prefix.cpp) · [ARM64](../src/native/prefix_arm64.S) · [AMD64](../src/native/prefix_x86_64.S) · [Correctness tests](../tests/native/prefix.cpp)
