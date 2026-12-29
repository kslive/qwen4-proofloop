#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto& e=s.env;
    auto opts=s.opts;auto p=test::example(e);
    auto t=initial(p,opts);Inference client;
    size_t probes=0;
    client.count=[&](const string& body){++probes;return (i64(body.size())+3)/4;};
    vector<Part> parts;
    for(int i=0;i<12;i++){
        string id="L"+std::to_string(i);
        parts.push_back({id,id+"\n"+string(510000,char('a'+i)),i==1?100:10});
    }
    const auto plan=pack(e,client,t,"policy","author","goal",parts,"LATEST CLARIFICATION",false);
    auto calls=probes;
    s.check(num(plan.receipt,"window")==1048576&&num(plan.receipt,"before")>1500000&&flag(plan.receipt,"compacted"),"automatic-compact");
    s.check(num(plan.receipt,"final")<window*6/10&&num(plan.receipt,"final")>0,"headroom");
    s.check(text(plan.request,"user").ends_with("LATEST CLARIFICATION")&&text(plan.request,"user").find(string(510000,'b'))!=string::npos,"priority");
    s.check(contains(plan.receipt.at("archived"),"L0")&&!contains(plan.receipt.at("archived"),"L1"),"named-archive");
    auto hit=pack(e,client,t,"policy","author","goal",parts,"LATEST CLARIFICATION",false);
    s.check(plan.request==hit.request&&probes==calls&&num(t.at("cache"),"hits")>0,"count-cache");
    parts[0].body[0]='X';
    auto changed=pack(e,client,t,"policy","author","goal",parts,"LATEST CLARIFICATION",false);
    s.check(probes==calls+1&&text(changed.receipt,"indexHash")!=text(hit.receipt,"indexHash"),"exact-invalidation");
    auto within=pack(e,client,t,"policy","author","goal",{{"L0","test",1}},"facts",false);
    s.check(text(within.receipt,"method")=="utf8-byte-bound"&&!flag(within.receipt,"compacted"),"small-context-no-rpc");
    auto manual=pack(e,client,t,"policy","author","goal",{{"L0","test",1}},"facts",true);
    s.check(flag(manual.receipt,"compacted")&&manual.request==within.request,"manual-compact-no-loss");
    s.rejects([&](){pack(e,client,t,"policy","author","goal",{{"L0","x",1},{"L0","y",2}},"facts",true);},"duplicate-index");
    s.rejects([&](){pack(e,{} ,t,"policy","author",string(window,'x'),{},"facts",false);},"pin-overflow");
    auto dir=s.dir/"archive";Journal log(e,dir);
    t["build"]=e.build;
    Turn turn{e,p,dir,opts,client,log,t};
    auto marker=random_id();const string needle="reopen-"+marker;
    for(size_t i=0;i<16;i++)record(t,"note",string(65000,char('a'+i))+(i==3?needle:""));
    turn.save();
    auto old=log.frame(log.seq);
    s.check(same(old,t)&&str(old.at("events")[3]["note"]).ends_with(needle),"exact-log");
    auto result=turn.apply({{"history",{{"find",marker}}}},"work");
    s.check(result.find("L3 @")!=string::npos&&result.find(needle)!=string::npos,"find-archive");
    auto page=turn.apply({{"history",{{"id","L3"},{"start",64990}}}},"work");
    s.check(page.find(needle)!=string::npos,"page");
    s.rejects([&](){turn.apply({{"history",{{"find",marker},{"offset",-1}}}},"work");},"invalid-page");
    s.rejects([&](){turn.apply({{"page",{{"path","../secret"}}}},"work");},"invalid-path");
    turn.apply({{"recall","L3"}},"work");
    auto q=turn.question("work");
    s.check(text(q.request,"user").find(needle)!=string::npos,"recalled");
    Journal competitor(e,dir);
    record(t,"inspection","new evidence");turn.save();
    s.rejects([&](){competitor.save(old);},"stale-write");
    s.rejects([&](){competitor.frame(1);},"changed-head");
    s.check(same(log.frame(1),old)&&same(log.frame(2),t),"past-frame");
    s.check(log.effect("begin","test",{{"action","test"}})=="execute"&&log.pending==1,"pending-effect");
    Journal after(e,dir);
    s.check(after.effect("begin","test",{{"action","test"}})=="reconcile","unknown-outcome-requires-check");
    s.rejects([&](){after.effect("begin","test",{{"action","different"}});},"conflicting-intent");
    s.check(after.effect("settle","test",{{"action","test"}},"confirmed",{{"fact",2}})=="confirmed"&&after.pending==0,"receipt");
    s.check(after.effect("begin","test",{{"action","test"}})=="confirmed"&&after.seq==4,"no-duplicate");
    s.rejects([&](){after.effect("settle","test",{{"action","test"}},"confirmed",{{"fact",3}});},"receipt-conflict");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" memory assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
