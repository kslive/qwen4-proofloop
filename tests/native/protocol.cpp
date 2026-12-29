#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto p=test::example(s.env);
    auto run=[&](string name,vector<Json> tape,string expected,string arm="full"){
        auto opts=s.opts;opts.arm=arm;
        auto dir=s.dir/name;
        test::Script model(std::move(tape));
        auto t=play(s.env,p,dir,opts,model.client());
        auto r=grade(s.env,p,dir,opts);
        s.check(num(t,"calls")==i64(model.requests.size())&&Journal(s.env,dir).previous==t,"evidence-"+name);
        s.check(text(r.at("gate"),"action")==expected,"verdict-"+name);
        if(name=="resolved"){
            s.check(num(t,"formatErrors")==1&&num(t,"edits")==1&&num(t,"calls")==7,"single-rebuttal");
            s.check(text(model.requests[5],"user").find("Titles are capitalized")!=string::npos,"fresh-review");
        }
        if(expected=="reject")s.check(text(t,"stop")=="stalled","stop-"+name);
    };
    auto write=test::solve;write.erase("done");
    auto risk=parse(R"({"verdict":"issue","evidence":"case differs from input"})");
    auto rebuttal=parse(R"({"rebuttal":"Titles are capitalized by the contract."})");
    run("resolved",{test::plan,write,risk,test::done,rebuttal,test::pass,test::done},"accept");
    vector<Json> rejected{test::plan,write,risk,rebuttal,risk};
    for(int i=0;i<10;i++)rejected.push_back(test::done);
    run("unresolved",rejected,"reject");
    vector<Json> loop;
    for(int i=0;i<25;i++){
        auto wrong=write;
        wrong["changes"][0]["content"]=i%2?"Elm":"Fir";
        loop.push_back(wrong);
    }
    run("control",loop,"reject","control");
    loop.insert(loop.begin(),test::plan);
    run("switch",loop,"reject");

    auto t=initial(p,s.opts);
    auto dir=s.dir/"edits";private_dir(dir);
    Journal log(s.env,dir);
    Inference offline;
    Turn turn{s.env,p,dir,s.opts,offline,log,t};
    auto baseline=t.at("files");
    for(auto raw:{R"({"changes":[{"path":"one.txt","content":"Cedar"},{"path":"trees","content":"bad"}]})",
                  R"({"changes":[{"path":"../other","content":"bad"}]})",
                  R"({"changes":[{"path":"one.txt","content":"Cedar","new":"bad"}]})",
                  R"({"checks":[true],"submitted":true})",
                  R"({"changes":[{"path":"two.txt","old":"absent","new":"Fir"}]})",
                  R"({"read":["constructor"]})",R"({"read":["unknown"],"run":true})",
                  R"({"run":"yes"})",R"({"done":""})",R"({"done":"ready","query":"SELECT 1"})"}){
        s.rejects([&](){turn.apply(parse(raw),"work");},"invalid-operation");
        s.check(t.at("files")==baseline&&!flag(t,"submitted")&&!flag(t,"pendingRun"),"atomic");
    }
    turn.apply(parse(R"({"read":"*"})"),"work");
    auto q=turn.question("work");
    s.check(text(q.request,"user").find("cedar")!=string::npos,"context-shows-requested-source");
    turn.apply(parse(R"({"changes":[{"path":"one.txt","content":"aaabc"}]})"),"work");
    s.rejects([&](){
        turn.apply(parse(R"({"changes":[{"path":"one.txt","old":"aa","new":"x"}]})"),"work");
    },"ambiguous-overlap");
    s.check(t.at("files")["one.txt"]=="aaabc","no-partial-patch");
    turn.apply(parse(R"({"changes":[{"path":"one.txt","old":"aaa","new":"d"},{"path":"one.txt","old":"db","new":"e"}]})"),"work");
    s.check(t.at("files")["one.txt"]=="ec","ordered-patch");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" protocol checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
