#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto& e=s.env;
    auto opts=s.opts;auto p=test::example(e);
    auto dir=s.dir/"basic";
    test::Script a({test::plan,test::solve,test::pass});
    auto t=play(e,p,dir,opts,a.client());
    s.check(num(t,"calls")==3&&num(t,"testRuns")==1&&flag(t,"frozen"),"frozen");
    auto v=delivery(e,p,dir,opts);
    s.check(text(v.at("gate"),"action")=="accept"&&num(v,"tokens")==21,"verified");
    s.check(read_file(dir/"delivery"/"two.txt")=="Pine","verified-export");
    for(const auto& q:a.requests)s.check(text(q,"user").find("protected-first")==string::npos,"no-audit");
    auto restore=play(e,p,dir,opts,a.client());
    s.check(same(restore,t)&&a.requests.size()==3,"no-replay");
    auto other=opts;other.forecast=false;
    s.rejects([&](){play(e,p,dir,other,a.client());},"changed-checkpoint");
    auto old=read_json(dir/"turn-2.json");
    auto fake=old;fake["result"]["text"]="forged";
    write_json(dir/"turn-2.json",fake);
    s.rejects([&](){grade(e,p,dir,opts);},"tampered-turn");
    write_json(dir/"turn-2.json",old);
    durable(dir/"delivery"/"two.txt","Other");
    s.rejects([&](){delivery(e,p,dir,opts);},"altered-export");
    auto d=s.dir/"partial";
    test::Script partial({test::plan});
    s.rejects([&](){play(e,p,d,opts,partial.client());},"simulated-crash");
    auto state=Journal(e,d).previous;
    s.check(flag(state,"waiting")&&num(state,"calls")==1,"waiting");
    test::Script resume({test::solve,test::pass});
    auto recovered=play(e,p,d,opts,resume.client());
    s.check(num(recovered,"abandoned")==1&&num(recovered,"calls")==3&&resume.requests.size()==2,"resume");
    auto another=s.dir/"persisted";
    test::Script delivered({test::plan});
    s.rejects([&](){play(e,p,another,opts,delivered.client());},"simulated-delivery");
    auto prior=Journal(e,another).previous;
    auto reply=test::make_reply(resume.requests[0],test::solve);
    auto receipt=Json{{"request",prior["context"].back()["request"]},{"result",reply}};
    bind_file(another/"turn-2.json",receipt);
    test::Script rechecked({test::pass});
    auto replayed=play(e,p,another,opts,rechecked.client());
    s.check(rechecked.requests.size()==1&&num(replayed,"calls")==3&&num(replayed,"abandoned")==0,"recover-receipt");
    auto stale=t.at("tests");stale["hash"]=sha("stale");
    s.check(text(state_gate(e,t,{{"tests",stale}}),"action")=="run","reject-stale");
    auto hidden=p;hidden.hidden[1]["equals"]="Fir";hidden.seal(e);
    test::Script cheat({test::plan,test::solve,test::pass});
    play(e,hidden,s.dir/"hidden",opts,cheat.client());
    auto rejected=delivery(e,hidden,s.dir/"hidden",opts);
    s.check(text(rejected.at("gate"),"action")=="reject"&&!present(s.dir/"hidden"/"delivery"),"failed-audit");
    auto update=p;update.brief.update="Do not append a newline.";update.seal(e);
    test::Script changed({test::done,test::plan,test::solve,test::pass});
    play(e,update,s.dir/"update",opts,changed.client());
    s.check(text(changed.requests[0],"user").find(update.brief.update)==string::npos&&
        text(changed.requests[1],"user").find(update.brief.update)!=string::npos,"clarification");
    test::Script loop({test::plan,test::read,test::read,test::read,test::read,test::read,test::read});
    auto stall=play(e,p,s.dir/"loop",opts,loop.client());
    s.check(flag(stall,"stalled")&&!flag(stall,"submitted"),"no-false-completion");
    auto control=opts;control.arm="control";
    test::Script original({test::done});
    play(e,p,s.dir/"control",control,original.client());
    s.check(text(grade(e,p,s.dir/"control",control).at("gate"),"action")=="reject","unsubstantiated");
    auto wrong=parse(R"({"changes":[{"path":"one.txt","content":"wrong"},{"path":"outside","content":"x"}]})");
    test::Script patched({test::plan,wrong,test::solve,test::pass});
    auto fix=play(e,p,s.dir/"fix",opts,patched.client());
    s.check(num(fix,"formatErrors")==1&&num(fix,"edits")==1&&text(patched.requests[2],"user").find("wrong")==string::npos,"atomic");
    auto trial=parse(R"({"trial":{"changes":[{"path":"one.txt","content":"Cedar"}]}})");
    test::Script scratch({test::plan,trial});
    auto sandbox=s.dir/"scratch";
    s.rejects([&](){play(e,p,sandbox,opts,scratch.client());},"scratch-stop");
    auto interrupted=Journal(e,sandbox).previous;
    s.check(interrupted.at("files")==p.brief.files&&has(interrupted,"candidate"),"isolated");
    auto adopt=Json{{"adopt",interrupted.at("candidate").at("id")}};
    test::Script accept({adopt,test::solve,test::pass});
    auto adopted=play(e,p,sandbox,opts,accept.client());
    s.check(num(adopted,"edits")==2&&num(adopted,"testRuns")==2,"trial-adopted");
    if(e.calculator){
        auto query=parse(R"({"query":"SELECT 'one.txt' AS path, 'Cedar' AS content UNION ALL SELECT 'two.txt','Pine'","save":["one.txt","two.txt"],"run":true})");
        auto invalid=query;invalid["query"]="SELECT 'one.txt' AS path,'bad' AS content UNION ALL SELECT 'one.txt','bad'";
        test::Script sql({test::plan,invalid,query,test::pass,test::done});
        auto result=play(e,p,s.dir/"sql",opts,sql.client());
        s.check(num(result,"formatErrors")==1&&num(result,"edits")==1&&num(result,"testRuns")==1&&
            flag(result.at("tests"),"pass"),"atomic-save-with-checks");
        auto preview=parse(R"({"query":"SELECT path AS name FROM files ORDER BY path","as":"objects","run":true})");
        auto bad=preview;bad["as"]="unexpected";
        test::Script inspect({test::plan,bad,preview,test::solve,test::pass});
        auto viewed=play(e,p,s.dir/"preview",opts,inspect.client());
        s.check(num(viewed,"formatErrors")==1&&num(viewed,"edits")==1&&num(viewed,"testRuns")==2&&
                viewed["computations"].size()==1,"preview-does-not-write");
        const auto& record=viewed["computations"][0];
        s.check(text(record,"base")==text(record,"after")&&num(record,"rows")==3,"same-revision-after-preview");
        auto without=test::solve;without.erase("done");
        test::Script submit({test::plan,without,test::pass,test::done});
        auto closed=play(e,p,s.dir/"explicit",opts,submit.client());
        s.check(text(submit.requests.back(),"user").find("These exact files passed")!=string::npos&&
            flag(closed,"submitted")&&text(closed,"stop")=="freeze","ready-submit");
    }
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" engine assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
