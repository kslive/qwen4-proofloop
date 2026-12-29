#include "report.hpp"
namespace report {
void Report::pilots(const Json& data){
    require(num(data,"format")==1&&text(data,"model")==name&&text(data,"effort")=="high","native-protocol-mismatch");
    const auto& rows=data.at("rows");
    require(rows.is_array()&&!rows.empty(),"empty-pilot");
    set<string> seen;
    string details,mechanics,sources="# Native trials\n\n[Home](../README.md) · [Autonomy protocol](../docs/autonomy.md) · [Raw counters](native.json) · [Kernels](KERNELS.md)\n\n"
        "## Development runs\n\nThese are diagnostic tasks on successive revisions of the C++20 loop. "
        "They include known examples, different tasks, and retries. They do not form a sample of new independent projects. "
        "Each run used a single local Qwen4 35B A3B endpoint with high effort. Only a separate evaluation after the attempt could approve delivery.\n\n";
    const map<string,string> known={{"c1","First native loop"},{"c2","Revised query preview and graceful resume"},
        {"c3","Separate requirement review and recovery"},{"c4","Source diagnostics, contrast checks and the isolated C++ calculator"},
        {"c7","Persistent scratch inspection and explicit discard on top of C4, search and data framing"}};
    set<string> builds;
    i64 complete=0,unclaimed=0,rejected=0;
    for(auto& row:rows){
        const auto& revision=text(row,"revision");const auto& task=text(row,"task");const auto& mode=text(row,"mode");
        require(known.contains(revision)&&word(task)&&(mode=="solo"||mode=="team"),"pilot-identity");
        require(seen.insert(revision+"."+task+"."+mode).second,"duplicate-attempt");
        builds.insert(revision);
        for(auto key:{"calls","tokens","held","total","workers","edits","invalid","adoptions","compactions","recoveries","coverage"})integer(row,key);
        for(auto key:{"submitted","accepted","local","resumed","assurance"})boolean(row,key);
        auto n=num(row,"total"),a=num(row,"held");
        auto stop=text(row,"stop");
        require(n>0&&a<=n&&num(row,"calls")>0&&num(row,"tokens")>0&&num(row,"workers")<num(row,"calls")&&
                num(row,"invalid")<=num(row,"calls")&&(mode=="team"||num(row,"workers")==0)&&
                (stop=="freeze"||stop=="stalled"),"pilot-counters");
        const bool assurance=flag(row,"assurance");
        require(assurance||(num(row,"coverage")==0&&num(row,"recoveries")==0),"missing-assurance");
        bool audit=a==n;
        if(revision=="c4"||revision=="c7"){
            for(auto key:{"frames","searches","computations","repeatable","unanswered","obligations","checks","cleared"})integer(row,key);
            audit=boolean(row,"audit");
            auto checks=num(row,"checks"),cleared=num(row,"cleared");
            require(checks>0&&cleared<=checks&&(cleared==checks)==audit&&(!audit||a==n),"pilot-audit");
            const auto& witness=text(row,"witness");
            const auto& outcome=text(row,"forecast");
            require(witness.empty()||(word(witness)&&(witness=="verified"||!audit)),"pilot-witness");
            require(outcome.empty()||outcome=="agree"||outcome=="dispute"||outcome=="uncertain","pilot-forecast");
            auto calc=num(row,"computations"),repeatable=num(row,"repeatable");
            require(repeatable<=calc&&calc<=num(row,"calls")&&num(row,"frames")<=num(row,"calls")&&
                    num(row,"coverage")==num(row,"obligations"),"pilot-usage");
            mechanics+=table({titlecase(revision),titlecase(task),ratio(cleared,checks),witness.empty()?"—":witness,
                outcome.empty()?"—":outcome,number(num(row,"coverage")),calc?ratio(repeatable,calc):"—",
                number(num(row,"adoptions")),number(num(row,"recoveries")),number(num(row,"unanswered"))});
        }
        bool accepted=flag(row,"submitted")&&stop=="freeze"&&flag(row,"local")&&text(row,"review")=="pass"&&audit&&
            (!assurance||num(row,"coverage")>0);
        require(accepted==flag(row,"accepted"),"pilot-acceptance-mismatch");
        complete+=a==n;
        unclaimed+=a==n&&!flag(row,"submitted");
        rejected+=flag(row,"submitted")&&!accepted;
        details+=table({titlecase(revision),titlecase(task),titlecase(mode),verdict(accepted),ratio(a,n),
            flag(row,"submitted")?"Yes":"No",text(row,"review").empty()?"—":text(row,"review"),number(num(row,"workers")),
            number(num(row,"calls")),number(num(row,"tokens")),number(num(row,"invalid")),flag(row,"resumed")?"Yes":"No"});
    }
    auto headline="**"+fraction(sum(rows,"accepted"),rows.size())+" accepted.** "+fraction(complete,rows.size())+
        " passed every hidden case. "+number(unclaimed)+" passed the hidden cases without a submission. "+
        number(rejected)+" claimed completion and failed the independent decision.";
    const string image="![Every recorded C++ pilot, with workers, calls, hidden results and delivery]";
    save("art/native.svg",run_plate(rows));
    sources+=image+"(../art/native.svg)\n\n"+headline+"\n\n"
        "| Build | Task | Mode | Accepted | Hidden | Submitted | Review | Workers | Calls | Tokens | Invalid | Resumed |\n"
        "|---|---|---|---|---:|---|---|---:|---:|---:|---:|---|\n"+details+
        "\nCalls, output tokens and invalid actions include workers. A team run enables delegation. A zero in Workers means that no worker acted. "
        "Resumed marks a deliberate interruption exercise. A later clean retry has a separate row.\n\n";
    for(auto& id:builds)sources+="* **"+titlecase(id)+"** "+known.at(id)+".\n";
    if(!mechanics.empty())sources+=
        "\n### Final checks and recovery\n\n"
        "| Build | Task | Audit groups | Authored test | Prediction | Anchored requirements | Repeatable calculations | Adopted drafts | Recoveries | Lost requests |\n"
        "|---|---|---:|---|---|---:|---:|---:|---:|---:|\n"+mechanics+
        "\nAudit groups include any required regression test. Hidden counts above measure behavior only. "
        "Repeatable calculations returned identical bytes in two isolated executions. Adopting a draft requires another explicit model decision. "
        "A lost request had no durable response. Its output token count is unknown. These counters start with C4.\n";
    sources+=R"md(
## What failed

* **Buoys** uses two small output files. In C1 the team got the answer right but stopped after repeated invalid query previews. In C2 the controller understood the preview format. The same task completed after a deliberate restart. This is a regression check on a known issue.
* **Folio** requires one consistent publication package. The C++ replay is separate from the [original solo and team study](ARCHIVE.md#one-endpoint-study).
* **Loom** is a multi-file C++ calendar and allocator. Its offline generator uses separate implementations of the scheduling rules. At seed 678340542 the hidden suite has 32 traces, 13,645 commands and 2,766 requests for an answer. Both C2 attempts passed the behavioral checks and stopped before submission. The team option was available on the second attempt, but the coordinator made no assignments. In both attempts the reviewer quoted the clarification exactly and labeled it as the initial request. The controller rejected that attribution three times per attempt. A later offline replay resolved all six citations to a unique original passage. No files or verdicts changed.

## Reproduce the setup

Build the test targets as described in the [quickstart](../docs/quickstart.md). Set the deployment fingerprint and choose a fresh trial name for each run. A single endpoint handles the coordinator and any workers. The generation backend can be nondeterministic.

```sh
build/bin/proofloop work examples/buoys buoys-1 8080 "$PIN"
build/bin/proofloop work examples/buoys buoys-2 8080 "$PIN" --team
build/bin/proofloop solve folio folio-1 8080 "$PIN" --team
build/loom fresh-loom 678340542
build/bin/proofloop work fresh-loom loom-1 8080 "$PIN"
build/bin/proofloop work fresh-loom loom-2 8080 "$PIN" --team
```

[Generator](loom.cpp) · [Independent test control](../tests/native/loom.cpp) · [Host loop](../src/native/engine.cpp) · [Recovery](../src/native/recovery.cpp)
)md";
    if(!select_rows(rows,"task","pagination").empty()){
        sources+=R"md(
### Isolated computation

**Pagination** asks for the minimum penalty and the exact line breaks for 6,144 words. The request names the C++ tool explicitly. This tests whether the model can use the tool and deliver both outputs. It does not test tool discovery. The [generator](pagination.cpp) compares forward and backward dynamic programming against exhaustive short examples. Four faulty submissions pass the open checks and fail the audit.

```sh
build/pagination --write fresh-pages
build/bin/proofloop work fresh-pages pages-1 8080 "$PIN" --assure
```
)md";
    }
    save("bench/NATIVE.md",sources);
    front+="### Native development runs\n\n"+image+"(art/native.svg)\n\n"+headline+
        "\n\nThese runs cover diagnostics and retries on different builds. [Attempt log and setup](bench/NATIVE.md) · "
        "[Scoring rules](docs/autonomy.md) · [C++ and assembly measurements](bench/KERNELS.md)\n\n";
}
} // namespace report
