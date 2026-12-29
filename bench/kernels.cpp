#include "report.hpp"
namespace report {
void Report::kernels(const Json& samples){
    const vector<i64> sizes={32,64,256,1024,4096,65536,1048576};
    require(samples.is_array()&&samples.size()==2*4*sizes.size(),"missing-kernel-run");
    vector<ByteSample> result;
    string details;
    for(string arch:{"arm64","x86_64"}){
        auto series=select_rows(samples,"architecture",arch);
        for(auto bytes:sizes){
            std::map<string,vector<double>> values;
            set<i64> ids;
            for(auto& row:series)if(integer(row,"bytes")==bytes){
                const auto id=integer(row,"run");
                require(id>=1&&id<=4&&ids.insert(id).second&&boolean(row,"translation")==bool(arch=="x86_64"),"invalid-timing-run");
                for(string variant:{"standard","portable","assembly"}){
                    const auto& t=row.at(variant);
                    const auto value=t.get<double>();
                    require(t.is_number()&&std::isfinite(value)&&value>0,"invalid-kernel-sample");
                    values[variant].push_back(value);
                }
            }
            auto median=[&](string key){
                auto v=values.at(key);require(v.size()==4,"incomplete-measurement");
                std::sort(v.begin(),v.end());return (v[1]+v[2])/2.;
            };
            ByteSample s{arch,bytes,median("standard"),median("portable"),median("assembly"),
                arch=="arm64"?(bytes>=512&&bytes<=8192):bytes>=256};
            result.push_back(s);
            details+=table({arch=="arm64"?"ARM64":"AMD64 under Rosetta",number(bytes),fixed(s.standard),fixed(s.portable),
                fixed(s.assembly),fixed(s.standard/s.assembly)+"×",s.enabled?"Assembly":"Standard"});
        }
    }
    save("art/prefix.svg",byte_plate(result));
    save("bench/KERNELS.md",R"md(# Finding the first differing byte

[Overview](../README.md) · [Native runs](NATIVE.md) · [All 56 measurements](prefix.json) · [Benchmark](compare.cpp)

![First differing byte, ARM64 timings and the dispatch range](../art/prefix.svg)

The diagnostics compare two saved outputs. The common byte prefix helps locate the first mismatch before computing Unicode offsets. This measures a CPU kernel only. It tells us nothing about the time to generate model tokens or the quality of an answer.

## Method

The table shows nanoseconds per comparison, lower is better. Each length has 16 cases. Four are identical, four differ at the final byte and eight differ at a reproducible random offset. Each process rotates the order of three implementations, warms up for three rounds and records the median of nine timed rounds. Each cell below is the median of four independent process runs. Ratios divide standard C++ time by assembly time before rounding.

`Standard` calls `std::mismatch`. `Portable` compares words with `memcpy`. ARM64 ran natively. AMD64 ran under Rosetta, so those timings do not predict native x86-64 performance. The last column describes a build with assembly enabled. Different hardware may favor another threshold.

| Target | Bytes | Standard ns | Portable ns | Assembly ns | Ratio | Dispatch |
|---|---:|---:|---:|---:|---:|---|
)md"+details+R"md(
## Reproduce

```sh
ctest --test-dir build -R first-difference --output-on-failure
build/compare-prefix fixtures/fern.json
```

The guard-page test compares aligned and unaligned inputs, unequal lengths, equal buffers and mismatches at boundaries. With `-DPROOFLOOP_ASM=OFF` the harness keeps the standard C++ implementation. Timings can vary with CPU, compiler and load.

[Dispatch](../src/native/prefix.cpp) · [ARM64](../src/native/prefix_arm64.S) · [AMD64](../src/native/prefix_x86_64.S) · [Correctness tests](../tests/native/prefix.cpp)
)md");
}
} // namespace report
