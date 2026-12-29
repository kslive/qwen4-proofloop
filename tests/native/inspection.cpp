#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.force_compact=true;
    Inference client;
    auto t=initial(p,opts);
    auto dir=s.dir/"inspect";private_dir(dir);
    Journal log(s.env,dir);
    t["build"]=s.env.build;t["planOK"]=true;
    Turn turn{s.env,p,dir,opts,client,log,t};
    string large="trial-only-marker ";
    for(int k=0;k<7300;k++)large+="\xF0\x9F\x8C\x8A";
    large+=" tail-only-marker";
    auto patch=Json{{"trial",{{"changes",Json::array({Json{{"path","one.txt"},{"content",large}}})}}}};
    auto baseline=t.at("files");
    turn.experiment(patch);
    auto id=text(t.at("candidate"),"id");
    s.check(turn.pending_trial().find(id)!=string::npos&&!has(t,"trialView")&&same(baseline,t.at("files")),"unopened");
    auto unopened=stats(t);
    s.check(same(unopened.at("pendingTrial"),t.at("candidate").at("open"))&&!flag(unopened,"verified"),"scratch-only");
    string all=t.at("candidate").at("edits").dump(),seen;
    for(size_t offset=0;offset<all.size();){
        auto op=Json{{"inspect",id},{"start",offset}};
        turn.apply(op,"work");
        auto view=t.at("trialView");
        auto end=size_t(num(view,"end"));
        s.check(end>offset&&end<=all.size()&&num(view,"start")==i64(offset),"forward-progress");
        const auto page=text(t,"excerpt");
        auto body=page.substr(page.find('\n')+1);
        s.check(body==all.substr(offset,end-offset)&&!Json(body).dump().empty(),"complete-character");
        seen+=body;
        auto reply=turn.apply(op,"work");
        s.check(reply.starts_with("Already inspected")&&same(t.at("trialView"),view),"duplicate-inspection");
        if(end<all.size())s.check(turn.pending_trial().find("\"start\":"+std::to_string(end))!=string::npos,"next-page");
        offset=end;
    }
    auto summary=stats(t);
    s.check(same(summary.at("pendingTrial").at("view"),pick(t.at("trialView"),{"start","end","total"}))&&
        summary.dump().find("marker")==string::npos,"no-patch-in-status");
    s.check(seen==all&&same(t.at("files"),baseline)&&num(t,"edits")==0,"all-pages");
    auto saved=t;
    for(const auto& offset:Json::array({-1,all.size(),all.size()+2,3.8,"bad",nullptr,true})){
        s.rejects([&](){turn.apply({{"inspect",id},{"start",offset}},"work");},"invalid-page");
        s.check(same(saved,t),"invalid-page-has-no-effects");
    }
    for(const string key:{"adopt","discardTrial"}){
        s.rejects([&](){turn.apply({{key,id},{"start",0}},"work");},"no-combined-authorization");
    }
    s.rejects([&](){turn.apply({{"inspect",id},{"done","skip"}},"work");},"standalone-inspection");
    t.erase("excerpt");
    for(int i=0;i<80;i++)record(t,"note",string(4000,'x'));
    turn.save();
    auto old=Journal(s.env,dir).previous;
    Turn restored{s.env,p,dir,opts,client,log,old};
    auto next=restored.question("work");
    s.check(flag(next.receipt,"compacted")&&text(next.request,"user").find(id)!=string::npos&&
        text(next.request,"user").find("tail-only-marker")!=string::npos,"survives-compaction");
    for(const string mode:{"alternate","investigate"}){
        auto active=restored.question(mode);
        s.check(text(active.request,"user").find(id)!=string::npos,"fresh-author");
    }
    for(const string mode:{"design","review"}){
        auto q=restored.question(mode);
        s.check(q.request.dump().find(id)==string::npos&&q.request.dump().find("tail-only-marker")==string::npos,
            "no-scratch-leak");
    }
    t=saved;t["trialView"]["end"]=0;
    s.rejects([&](){turn.pending_trial();},"changed-view");
    t=saved;t["candidate"]["open"]["pass"]=true;
    s.rejects([&](){turn.pending_trial();},"tampered-result");
    s.rejects([&](){turn.apply({{"adopt",id}},"work");},"tampered-adoption");
    t=saved;
    turn.apply({{"discardTrial",id}},"work");
    s.check(!has(stats(t),"pendingTrial"),"discard-updates-status");
    s.check(!has(t,"candidate")&&!has(t,"trialView")&&turn.pending_trial().empty()&&same(t.at("files"),baseline),"dropped");
    s.rejects([&](){turn.apply({{"adopt",id}},"work");},"reject-dropped");
    turn.experiment(patch);
    turn.apply({{"inspect",id}},"work");
    turn.experiment(Json{{"trial",{{"changes",test::solve.at("changes")}}}});
    auto new_id=text(t.at("candidate"),"id");
    s.check(new_id!=id&&!has(t,"trialView"),"superseded");
    s.rejects([&](){turn.apply({{"discardTrial",id}},"work");},"stale-discard");
    turn.apply({{"inspect",new_id}},"work");
    s.check(turn.pending_trial().find("entire edit list")!=string::npos,"complete-preview");
    turn.apply({{"adopt",new_id}},"work");
    s.check(!has(stats(t),"pendingTrial")&&!flag(stats(t),"verified"),"adopt-opens-new-checks");
    s.check(flag(t,"pendingRun")&&!has(t,"trialView")&&!has(t,"candidate")&&num(t,"edits")==1&&
        !flag(t,"submitted")&&text(t.at("files"),"one.txt")=="Cedar","explicit-only");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" inspection assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
