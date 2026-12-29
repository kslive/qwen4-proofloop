#include "report.hpp"
namespace report {
void Report::fields(const Json& data){
    const vector<string> modes={"legacy","solo","team"};
    const map<string,string> display={{"legacy","Earlier solo"},{"solo","Revised solo"},{"team","Optional team"}};
    const map<string,string> groups={{"short","Short requests"},{"large","Planning and reconciliation"},{"night","Replay and rollback"}};
    const map<string,string> tasks={
        {"ribbon","Filter labels, keep the input order and reconcile the total"},
        {"quarry","Flag missing fields despite a tempting historical example"},
        {"nacre","Check arithmetic and leave a correct document intact"},
        {"trill","Remove canonically equivalent labels and preserve case and punctuation"},
        {"orbit","Apply updated packing rules and assign the remainder"},
        {"ferry","Respect the last approval and leave dispatch disabled"},
        {"breakwater","Choose an optimal itinerary across seven legs with changing constraints"},
        {"meridian","Reconcile custody, permits, depots and inventory for a museum transfer"},
        {"nightshift","Implement inventory transactions with nested recovery and idempotent retries"}
    };
    require(integer(data,"format")==1&&text(data,"model")==name&&text(data,"effort")=="high"&&num(data,"concurrency")==1,"different-field-protocol");
    string body=R"md(# Field notes

[Home](../README.md) · [Raw counts](field.json) · [Native runs](NATIVE.md) · [Paired study](RESULTS.md)

These tasks compare a frozen solo build with a revision that adds scratch experiments and structured tools. The third mode lets the same revision delegate to fresh contexts of the same model. Each run uses a single serial queue. The mode order rotates.

A pass requires submission, successful open checks, a passing review and every independent check. The hidden score alone cannot approve delivery. Invalid counts rejected tool requests. Tokens include completed replies from all contexts.

)md";
    string overview="### New tasks under frozen rules\n\n";
    set<string> names,used;
    for(const auto& group:data.at("runs")){
        auto label=text(group,"label");
        require(groups.contains(label)&&names.insert(label).second,"unknown-field-group");
        const auto& cases=group.at("cases");const auto& rows=group.at("rows");
        require(!cases.empty()&&rows.size()==3*cases.size(),"incomplete-field-series");
        string definitions,detail;
        size_t i=0;
        for(const auto& task:cases){
            auto id=text(task,"id");
            require(tasks.contains(id)&&used.insert(id).second&&present("bench/tasks/"+id+".json"),"unknown-field-case");
            require(integer(task,"checks")>0&&integer(task,"reference")>=1&&integer(task,"mutants")>=integer(task,"escaped"),"missing-calibration");
            definitions+=table({number(i+1), "["+id+"](tasks/"+id+".json)",tasks.at(id),number(num(task,"reference")),number(num(task,"mutants")),number(num(task,"escaped"))});
            auto cohort=select_rows(rows,"id",id);
            require(cohort.size()==3,"invalid-mode-count");
            size_t j=0;
            for(auto& r:cohort){
                const auto mode=text(r,"mode");
                require(mode==modes[(i+j++)%3],"invalid-mode-order");
                for(auto k:{"calls","tokens","agents","joined","parallel","interruptions","invalid","edits","workerEdits","hidden","checks","queries","cycles"})integer(r,k);
                require(num(r,"calls")>0&&num(r,"parallel")<=1&&num(r,"joined")<=num(r,"agents")&&(mode=="team"||num(r,"agents")==0),"invalid-team-counters");
                require(num(r,"hidden")<=num(r,"checks")&&num(r,"checks")==num(task,"checks"),"wrong-hidden-count");
                bool entitled=boolean(r,"local")&&boolean(r,"submitted")&&text(r,"stop")=="freeze"&&
                    text(r,"review")=="pass"&&num(r,"hidden")==num(r,"checks");
                require(boolean(r,"accepted")==entitled,"field-verdict-mismatch");
            }
            for(const auto& mode:modes){
                const auto& r=one(cohort,"mode",mode);
                detail+=table({id,display.at(mode),verdict(flag(r,"accepted")),ratio(num(r,"hidden"),num(r,"checks")),
                    flag(r,"submitted")?"Yes":"No",text(r,"stop"),number(num(r,"calls")),number(num(r,"tokens")),number(num(r,"agents"))});
            }
            ++i;
        }
        auto image="art/field"+(label=="short"?string():"-"+label)+".svg";
        const auto& title=groups.at(label);
        save(image,field_plate(group,title));
        string alt=title+" in three modes. Each column represents one complete task.";
        string caption,stats;
        int teams=0;
        for(const auto& arm:modes){
            const auto list=select_rows(rows,"mode",arm);
            require(list.size()==cases.size(),"field-pair-missing");
            if(!caption.empty())caption+=" · ";
            const auto ok=ratio(sum(list,"accepted"),list.size());
            caption+=display.at(arm)+" **"+ok+"**";
            stats+=table({display.at(arm),ok,number(sum(list,"calls")),number(sum(list,"tokens")),number(sum(list,"queries")),
                number(sum(list,"invalid")),number(sum(list,"agents"))});
            if(arm=="team")for(const auto& row:list)teams+=num(row,"agents")>0;
        }
        auto delegated="The coordinator used subagents on "+number(teams)+" of "+number(cases.size())+" team attempts.";
        body+="## "+title+"\n\n!["+alt+"](../"+image+")\n\n"+caption+"\n\n"+delegated+
            "\n\n| Mode | Accepted | Calls | Output tokens | Successful queries | Invalid | Workers |\n"
            "|---|---:|---:|---:|---:|---:|---:|\n"+stats+
            "\n| # | Case | Requirement | Valid solutions | Seeded faults | Missed by open checks |\n|---:|---|---|---:|---:|---:|\n"+definitions+
            "\n| Case | Mode | Accepted | Hidden | Submitted | Stop | Calls | Output tokens | Workers |\n|---|---|---|---:|---|---|---:|---:|---:|\n"+detail+"\n";
        if(label=="short")overview+="!["+alt+"]("+image+")\n\n";
        overview+="**"+title+"**\n\n"+caption+"\n\n"+delegated;
        if(label!="short")overview+=" [Chart]("+image+")";
        overview+="\n\n";
    }
    require(names.contains("short"),"missing-short-series");
    body+=R"md(## Recreate the inputs

From the repository root, build the test targets and run the offline C++ replay. It validates reference submissions and known defects. It writes the exact project inputs into a new directory when requested. Reference files and defective solutions stay in the calibration bundle.

```sh
build/replay --check
build/replay --write new-tasks
build/bin/proofloop inspect new-tasks/short-ribbon
```

Use `--programs` after either command to include any executable targets. They require the target compiler, runtime and sandbox described in the [quickstart](../docs/quickstart.md). A rerun on today's controller is a new experiment.
)md";
    save("bench/FIELD.md",body);
    front+=overview+"[All attempts, seeded defects and task files](bench/FIELD.md)\n\n";
}
} // namespace report
