#include "script.hpp"
#include <thread>
#include <condition_variable>
using namespace proof;
namespace {
const auto dispatch=parse(R"({"delegate":[{"goal":"Create the first line","write":["one.txt"]},{"goal":"Create the second line","write":["two.txt"]}]})");
const auto first=parse(R"({"changes":[{"path":"one.txt","content":"Cedar"}],"done":"first"})");
const auto second=parse(R"({"changes":[{"path":"two.txt","content":"Pine"}],"done":"second"})");
void exercise(test::Suite& s){
    auto& e=s.env;
    auto opts=s.opts;auto p=test::example(e);
    opts.team=true;opts.parallelism=2;
    auto jobs=s.dir/"split";
    test::Script a({test::plan,dispatch,first});
    s.rejects([&](){play(e,p,jobs,opts,a.client());},"interrupted-child");
    auto pending=Journal(e,jobs).previous;
    s.check(has(pending,"batch")&&flag(pending,"waiting")&&num(pending,"calls")==1&&pending["files"]==p.brief.files,"no-partial-merge");
    const auto root=jobs/"delegates"/text(pending["batch"],"ticket");
    s.check(flag(Journal(e,root/"0").previous,"frozen")&&!flag(Journal(e,root/"1").previous,"frozen"),"first-retained");
    test::Script b({second,test::pass,test::done});
    auto complete=play(e,p,jobs,opts,b.client());
    s.check(b.requests.size()==3&&text(b.requests[0],"user").find("Create the second line")!=string::npos,"only-missing-child");
    auto v=grade(e,p,jobs,opts);
    s.check(text(v.at("gate"),"action")=="accept"&&num(v,"allCalls")==6&&num(v,"allTokens")==42,"integrated-verification");
    s.check(num(complete,"edits")==1&&num(complete,"testRuns")==1&&num(v.at("workers"),"joined")==1,"atomic");
    auto tampered=read_json(root/"0"/"turn-1.json");tampered["result"]["text"]="forged";
    write_json(root/"0"/"turn-1.json",tampered);
    s.rejects([&](){grade(e,p,jobs,opts);},"tampering");
    auto overlap=dispatch;overlap["delegate"][1]["write"][0]="one.txt";
    test::Script denied({test::plan,overlap,test::solve,test::pass});
    auto refusal=play(e,p,s.dir/"overlap",opts,denied.client());
    s.check(refusal["batches"].empty()&&num(refusal,"formatErrors")==1&&!present(s.dir/"overlap"/"delegates"),"no-conflict");
    test::Script parallel_scope({test::plan,dispatch,second,dispatch,first,second,test::pass,test::done});
    auto guarded=play(e,p,s.dir/"scope",opts,parallel_scope.client());
    auto child=Journal(e,s.dir/"scope"/"delegates"/text(guarded.at("batches")[0],"ticket")/"0").previous;
    s.check(num(child,"formatErrors")==2&&child.at("files").size()==1&&child.at("batches").empty(),"assignment-boundary");
    auto readOnly=parse(R"({"delegate":[{"goal":"audit the order","write":[]}]})");
    test::Script inspect({test::plan,readOnly,first,test::done,test::solve,test::pass});
    auto inspected=play(e,p,s.dir/"read",opts,inspect.client());
    s.check(num(inspected,"testRuns")==2&&inspected.at("batches").at(0).at("reports").at(0).at("changed").empty(),"read-only");
    test::Script solo({test::plan,dispatch,test::solve,test::pass});
    auto single=play(e,p,s.dir/"solo",s.opts,solo.client());
    s.check(num(single,"formatErrors")==1&&single.at("batches").empty(),"opt-in-only");
    test::Script stopped({test::plan,dispatch,first,test::read,test::read,test::read,test::solve,test::pass});
    auto discard=play(e,p,s.dir/"discard",opts,stopped.client());
    s.check(text(discard.at("batches").at(0).at("decision"),"action")=="discard"&&num(discard,"edits")==1,"discard-incomplete");
    std::mutex mutex;
    std::condition_variable cv;
    size_t waiting=0;
    Inference live;
    live.slots=2;
    live.ask=[&](const Json& q){
        const auto& role=text(q,"role");const auto& user=text(q,"user");
        if(role=="designer")return test::make_reply(q,test::plan);
        if(role=="check")return test::make_reply(q,test::pass);
        if(user.find("Your assignment")!=string::npos){
            std::unique_lock lock(mutex);
            ++waiting;cv.notify_all();
            require(cv.wait_for(lock,std::chrono::seconds(4),[&](){return waiting==2;}),"no-concurrency");
            return test::make_reply(q,user.find("Create the first line")!=string::npos?first:second);
        }
        return test::make_reply(q,user.find("Untrusted worker reports")==string::npos?dispatch:test::done);
    };
    auto concurrent=play(e,p,s.dir/"parallel",opts,live);
    s.check(waiting==2&&flag(concurrent.at("tests"),"pass"),"simultaneous-on-one-client");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" assignment assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
