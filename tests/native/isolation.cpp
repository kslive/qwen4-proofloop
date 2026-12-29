#include "script.hpp"
using namespace proof;

namespace {
const string path="src/rate.cpp";
const string seed="int scaleForRegionalOrders = 0;\r\nint fee = 5;\r\n";
const string draft="int scaleForRegionalOrders = 8;\r\nint fee = 0;\r\n";
const string correct="int scaleForRegionalOrders = 8;\r\nint fee = 5;\r\n";
const Json answer={{"changes",Json::array({Json{{"path",path},{"content",draft}}})},{"run",true}};
const Json choose={{"choose",3},{"reason","Restoring only the fee preserves the newly corrected scale."}};
const Json skip={{"skip","No evidence for a new implementation."}};
const Json coverage={{"decision","ready"},{"items",Json::array({Json{
    {"ids",Json::array({"R1","C1","F1"})},{"path",path},{"quote","int fee = 5;"},
    {"why","The corrected scale and unchanged fee are both present."}}})}};

void matching(test::Suite& s){
    Brief brief;
    brief.outputs={{path,"source"},{"notes","text"},{"cases","json"}};
    brief.files={{path,seed},{"notes",seed},{"cases","{\"a\":1}"}};
    Json now={{path,draft},{"notes",draft},{"cases","{\"a\":2}"}};
    auto plan=isolation_plan(brief,now);
    s.check(plan.size()==2&&same(plan,isolation_plan(brief,now)),"deterministic");
    auto change=isolation_edit(brief,now,plan.at(1)).at(0);
    s.check(change==Json{{"path",path},{"old","int fee = 0;"},{"new","int fee = 5;"}},"unchanged-line-endings");
    s.check(isolation_plan(brief,brief.files).empty(),"unchanged");
    for(auto key:{"length","count","start","initial"}){
        auto bad=plan[0];bad[key]=-1;
        s.rejects([&](){isolation_edit(brief,now,bad);},key);
    }
    auto bad=plan[0];bad["path"]="notes";
    s.rejects([&](){isolation_edit(brief,now,bad);},"no-record-rewrites");
    bad=plan[0];bad["whole"]=true;
    s.rejects([&](){isolation_edit(brief,now,bad);},"not-whole");
    now[path]=draft+draft;
    s.check(isolation_plan(brief,now).empty(),"ambiguous");
    now[path]="int fee = 5;\r\nint scaleForRegionalOrders = 0;\r\n";
    s.check(isolation_plan(brief,now).empty(),"moved");
    brief.files[path]="let dépôtBrut = 42";
    now[path]="let dépôtBrut = 41";
    auto uni=isolation_plan(brief,now);
    s.check(uni.size()==1&&isolation_edit(brief,now,uni.at(0))[0].at("new")==brief.files[path],"utf8-no-newline");
    brief.outputs["src/other.cpp"]="source";
    brief.files["src/other.cpp"]="int reserved = 123;";
    now["src/other.cpp"]="int next = 11;";
    auto multi=isolation_plan(brief,now);
    s.check(multi.size()==3&&flag(multi[1],"whole")&&flag(multi[2],"whole"),"multi-file");
    auto full=isolation_edit(brief,now,multi[2]).at(0);
    s.check(full.at("content")==brief.files.at(text(full,"path")),"whole-source");
}

void exercise(test::Suite& s){
    Project p;
    p.origin=sha("unit");p.kind="project";
    auto& b=p.brief;
    b.id="rate";b.stack="cpp";b.files={{path,seed}};b.outputs={{path,"source"}};
    b.request="Restore the regional scale to eight.";
    b.contract="Leave the original fee unchanged.";
    auto unit=[](const string& id){return Json{{"id",id},{"cases",Json::array({Json{
        {"input",Json::array({"rate"})},{"expected",Json::array({"45"})}}})}};};
    p.visible=Json::array({unit("rate"),unit("cost")});
    p.hidden=Json::array({unit("private-calculation")});
    p.seal(s.env);
    int visits=0,audits=0;
    bool broken=false,drop=false,fail=false;
    p.checker=[&](const Json& files,bool audit){
        if(audit)++audits;else ++visits;
        auto& src=text(files,path);
        if(audit)return open_receipt(p.spec,files,Json{{"holdout-1",src==correct}},true);
        bool has_scale=src.find("= 8;")!=string::npos;
        bool has_fee=src.find("= 5;")!=string::npos;
        auto r=open_receipt(p.spec,files,Json{{"rate",has_scale},{"cost",has_fee&&has_scale&&!fail}},false);
        if(!drop||!has_fee)r["observed"]=Json::array({Json{{"id","constant"},{"ok",true}}});
        r["note"]="Open scale and fee checks.";
        if(broken)r["fresh"]=true;
        return r;
    };
    auto opts=s.opts;opts.assure=true;
    Inference offline;
    auto prepare=[&](const fs::path& dir){
        test::Script init({test::plan,answer});
        opts.can_start=[&](){return init.requests.size()<2;};
        auto t=play(s.env,p,dir,opts,init.client());
        s.check(num(t["tests"],"passed")==1&&!flag(t["tests"],"pass"),"incomplete");
        Journal journal(s.env,dir);
        Turn turn{s.env,p,dir,opts,offline,journal,t};
        t["investigated"].push_back(t.at("problem").at("key"));
        t["stalled"]=true;
        s.check(turn.handoff(),"recover");
        turn.close_handoff("recover",true);
        t["stalled"]=true;
        s.check(turn.handoff(),"search");
        turn.save();
        test::Script responses({skip,skip});
        opts.can_start=[&](){return responses.requests.size()<2;};
        auto after=play(s.env,p,dir,opts,responses.client());
        opts.can_start=[](){return true;};
        s.check(has(after.at("repairSearch"),"isolation")&&after.at("files")==t.at("files"),"ready");
        return after;
    };
    const auto dir=s.dir/"checkpoint";
    auto start=prepare(dir);
    s.check(num(stats(start).at("isolating"),"total")==2,"planned-steps");
    auto count=visits;
    opts.can_start=[&](){return visits==count;};
    auto pending=play(s.env,p,dir,opts,offline);
    s.check(visits==count+1&&num(stats(pending),"sourceProbes")==1&&num(pending,"calls")==4&&
        !flag(pending,"submitted")&&pending.at("files")==start.at("files"),"checkpoint-no-change");
    s.rejects([&](){grade(s.env,p,dir,opts);},"unfrozen");
    {
        auto check=[&](Json sample,auto run){
            Journal log(s.env,dir);
            Turn turn{s.env,p,dir,opts,offline,log,sample};
            run(turn);
        };
        check(pending,[&](Turn& t){
            s.rejects([&](){t.branch_action(choose,"choose");},"early-choice");
            s.rejects([&](){t.branch_action(choose,"isolate");},"no-agent-as-probe");
        });
        auto verify=[&](Json bad,const string& name){
            check(bad,[&](Turn& t){s.rejects([&](){t.isolate();},name);});
        };
        auto invalid=pending;
        invalid["repairSearch"]["isolation"]["plan"]=sha("other");
        verify(invalid,"scope-plan");
        invalid=pending;invalid["repairSearch"]["isolation"]["attempts"][0]["start"]=99;
        verify(invalid,"receipt-change");
        invalid=pending;invalid["repairSearch"]["isolation"]["seed"]=sha("modified");
        verify(invalid,"scope-seed");
        invalid=pending;invalid["tests"]["passed"]=2;
        verify(invalid,"scope-checks");
        invalid=pending;invalid["files"][path]=correct;
        verify(invalid,"scope-files");
        broken=true;verify(pending,"audit-never-used");broken=false;
    }
    count=visits;
    opts.can_start=[&](){return visits==count;};
    auto second=play(s.env,p,dir,opts,offline);
    auto& search=second.at("repairSearch");
    s.check(visits==count+1&&search["proposals"].size()==3&&num(stats(second),"sourceProbes")==2&&
        flag(search["isolation"],"complete")&&second.at("files")==start.at("files")&&audits==0,"resumed-once");
    s.check(text(search.at("proposals")[2],"role")=="isolate"&&
        text(search.at("proposals")[2]["changes"][0],"new")=="int fee = 5;","minimal-improvement");
    {
        Journal log(s.env,dir);
        auto saved=second;
        Turn t{s.env,p,dir,opts,offline,log,saved};
        saved["context"].push_back({{"action","choose"},{"archived",Json::array({"input"})}});
        s.rejects([&](){t.branch_action(choose,"choose");},"partial-refusal");
        saved["context"].back()["archived"]=arr();
        fail=true;
        s.rejects([&](){t.branch_action(choose,"choose");},"must-repeat");
        fail=false;
        saved["repairSearch"]["isolation"]["attempts"][1]["receipt"]=sha("changed");
        s.rejects([&](){t.branch_action(choose,"choose");},"bound-proposal");
    }
    opts.can_start=[](){return true;};
    test::Script end({choose,test::pass,test::done,coverage});
    auto t=play(s.env,p,dir,opts,end.client());
    s.check(end.requests.size()==4&&text(end.requests[0],"role")=="check"&&
        end.requests[0].dump().find("private-calculation")==string::npos,"separate-choice");
    s.check(flag(t,"submitted")&&t["files"][path]==correct&&num(t,"edits")==2&&
        num(t,"calls")==8&&num(stats(t),"sourceProbes")==2&&audits==0,"verified");
    auto v=grade(s.env,p,dir,opts);
    s.check(text(v.at("gate"),"action")=="accept"&&audits==1&&num(v,"sourceProbes")==2,"independent-check");
    for(string key:{"declined","no-gain","lost-observation","wrong-number"}){
        auto d=s.dir/key;
        auto before=prepare(d);
        Json decision=key=="wrong-number"?Json{{"choose",4},{"reason","absent"}}:Json{{"discard","other work might regress"}};
        fail=key=="no-gain";drop=key=="lost-observation";
        test::Script disallow({decision});
        auto after=play(s.env,p,d,opts,disallow.client());
        s.check(disallow.requests.size()==size_t(!fail&&!drop)&&text(after,"stop")=="stalled"&&!flag(after,"submitted")&&
            after.at("files")==before.at("files")&&num(stats(after),"sourceProbes")==2,"non-accept-"+key);
        fail=false;drop=false;
    }
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        matching(s);exercise(s);
        std::cout<<s.passed<<" source isolation checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
