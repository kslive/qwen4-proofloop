#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    const auto& env=s.env;
    auto first=s.dir/"operator";private_dir(first);
    auto manifest=parse(R"({
        "format":"proofloop/1","synthetic":true,"id":"river",
        "request":"Reconcile the records and note the verified count.",
        "contract":"Preserve every verified entry in source order.",
        "inputs":["evidence.json","rules.txt"],
        "outputs":{"table.json":"json","count.txt":"text"},
        "checks":[{"id":"one","path":"count.txt","equals":"2"}],
        "audit":[{"id":"private-check","path":"table.json","equals":{"kept":["first","second"],"note":"hidden-marker"}}],
        "probes":[{"from":"evidence.json","select":"/a~1b/~0pointer","path":"table.json","at":"/kept/1"},
                  {"from":"rules.txt","path":"count.txt"}]
    })");
    durable(first/"evidence.json",R"({"a/b":{"~pointer":[5,8]}})",false);
    durable(first/"rules.txt","Count verified entries.",false);
    write_json(first/"proofloop.json",manifest);
    auto p=load_project(env,first);
    s.check(p.forecastable()&&p.required.size()==2&&p.final_checks.size()==1,"prompt-available");
    auto files=p.brief.files;
    files["count.txt"]="2";
    auto missed=p.evaluate(env,files);
    s.check(!flag(missed,"pass")&&!has(missed,"probeResults")&&text(missed,"note").find("missing-probe-location")!=string::npos,"missing-output");
    files["table.json"]=R"({"kept":["first","answer-only"],"note":"sealed-file-marker"})";
    auto local=p.evaluate(env,files);
    auto audit=p.evaluate(env,files,true);
    auto q=p.claims(files,local);
    s.check(flag(local,"pass")&&has(local,"probeResults")&&!has(audit,"probeResults")&&!flag(audit,"pass"),"no-hidden-credit");
    s.check(q.size()==2&&q[0].expected=="answer-only"&&q[0].stimulus.at("input")==Json::array({5,8})&&q[1].expected=="2","pointer-and-document");
    auto in=stimuli(p,files,local).dump();
    s.check(in.find("answer-only")==string::npos&&in.find("sealed-file-marker")==string::npos&&
        in.find("Count verified entries.")!=string::npos&&in.find("private-check")==string::npos,"input-only");
    auto changed=local;
    changed["probeResults"]["answers"][0]="forged";
    s.rejects([&](){p.claims(files,changed);},"forged-observation");
    auto& r=changed["probeResults"];
    r["receipt"]=fingerprint(pick(r,{"spec","hash","answers"}));
    s.rejects([&](){p.claims(files,changed);},"changed-file-value");
    s.rejects([&](){p.claims(files,audit);},"no-final-reference");
    s.rejects([&](){p.claims(files,missed);},"no-stale-answers");
    auto patch=Json{{"changes",Json::array({Json{{"path","table.json"},{"content",parse(text(files,"table.json"))}},
        Json{{"path","count.txt"},{"content","2"}}})},{"run",true},{"done","summary-never-visible"}};
    auto forecast=parse(R"({"predictions":[{"value":"answer-only"},{"value":"2"}],"evidence":"Independent count and record."})");
    test::Script a({test::plan,patch,forecast,test::pass});
    const auto path=s.dir/"checks";
    auto t=play(env,p,path,s.opts,a.client());
    s.check(a.requests.size()==4&&flag(t,"submitted")&&text(t.at("forecast"),"outcome")=="agree","end-to-end");
    for(const string word:{"answer-only","sealed-file-marker","private-check","hidden-marker","summary-never-visible","probe-shape"})
        s.check(a.requests[2].dump().find(word)==string::npos,"blind-to-"+word);
    s.check(text(grade(env,p,path,s.opts).at("gate"),"action")=="reject","agreement-cannot-pass-failing-audit");
    auto changed_scope=manifest;
    changed_scope["probes"][0]["at"]="/kept/0";
    write_json(first/"proofloop.json",changed_scope);
    s.rejects([&](){p.unchanged();},"checkpoint-drift");
    auto peer=load_project(env,first);
    s.check(peer.spec!=p.spec&&peer.brief.identity()==p.brief.identity(),"bound-to-plan");
    s.rejects([&](){peer.claims(files,local);},"scope-mismatch");
    s.rejects([&](){play(env,peer,path,s.opts,Inference{});},"wrong-plan-resume");
    for(auto raw:{R"([])",R"([{"from":"table.json","path":"count.txt"}])",R"([{"from":"rules.txt","expected":1}])",
        R"([{"from":"rules.txt","path":"count.txt","at":"/0"}])",R"([{"from":"rules.txt","path":"table.json","at":"/a~2b"}])",
        R"([{"from":"rules.txt","path":"table.json","select":""}])",R"([{"from":"rules.txt","path":"bad.json"}])",
        R"([{"from":"rules.txt","path":"count.txt"},{"from":"rules.txt","path":"count.txt"}])",
        R"([{"from":"evidence.json","select":"/missing","path":"count.txt"}])",
        R"([{"from":"evidence.json","select":9,"path":"count.txt"}])",R"([{"from":"rules.txt","path":"count.txt","value":2}])"}){
        auto bad=manifest;bad["probes"]=parse(raw);
        write_json(first/"proofloop.json",bad);
        s.rejects([&](){load_project(env,first);},"reject-bad-manifest");
    }
    auto bad=manifest;bad["checks"][0]["id"]="probe-shape";
    write_json(first/"proofloop.json",bad);
    s.rejects([&](){load_project(env,first);},"reserved-check");
    bad=manifest;bad.erase("checks");bad.erase("audit");bad["format"]="proofloop/brief-1";
    write_json(first/"brief.json",bad);
    s.rejects([&](){load_project(env,first,true);},"no-model-probes");
#ifdef __APPLE__
    auto code=s.dir/"code";private_dir(code);
    auto cpp=parse(R"({"format":"proofloop/1","synthetic":true,"id":"echo","stack":"cpp","request":"Echo each item.",
        "contract":"Output a list of strings in the given order.","inputs":["examples.json"],"outputs":{"src/echo.cpp":"source"},
        "checks":[{"id":"one","cases":[{"input":["all"],"expected":["all"]}]}],
        "audit":[{"id":"hold","cases":[{"input":["two","three"],"expected":["two","three"]}]}],
        "probes":[{"from":"examples.json","select":"/0"},{"from":"examples.json","select":"/1"}]})");
    write_json(code/"examples.json",parse(R"([["first"],["second","third"]])"));
    write_json(code/"proofloop.json",cpp);
    auto cp=load_project(env,code);
    Json content={{"src/echo.cpp","#include <vector>\n#include <string>\nstd::vector<std::string> simulate(const std::vector<std::string>& lines){return lines;}\n"}};
    auto observed=cp.evaluate(env,content);
    s.check(flag(observed,"pass")&&num(observed,"count")==2,"actual-execution");
    auto answers=cp.claims(content,observed);
    s.check(answers.size()==2&&answers[1].expected==Json::array({"second","third"}),"two-code-probes");
    s.check(flag(cp.evaluate(env,content,true),"pass"),"independent-code-audit");
    auto with_output=cpp;with_output["probes"][0]["path"]="src/echo.cpp";
    write_json(code/"proofloop.json",with_output);
    s.rejects([&](){load_project(env,code);},"no-code-output-data");
    write_json(code/"proofloop.json",cpp);
    write_json(code/"examples.json",parse(R"([["first"],[false]])"));
    s.rejects([&](){load_project(env,code);},"bad-probe-input");
#endif
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" public probe assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
