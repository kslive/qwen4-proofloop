#include "script.hpp"
using namespace proof;

namespace {
const auto pass=parse(R"({"decision":"ready","items":[
    {"ids":["R1","C1","F1"],"path":"one.txt","quote":"Cedar","why":"Correct first name."},
    {"ids":["F2"],"path":"two.txt","quote":"Pine","why":"Correct second name."}
]})");
const auto first=parse(R"({"hypothesis":"private FIRST-CONTEXT marker","changes":[{"path":"one.txt","content":"Cedar"}]})");
const auto worse=parse(R"({"hypothesis":"second context","changes":[{"path":"one.txt","content":"Cedar"},{"path":"two.txt","content":"Elm"}]})");
const auto choose=parse(R"({"choose":1,"reason":"The first proposal preserves the other file."})");

void exercise(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.assure=true;
    auto wrong=test::solve;
    wrong.erase("done");
    wrong["changes"][0]["content"]="Elm";
    auto first_two=[&](const fs::path& dir){
        test::Script init({test::plan,wrong});
        opts.can_start=[&](){return init.requests.size()<2;};
        auto t=play(s.env,p,dir,opts,init.client());
        s.check(num(t["tests"],"passed")==1&&!flag(t["tests"],"pass"),"incomplete-first-edit");
        Journal journal(s.env,dir);Inference offline;
        Turn turn{s.env,p,dir,opts,offline,journal,t};
        // In the live loop, the controller first exhausts the ordinary
        // investigate step on this exact set of failed checks.
        t["investigated"].push_back(t.at("problem").at("key"));
        t["stalled"]=true;
        s.check(turn.handoff()&&has(t,"handoff"),"first-retry-separate");
        turn.close_handoff("recover",true);
        t["stalled"]=true;
        s.check(turn.handoff()&&has(t,"repairSearch")&&!has(t,"handoff"),"escalate-after-stall");
        s.check(turn.branch_mode()=="patch","initial-strategy");
        turn.save();
        opts.can_start=[](){return true;};
        return t;
    };
    auto dir=s.dir/"split";
    auto before=first_two(dir);
    test::Script a({first});
    opts.can_start=[&](){return a.requests.empty();};
    auto t=play(s.env,p,dir,opts,a.client());
    s.check(num(t,"calls")==3&&t["files"]==before["files"]&&!flag(t,"submitted")&&
            !flag(t,"pendingRun")&&t["repairSearch"]["proposals"].size()==1,"scratch-only");
    s.check(text(a.requests[0],"role")=="author"&&text(a.requests[0],"user").find("protected-first")==string::npos,"no-audit");
    Journal saved(s.env,dir);
    s.check(saved.previous==t,"checkpoint");
    s.rejects([&](){grade(s.env,p,dir,opts);},"pending-cannot-grade");
    Inference offline;
    for(const string key:{"base","tests","proposal","workspace","scope"}){
        auto bad=t;
        if(key=="base")bad["repairSearch"]["base"]=sha("stale");
        if(key=="tests")bad["tests"]["passed"]=2;
        if(key=="proposal")bad["repairSearch"]["proposals"][0]["changes"][0]["content"]="Wrong";
        if(key=="workspace")bad["files"]["one.txt"]="Other";
        if(key=="scope")bad["repairSearch"]["spec"]=sha("other");
        Turn v{s.env,p,dir,opts,offline,saved,bad};
        s.rejects([&](){v.branch_mode();},key);
    }
    opts.can_start=[](){return true;};
    test::Script b({worse,choose,test::pass,test::done,pass});
    auto end=play(s.env,p,dir,opts,b.client());
    auto& prompts=b.requests;
    s.check(prompts.size()==5&&text(prompts[0],"role")=="alternate"&&text(prompts[1],"role")=="check","ordered-contexts");
    s.check(text(prompts[0],"user").find("FIRST-CONTEXT")==string::npos&&
        text(prompts[1],"user").find("FIRST-CONTEXT")!=string::npos,"isolated-proposals");
    s.check(text(prompts[1],"user").find("protected-first")==string::npos,"judge-no-held-data");
    auto& decision=end.at("searches").at(0);
    const auto& rows=decision.at("proposals");
    s.check(flag(rows[0]["delta"],"eligible")&&!flag(rows[1]["delta"],"eligible")&&
        rows[1]["delta"]["lost"].size()==1,"named-comparison");
    s.check(flag(decision["selection"],"accepted")&&decision["selection"]["index"]==1&&num(end,"edits")==2&&
        num(end,"testRuns")==2&&end["files"]["two.txt"]=="Pine","atomic-promotion");
    s.check(flag(end,"submitted")&&text(end,"stop")=="freeze"&&text(grade(s.env,p,dir,opts)["gate"],"action")=="accept",
        "still-needs-review-and-audit");
    auto abort=[&](string name,vector<Json> replies){
        auto target=s.dir/name;
        auto seed=first_two(target);
        auto n=replies.size();
        test::Script sim(std::move(replies));
        auto rejected=play(s.env,p,target,opts,sim.client());
        s.check(text(rejected,"stop")=="stalled"&&rejected.at("searches").size()==1&&rejected["files"]==seed["files"]&&
            !flag(rejected,"submitted")&&!has(rejected,"repairSearch")&&sim.requests.size()==n,name);
        s.check(text(grade(s.env,p,target,opts)["gate"],"action")=="reject","rejected-without-claim");
    };
    abort("pick-regression",{first,worse,Json{{"choose",2},{"reason","weak"}}});
    abort("no-candidate",{Json{{"skip","No evidence"}},worse});
    abort("reject-all",{first,worse,Json{{"discard","Unsound"}}});
    abort("invalid-scope",{Json{{"done","finished"}},Json{{"delegate",arr()}}});
    abort("not-writable",{Json{{"hypothesis","case"},{"changes",Json::array({Json{{"path","trees"},{"content","X"}}})}},worse});
    abort("mixed-authority",{first,worse,Json{{"choose",1},{"reason","pass"},{"done","done"}}});
    auto natural=s.dir/"natural";
    vector<Json> sequence{test::plan,wrong};
    for(int i=0;i<24;i++)sequence.push_back(test::read);
    test::Script stuck(sequence);
    auto failed=play(s.env,p,natural,opts,stuck.client());
    s.check(text(failed,"stop")=="stalled"&&field(failed,"searches").size()==1&&num(failed,"edits")==1&&
        failed.at("recoveries").size()==1,"repeated-reads-terminate");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" proposal checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
