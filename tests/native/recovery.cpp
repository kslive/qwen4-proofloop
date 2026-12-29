#include "script.hpp"
using namespace proof;
namespace {
const auto ready=parse(R"({"decision":"ready","items":[
    {"ids":["R1","C1","F1"],"path":"one.txt","quote":"Cedar","why":"Correct first title."},
    {"ids":["F2"],"path":"two.txt","quote":"Pine","why":"Second tree matches the input."}
]})");
void exercise(test::Suite& s){
    auto p=test::example(s.env);auto opts=s.opts;opts.assure=true;
    auto edit=test::solve;edit.erase("done");
    auto plan=test::plan;plan["proposal"]="OLD-ASSUMPTION";
    auto pass=test::pass;pass["evidence"]="OLD-REVIEW";
    auto dir=s.dir/"paused";
    vector<Json> repeats{plan,edit,pass};
    for(int i=0;i<14;i++)repeats.push_back(test::read);
    bool pause=false;
    opts.on_event=[&](const Json& event){if(has(event,"strategy"))pause=true;};
    opts.can_start=[&](){return !pause;};
    test::Script first(repeats);
    auto interrupted=play(s.env,p,dir,opts,first.client());
    s.check(pause&&has(interrupted,"handoff")&&text(interrupted["handoff"],"goal")=="deliver"&&
            !flag(interrupted,"frozen")&&!flag(interrupted,"submitted"),"no-assumed-completion");
    s.check(num(interrupted,"edits")==1&&flag(interrupted["tests"],"pass"),"retained-tested-revision");
    auto prior=num(interrupted,"calls");
    test::Script missing({});
    pause=false;
    s.rejects([&](){play(s.env,p,dir,opts,missing.client());},"interrupted-new-context");
    auto pending=Journal(s.env,dir).previous;
    s.check(flag(pending,"waiting")&&has(pending,"handoff")&&num(pending,"calls")==prior,"durable-handoff");
    test::Script finish({test::done,ready});
    auto complete=play(s.env,p,dir,opts,finish.client());
    s.check(num(complete,"calls")==prior+2&&num(complete,"edits")==1&&
            num(complete,"abandoned")==1&&complete["recoveries"].size()==1,"resume-only-missing-work");
    auto q=finish.requests.front();
    auto body=text(q,"user");
    s.check(text(q,"role")=="alternate"&&body.find("Cedar")!=string::npos&&body.find("Pine")!=string::npos,"fresh-input");
    for(string hidden:{"OLD-ASSUMPTION","OLD-REVIEW","protected-first","Suggested plan"})
        s.check(body.find(hidden)==string::npos,"fresh-isolation");
    auto r=delivery(s.env,p,dir,opts);
    s.check(text(r["gate"],"action")=="accept"&&num(r,"recoveries")==1,"accepted-after-actual-submission");

    auto bad=s.dir/"unanswered";
    opts.can_start=[](){return true;};opts.on_event=[](const Json&){};
    test::Script stuck(repeats);
    auto end=play(s.env,p,bad,opts,stuck.client());
    s.check(text(end,"stop")=="stalled"&&end["recoveries"].size()==1&&
        !flag(end,"submitted")&&flag(end["tests"],"pass"),"do-not-loop-on-same-evidence");
    s.check(text(delivery(s.env,p,bad,opts)["gate"],"action")=="reject"&&!present(bad/"delivery"),"no-silent-delivery");

    auto wrong=s.dir/"repair";private_dir(wrong);
    auto shortfall=edit;shortfall["changes"][0]["content"]="Elm";
    test::Script draft({test::plan,shortfall});
    opts.can_start=[&](){return draft.requests.size()<2;};
    auto t=play(s.env,p,wrong,opts,draft.client());
    t["stalled"]=true;
    Journal journal(s.env,wrong);Inference offline;
    Turn turn{s.env,p,wrong,opts,offline,journal,t};
    auto old=t["files"];
    s.check(turn.handoff()&&t.at("files")==old&&text(t["handoff"],"goal")=="repair","failed-check-recovery");
    s.check(!turn.handoff(),"no-second-dispatch");
    turn.save();
    opts.can_start=[](){return true;};
    test::Script repair({test::solve,test::pass,ready});
    auto fixed=play(s.env,p,wrong,opts,repair.client());
    s.check(num(fixed,"edits")==2&&num(fixed,"testRuns")==2&&flag(fixed["recoveries"][0],"changed"),"new-revision-tested");
    s.check(text(grade(s.env,p,wrong,opts)["gate"],"action")=="accept","proof-after-repair");

    auto invalid=ready;invalid["items"].erase(1);
    vector<Json> thin{test::plan,test::solve,test::pass};
    for(int i=0;i<12;i++)thin.push_back(invalid);
    test::Script imitator(thin);
    auto fail=s.dir/"insufficient";
    auto incomplete=play(s.env,p,fail,opts,imitator.client());
    s.check(text(incomplete,"stop")=="stalled"&&incomplete["recoveries"].size()==1&&!has(incomplete,"coverage"),"cannot-bypass-evidence");
    s.check(text(delivery(s.env,p,fail,opts)["gate"],"action")=="reject","reject-even-when-files-pass");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" recovery checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
