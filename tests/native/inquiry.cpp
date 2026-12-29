#include "script.hpp"
using namespace proof;
namespace {
const auto ready=parse(R"({"decision":"ready","items":[
    {"ids":["R1","C1","F1"],"path":"one.txt","quote":"Cedar","why":"Exact first name."},
    {"ids":["F2"],"path":"two.txt","quote":"Pine","why":"Exact second name."}]})");
const auto sql=parse(R"SQL({"check":{"purpose":"independent-length-judgment","query":"SELECT SUM(length(content)) AS audit_total FROM files WHERE writable=1"}})SQL");
const auto calculation=parse(R"JSON({"check":{"purpose":"independent-length-judgment","compute":{"inputs":["one.txt","two.txt"],"source":"#include <string>\n#include <vector>\nusing namespace std;\nvector<string> calculate(const vector<string>& x){return {string(\"audit_total=\")+to_string(x.at(0).size()+x.at(1).size())};}"}}})JSON");
void no_authority(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.assure=true;
    auto t=initial(p,opts);Inference client;
    const auto dir=s.dir/"negative";
    Journal journal(s.env,dir);
    Turn turn{s.env,p,dir,opts,client,journal,t};
    s.rejects([&](){turn.apply(sql,"review");},"no-review-before-checks");
    t["planOK"]=true;
    turn.apply(test::solve,"work");turn.test();
    auto baseline=t;
    for(const string mode:{"forecast","coverage","work","design","repair"})
        s.rejects([&](){turn.apply(sql,mode);},"only-review");
    auto from_work=sql;from_work["changes"]=test::solve.at("changes");
    auto mutate=calculation;mutate["check"]["compute"]["outputs"]={"two.txt"};
    auto overrides=sql;overrides["check"]["save"]="two.txt";
    auto grant=sql;grant["verdict"]="pass";grant["evidence"]="ok";
    auto mixed=sql;mixed["check"]["inputs"]=Json::array({"a"});
    auto no_reason=sql;no_reason["check"].erase("purpose");
    auto missing=calculation;missing["check"]["compute"]["inputs"]={"../private"};
    auto payload=sql;payload["check"]["query"]="UPDATE files SET content='x'";
    auto forged=sql;forged["check"]["result"]="precomputed";
    for(auto& bad:vector<Json>{from_work,mutate,overrides,grant,mixed,no_reason,missing,payload,forged}){
        s.rejects([&](){turn.apply(bad,"review");},"strict-read-only");
        s.check(same(t,baseline),"failed-request-preserves-application");
    }
    for(const string key:{"reviewTools","assurance","guided","updated","planOK"}){
        t[key]=false;
        s.rejects([&](){turn.apply(sql,"review");},"wrong-mode");
        t=baseline;
    }
    for(const string key:{"worker","pendingRun","frozen","forecastRequired"}){
        t[key]=true;
        s.rejects([&](){turn.apply(sql,"review");},"worker-or-wrong-phase");
        t=baseline;
    }
    t["tests"]["hash"]=sha("previous");
    s.rejects([&](){turn.apply(sql,"review");},"wrong-revision");
    t=baseline;
    t["tests"]["fresh"]=true;
    s.rejects([&](){turn.apply(sql,"review");},"never-use-the-audit");
    t=baseline;
    if(!s.env.compute)s.rejects([&](){turn.apply(calculation,"review");},"no-computation");
    if(!s.env.calculator)s.rejects([&](){turn.apply(sql,"review");},"no-query");
}
void playback(test::Suite& s,const Json& tool,const string& name){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.assure=true;opts.force_compact=true;
    test::Script tape({test::plan,test::solve,tool,test::pass,ready});
    auto client=tape.client();
    const auto dir=s.dir/name;
    opts.can_start=[&](){return tape.requests.size()<3;};
    auto t=play(s.env,p,dir,opts,client);
    s.check(num(t,"calls")==3&&flag(t,"submitted")&&!flag(t,"frozen")&&!has(t,"review")&&!has(t,"coverage")&&
        t.at("inquiries").size()==1&&t.at("computations").empty(),"question-cannot-pass-review");
    auto observation=t.at("inquiries").at(0);
    s.check(flag(observation,"ok")&&text(observation,"observation").find("audit_total")!=string::npos&&
        text(observation,"observation").find("9")!=string::npos,"real-tool-observation");
    s.check(text(state_gate(s.env,t),"action")=="review","another-opinion-required");
    s.check(num(t,"edits")==1&&flag(t.at("tests"),"pass")&&!has(t,"candidate")&&!has(t,"excerpt"),"unchanged-host");
    s.rejects([&](){grade(s.env,p,dir,opts);},"no-export-after-observation");
    auto blind=opts;blind.review_tools=false;
    s.rejects([&](){play(s.env,p,dir,blind,client);},"cannot-switch-capability");
    s.check(tape.requests.size()==3,"no-model-replay");
    Journal journal(s.env,dir);
    auto replay=t;
    Turn view{s.env,p,dir,opts,client,journal,replay};
    auto duplicate=tool;duplicate["check"]["purpose"]="reworded";
    s.rejects([&](){view.apply(duplicate,"review");},"do-not-repeat-command");
    s.check(same(t,replay),"deduplication-has-no-side-effects");
    auto show=[&](const string& mode){return view.question(mode).request.dump();};
    auto needle="independent-length-judgment";
    for(const string mode:{"work","coverage","design","alternate"})
        s.check(show(mode).find(needle)==string::npos,"private-review-context");
    replay["edits"]=num(replay,"edits")+2;
    s.check(show("review").find(needle)==string::npos,"restored-content-needs-fresh-review");
    replay=t;replay["reconsider"]={{"hash",t.at("hash")}};
    s.check(show("review").find(needle)==string::npos,"new-context-after-challenge");
    replay=t;
    view.apply({{"verdict","issue"},{"evidence","check both occurrences"}},"review");
    s.check(!flag(replay,"submitted")&&text(state_gate(s.env,replay),"action")=="repair","review-can-still-reject");
    auto tick=t.at("meter").back();
    auto answer=read_json(dir/"turn-3.json").at("result");
    for(const string key:{"scope","request","receipt","revision","result","call","observation","question","key"}){
        auto bad=t;bad["inquiries"][0][key]="different";
        s.rejects([&](){verify_inquiries(bad);},"protected-check-fields");
    }
    auto bad=t;bad["inquiries"]=arr();
    s.rejects([&](){verify_inquiry_call(bad,tick,answer);},"omitted-observation");
    auto fake=answer;fake["role"]="author";
    s.rejects([&](){verify_inquiry_call(t,tick,fake);},"wrong-source");
    fake=answer;fake["text"]=duplicate.dump();
    s.rejects([&](){verify_inquiry_call(t,tick,fake);},"altered-inquiry");
    opts.can_start=[](){return true;};
    auto done=play(s.env,p,dir,opts,client);
    s.check(tape.requests.size()==5&&done.at("inquiries").size()==1&&num(stats(done),"inquiries")==1&&
        done.at("review").at("inquiries")==inquiry_receipts(done),"single-observation-after-restart");
    s.check(tape.requests[3].dump().find(needle)!=string::npos&&tape.requests[3].dump().find("audit_total")!=string::npos&&
        tape.requests[4].dump().find(needle)==string::npos,"observation-scoped-to-review");
    for(const auto& req:tape.requests)s.check(req.dump().find("protected-first")==string::npos,"no-audit-keys");
    auto changed=done;changed["review"]["inquiries"]=arr();
    s.rejects([&](){verify_inquiries(changed);},"verdict-bound-to-observation");
    auto v=grade(s.env,p,dir,opts);
    s.check(text(v.at("gate"),"action")=="accept"&&num(v,"inquiries")==1,"accepted-after-actual-review");
}
void progress(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.assure=true;
    vector<Json> sequence={test::plan,test::solve};
    for(int k=1;k<=5;k++){
        auto step=sql;
        step["check"]["query"]="SELECT substr(content,1,"+std::to_string(k)+") AS first FROM files WHERE path='one.txt'";
        sequence.push_back(step);
    }
    auto issue=parse(R"({"verdict":"issue","evidence":"Check if the first letter should be uppercase."})");
    auto rebuttal=parse(R"({"rebuttal":"The contract explicitly requests capitalization."})");
    sequence.push_back(issue);
    sequence.push_back(rebuttal);
    sequence.push_back(sequence.at(2));
    sequence.push_back(test::pass);
    sequence.push_back(test::done);
    sequence.push_back(ready);
    test::Script tape(sequence);
    auto dir=s.dir/"progress";
    auto t=play(s.env,p,dir,opts,tape.client());
    s.check(num(t,"calls")==i64(sequence.size())&&num(t,"formatErrors")==0&&field(t,"recoveries").empty()&&
        t.at("inquiries").size()==6&&t.at("review").at("inquiries").size()==1,"distinct-observations-advance");
    s.check(text(t.at("inquiries").at(0),"scope")!=text(t.at("inquiries").at(5),"scope")&&
        t.at("inquiries")[0]["result"]==t.at("inquiries")[5]["result"],"rebuttal-has-own-observations");
    s.check(tape.requests.at(9).dump().find("independent-length-judgment")==string::npos,"no-prior-review-traces");
    auto v=grade(s.env,p,dir,opts);
    s.check(text(v.at("gate"),"action")=="accept"&&num(v,"inquiries")==6,"unlimited-distinct-checks");
}
void code(test::Suite& s){
#ifdef __APPLE__
    auto p=test::example(s.env);
    p.brief.stack="cpp";
    p.brief.files={{"src/api.hpp","#include <string>\n#include <vector>\nusing Tape=std::vector<std::string>;\n"},
        {"src/main.cpp","#include \"api.hpp\"\nTape simulate(const Tape& v){return v;}\n"}};
    p.brief.outputs={{"src/api.hpp","source"},{"src/main.cpp","source"}};
    auto opts=s.opts;opts.assure=true;
    auto t=initial(p,opts);
    const auto dir=s.dir/"cpp-inquiry";Journal log(s.env,dir);Inference client;
    Turn turn{s.env,p,dir,opts,client,log,t};
    t["tests"]={{"hash",t.at("hash")},{"spec",p.spec},{"pass",true},{"sealed",true},{"fresh",false}};
    t["planOK"]=true;t["calls"]=1;
    auto ask=parse(R"({"check":{"purpose":"repeat exactly","inputs":[["alpha","omega"]]}})");
    auto bad=ask;bad["check"]["inputs"]=Json::array({"bad"});
    s.rejects([&](){turn.apply(bad,"review");},"wrong-code-input-format");
    turn.apply(ask,"review");
    auto& answer=t.at("inquiries")[0];
    s.check(flag(answer,"ok")&&text(answer,"observation").find("omega")!=string::npos&&
        same(t.at("files"),p.brief.files)&&!has(t,"review"),"checked-declared-code-in-sandbox");
#else
    (void)s;
#endif
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        no_authority(s);
        if(s.env.calculator){playback(s,sql,"database");progress(s);}
        if(s.env.compute)playback(s,calculation,"calculator");
        code(s);
        std::cout<<s.passed<<" independent review assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
