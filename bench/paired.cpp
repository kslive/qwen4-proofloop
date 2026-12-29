#include "report.hpp"
#include <regex>
namespace report {
namespace {
string reasons(const Json& r){
    vector<string> notes;
    if(text(r,"stop")=="stalled")notes.push_back("no progress after changing strategy");
    if(!flag(r,"claimed"))notes.push_back("no final submission");
    if(!flag(r,"ready"))notes.push_back("open checks failed");
    if(!flag(r,"functional"))notes.push_back("held-out behavior failed");
    if(!flag(r,"legal"))notes.push_back("authored regression failed independent validation");
    if(text(r,"arm")=="full"&&flag(r,"ready")&&text(r,"review")!="pass")notes.push_back("incomplete review");
    string out;
    for(auto& note:notes){if(!out.empty())out+=", ";out+=note;}
    return out.empty()?"required evidence missing":out;
}
string totals(const Json& rows){
    if(rows.empty())return "No complete pairs in this cohort yet.\n";
    string body="\n| Project | Arm | Accepted | First hidden | Final hidden | Submitted | Local | Review | Edits | Calls | Output tokens |\n"
        "|---|---|---|---:|---:|---|---|---|---:|---:|---:|\n",missed;
    for(const auto& r:rows){
        const auto& first=field(r,"first");
        string id=link(text(r,"id")),key=text(r,"arm"),last=ratio(num(r,"pass"),num(r,"total"));
        string initial=first.is_object()?ratio(integer(first,"pass"),integer(first,"total")):"—";
        body+=table({id,key,verdict(flag(r,"accepted")),initial,last,flag(r,"claimed")?"Yes":"No",verdict(flag(r,"ready")),
            text(r,"review").empty()?"—":text(r,"review"),number(integer(r,"edits")),number(integer(r,"calls")),number(integer(r,"tokens"))});
        if(!flag(r,"accepted"))missed+=table({id,key,last,reasons(r)});
    }
    body+="\n| Arm | Accepted | Hidden checks | Rejected after claiming done | Stalled | Format errors | Interrupted calls | Model time |\n"
          "|---|---:|---:|---:|---:|---:|---:|---:|\n";
    for(const string arm:{"control","full"}){
        auto list=select_rows(rows,"arm",arm);
        int claims=0;
        for(auto& r:list)claims+=flag(r,"claimed")&&!flag(r,"accepted");
        body+=table({arm,fraction(sum(list,"accepted"),list.size()),fraction(sum(list,"pass"),sum(list,"total")),
            number(claims),number(select_rows(list,"stop","stalled").size()),number(sum(list,"protocolErrors")),
            number(sum(list,"interruptions")),fixed(sum(list,"modelMs")/60000.,1)+" min"});
    }
    if(!missed.empty())body+="\n### Why submissions fell short\n\n| Project | Arm | Held-out behavior | What prevented acceptance |\n"
        "|---|---|---:|---|\n"+missed;
    return body;
}
void verify(const Json& r,const Json& project){
    for(auto key:{"claimed","closed","ready","functional","legal","accepted"})boolean(r,key);
    require(text(r,"stack")==text(project,"stack")&&integer(r,"total")==integer(project,"held")&&
        integer(r,"pass")<=integer(r,"total")&&flag(r,"functional")==bool(num(r,"pass")==num(r,"total")),"inconsistent-checks");
    bool earned=flag(r,"claimed")&&flag(r,"closed")&&flag(r,"ready")&&flag(r,"functional")&&flag(r,"legal")&&
        (text(r,"arm")=="control"||text(r,"review")=="pass");
    require(earned==flag(r,"accepted"),"incorrect-acceptance");
    auto& roles=r.at("roles");
    require(sum(roles,"calls")==integer(r,"calls")&&sum(roles,"tokens")==integer(r,"tokens"),"inconsistent-role-totals");
    if(field(r,"first").is_object())require(integer(r["first"],"total")==num(r,"total")&&
        integer(r["first"],"pass")<=num(r,"total"),"invalid-first-snapshot");
}
} // namespace
void Report::paired(const Json& data){
    require(num(data,"format")==1&&text(data,"model")==name&&num(data,"context")==1048576,"different-protocol");
    Json catalog=arr(),primary=arr(),repeats=arr();
    set<string> known,labels,seen;
    for(auto& c:data.at("projects")){
        const auto& id=text(c,"id");
        require(word(id)&&known.insert(id).second&&present("fixtures/"+id+".json"),"missing-catalog-project");
        require(integer(c,"reference")>integer(c,"initial")&&integer(c,"reference")>=integer(c,"held"),"invalid-calibration");
        if(text(c,"set")!="pilot")catalog.push_back(c);
    }
    require(known.size()==21&&catalog.size()==20&&sum(catalog,"reference")==626&&sum(catalog,"held")==519,"changed-frozen-suite");
    int both=0,neither=0,only_full=0,only_control=0;
    for(auto& series:data.at("series")){
        const auto& label=text(series,"label");bool repeat=label.starts_with("repeat-");
        require(std::regex_match(label,std::regex("(main|holdout|repeat)-[0-9]+"))&&labels.insert(label).second,"invalid-series-label");
        const auto& rows=series.at("rows");
        require(rows.is_array()&&rows.size()==8,"incomplete-block");
        set<string> ids;
        for(auto& r:rows)if(ids.insert(text(r,"id")).second){
            auto id=text(r,"id");const auto& c=one(catalog,"id",id);
            if(repeat)require(seen.contains(id),"missing-first-run");
            else require(label.starts_with(text(c,"set")+"-")&&seen.insert(id).second,"unexpected-project");
            auto pair=select_rows(rows,"id",id);
            require(pair.size()==2,"unmatched-project");
            for(const string arm:{"control","full"}){
                auto v=one(pair,"arm",arm);verify(v,c);v["group"]=text(c,"set");
                (repeat?repeats:primary).push_back(std::move(v));
            }
            if(repeat)continue;
            bool a=flag(one(pair,"arm","control"),"accepted"),b=flag(one(pair,"arm","full"),"accepted");
            if(a&&b)++both;
            else if(a)++only_control;
            else if(b)++only_full;
            else ++neither;
        }
    }
    const int n=int(primary.size())/2;
    require(n>0&&n<=20&&both+neither+only_full+only_control==n,"invalid-pairs");
    string intro="**"+number(n)+" of 20 projects scored.** Proofloop passed **"+fraction(both+only_full,n)+
        "** and control passed **"+fraction(both+only_control,n)+"**. Both passed "+number(both)+". Only Proofloop passed "+
        number(only_full)+", only control passed "+number(only_control)+", and neither passed "+number(neither)+".";
    if(n<20)intro+=" These are interim results.";
    string tab="| Cohort | Pairs scored | Control passes | Proofloop passes | Held-out checks per arm |\n|---|---:|---:|---:|---:|\n";
    for(const string group:{"main","holdout"}){
        auto matched=select_rows(primary,"group",group);
        auto first=select_rows(matched,"arm","control"),last=select_rows(matched,"arm","full");
        auto expected=select_rows(catalog,"set",group).size();
        require(first.size()==last.size()&&sum(first,"total")==sum(last,"total"),"mismatched-cohort");
        tab+=table({group=="main"?"Main":"Holdout",fraction(last.size(),expected),last.empty()?"—":number(sum(first,"accepted")),
            last.empty()?"—":number(sum(last,"accepted")),last.empty()?"—":number(sum(last,"total"))});
    }
    auto control=select_rows(primary,"arm","control"),full=select_rows(primary,"arm","full");
    string detail="Across all functional checks, the control passed **"+ratio(sum(control,"pass"),sum(control,"total"))+
        "** and Proofloop passed **"+ratio(sum(full,"pass"),sum(full,"total"))+"**. A whole task also needs a successful submission and every required check.";
    save("art/quality.svg",task_plate(primary,20));
    front+="### Fixed baseline study\n\n"+intro+"\n\n![Accepted projects by stack and functional checks on "+number(n)+" matched pairs](art/quality.svg)\n\n"+tab+
        "\n"+detail+" These pairs use the original frozen build. Later changes have separate evaluations. [Scorecard](bench/RESULTS.md) · [Method](docs/method.md) · [Data](bench/results.json)\n\n";
    string body="# Scorecard\n\n[Overview](../README.md) · [Protocol](../docs/method.md) · [Follow-up tests](FIELD.md) · "
        "[Native trials](NATIVE.md) · [JSON](results.json) · [Pilots and memory](ARCHIVE.md) · [Calibration](#fixture-calibration)\n\n"
        "## Paired tasks\n\n"+intro+"\n\n![Complete tasks and functional checks](../art/quality.svg)\n\n"+tab+"\n"+detail+"\n"+totals(primary)+
        "\n“First hidden” grades the first edited tree after freezing the entire block. “Final hidden” measures functional correctness. A task may still fail because the solver supplied an invalid regression test or never submitted the work. Neither arm sees hidden scores during a trial.\n\n"
        "## Fresh repeats\n\n"+totals(repeats)+
        "\n## Fixture calibration\n\nThe benchmark covers **20 synthetic projects** with 626 checks, including 519 held out from the agent. "
        "Each arm uses the same standard Qwen4 weights, task files and editing tools. No cloud model grades the work.\n\n"
        "| Project | Set | Stack | Seeded | Reference | Hidden |\n|---|---|---|---:|---:|---:|\n";
    for(const auto& c:catalog)body+=table({link(text(c,"id")),text(c,"set"),text(c,"stack"),number(num(c,"initial")),
        number(num(c,"reference")),number(num(c,"held"))});
    save("bench/RESULTS.md",body);
    timing(primary);
}
} // namespace report
