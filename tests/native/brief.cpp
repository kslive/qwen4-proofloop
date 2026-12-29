#include "script.hpp"
using namespace proof;
namespace {
const auto proposal=parse(R"({"rules":[{"quote":"one.txt","targets":["one.txt"],"test":{"path":"one.txt","equals":"Cedar"}},{"quote":"two.txt","targets":["two.txt"],"test":{"path":"two.txt","equals":"Pine"}}]})");
const auto prediction=parse(R"({"predictions":[{"value":"Cedar"},{"value":"Pine"}],"evidence":"direct capitalization"})");
Json submit(const Json& rules){
    return {{"changes",Json::array({Json{{"path","assessment.json"},{"content",rules}}})},{"done","proposed distinct grounded criteria"}};
}
void exercise(test::Suite& s){
    auto& e=s.env;
    auto opts=s.opts;auto operator_project=test::example(e);
    auto b=operator_project;
    b.kind="brief";b.visible=b.hidden=b.required=b.final_checks=arr();b.spec="";
    auto clone=compile_assessment(e,b,proposal);
    s.check(clone.model_checks&&clone.brief.identity()==operator_project.brief.identity()&&clone.spec!=operator_project.spec,"authority");
    for(auto invalid:{parse(R"({"rules":[]})"),parse(R"({"rules":[{"quote":"one.txt","targets":["one.txt"],"test":{"path":"one.txt","equals":"Cedar"}}]})")}){
        s.rejects([&](){compile_assessment(e,b,invalid);},"uncovered");
    }
    auto fabricated=proposal;fabricated["rules"][0]["quote"]="Never present.";
    s.rejects([&](){compile_assessment(e,b,fabricated);},"forged-source");
    auto forged=proposal;forged["rules"][0]["test"]["path"]="two.txt";
    s.rejects([&](){compile_assessment(e,b,forged);},"mismatched-path");
    auto dir=s.dir/"tested";
    vector<Json> sequence{test::plan,submit(proposal),test::pass,test::plan,test::solve,prediction,test::pass};
    test::Script a(sequence);
    auto result=brief_run(e,b,dir,opts,a.client());
    s.check(num(result,"calls")==7&&!flag(result,"accepted")&&num(result,"exported")==2,"only-candidate");
    s.check(!present(dir/"work"/"delivery")&&present(dir/"work"/"candidate"),"export-boundary");
    s.check(text(a.requests[5],"user").find("Cedar")==string::npos,"blind-to-proposal");
    s.check(same(brief_run(e,b,dir,opts,a.client()),result),"repeat-no-calls");
    auto status=brief_status(e,b,dir,opts);
    s.check(same(status.at("summary"),result)&&!has(status,"independent"),"unverified-status");
    auto modified=operator_project;modified.brief.inputs["trees"]="pine\ncedar";modified.seal(e);
    s.rejects([&](){brief_verify(e,b,dir,opts,modified);},"wrong-input");
    s.check(!present(dir/"independent.json"),"no-incorrect-pin");
    auto verified=brief_verify(e,b,dir,opts,operator_project);
    s.check(flag(verified,"accepted")&&num(verified,"modelCalls")==0&&num(verified,"exported")==2,"independent");
    s.check(same(verified,brief_verify(e,b,dir,opts,operator_project)),"reverification");
    s.check(same(brief_status(e,b,dir,opts).at("independent"),verified),"status-from-journal");
    auto changed=verified;changed["accepted"]=false;
    write_json(dir/"independent-result.json",changed);
    s.rejects([&](){brief_status(e,b,dir,opts);},"tamper");
    write_json(dir/"independent-result.json",verified);
    auto work=dir/"work"/"candidate"/"two.txt";durable(work,"Cedar");
    s.rejects([&](){brief_verify(e,b,dir,opts,operator_project);},"corrupt-candidate");
    auto other=s.dir/"failed";
    test::Script second(sequence);
    brief_run(e,b,other,opts,second.client());
    auto negative=operator_project;negative.hidden[0]["equals"]="Ash";negative.seal(e);
    auto rejected=brief_verify(e,b,other,opts,negative);
    s.check(!flag(rejected,"accepted")&&!present(other/"work"/"delivery"),"failed-independent");
    s.rejects([&](){brief_verify(e,b,other,opts,operator_project);},"replace-verifier");
    if(e.calculator){
        auto weak=proposal;
        weak["rules"][0]["test"]={{"sql","SELECT 1 FROM files WHERE path='one.txt'"}};
        auto one=prediction;one["predictions"].erase(one["predictions"].begin());
        test::Script lazy({test::plan,submit(weak),test::pass,test::plan,test::solve,one,test::pass});
        auto weak_dir=s.dir/"weak";
        auto insufficient=brief_run(e,b,weak_dir,opts,lazy.client());
        s.check(text(insufficient,"reason")=="insensitive-check"&&num(insufficient,"exported")==0,"mutation-sensitivity");
        s.rejects([&](){brief_verify(e,b,weak_dir,opts,operator_project);},"insensitive");
    }
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" assessment assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
