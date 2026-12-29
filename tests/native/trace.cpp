#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto trace=parse(R"({"input":["a","b","c","d","e"]})");
    auto plan=trace_batch("cpp",trace);
    s.check(plan.at("samples").size()==5&&plan.at("samples").front()==Json::array({"a"})&&
        plan.at("samples").back()==trace.at("input"),"full-input-preserved");
    auto old=parse(R"({"ok":true,"outputs":[[],[1],[1],[2],[3]]})");
    auto current=parse(R"({"ok":true,"outputs":[[],[2],[1],[3],[5]]})");
    auto report=summarize_trace(plan,old,current);
    s.check(flag(report,"ok")&&flag(report,"repeated")&&num(report,"different")==3&&
        num(report.at("firstObserved"),"steps")==2&&num(report.at("full"),"steps")==5&&
        flag(report.at("full"),"different")&&report.at("differentRanges")==parse("[[2,2],[4,5]]"),"nonmonotone-differences");
    auto shared=current;shared["outputs"][4]=old["outputs"][4];
    auto transient=summarize_trace(plan,old,shared);
    s.check(!flag(transient.at("full"),"different")&&num(transient,"different")==2&&
        num(transient.at("firstObserved"),"steps")==2,"changed-intermediate-same-final");
    auto equal=summarize_trace(plan,old,old);
    s.check(num(equal,"different")==0&&!has(equal,"firstObserved")&&!flag(equal.at("full"),"different"),"same-sequence");
    auto bad=old;bad["outputs"].erase(bad["outputs"].begin());
    s.rejects([&](){summarize_trace(plan,old,bad);},"partial");
    auto unavailable=Json{{"ok",false},{"stage","non-repeatable-in-reversed-order"}};
    auto fail=summarize_trace(plan,unavailable,current);
    s.check(!flag(fail,"ok")&&!has(fail,"different")&&text(fail,"failed")=="original","inconclusive");
    auto trace_rn=parse(R"({"input":{"init":{"title":"First"},"ops":[["a"],["b"],["c"]]},"from":2})");
    auto rn=trace_batch("rn",trace_rn);
    s.check(rn["samples"][0]["init"]==trace_rn["input"]["init"]&&rn["samples"][0]["ops"].size()==2&&
        rn["samples"].back()==trace_rn["input"],"keeps-initial-state");
    auto js=parse(R"({"input":{"a/b":{"~":[[1],[2],[3]]},"key":97},"path":"/a~1b/~0"})");
    auto nested=trace_batch("js",js);
    s.check(nested.at("samples")[1]["a/b"]["~"]==parse("[[1],[2]]")&&num(nested["samples"][0],"key")==97,"arbitrary-sequence");
    for(auto raw:{R"({})",R"({"input":true})",R"({"input":[]})",R"({"input":["x"],"from":0})",
        R"({"input":["x"],"path":"no"})",R"({"input":["x"],"path":"/2"})",R"({"input":["x"],"path":"/0"})",
        R"({"input":["x"],"from":2})",R"({"input":["x"],"from":"1"})",R"({"input":["x"],"from":-1})",
        R"({"input":["x"],"save":"forbidden"})",R"({"input":["x"],"path":false})"}){
        s.rejects([&](){trace_batch("swift",parse(raw));},"bad-input-or-pointer");
    }
    auto single=trace;single["from"]=5;
    auto last=trace_batch("kt",single);
    s.check(last.at("samples").size()==1&&last.at("samples")[0]==trace.at("input")&&!has(last,"next"),"last-page");
    auto huge=Json{{"input",Json::array({string(540000,'x'),"b","c","d"})}};
    size_t seen=0;
    for(;;){
        auto batch=trace_batch("js",huge);
        auto& samples=batch.at("samples");
        s.check(samples.back()==huge["input"]&&num(batch,"first")==i64(seen+1),"page-keeps-full");
        for(size_t i=0;i<samples.size()-1;++i){
            ++seen;s.check(samples[i].size()==seen,"page-coverage");
        }
        if(!has(batch,"next"))break;
        huge["from"]=batch.at("next");
    }
    s.check(seen==3,"all-prefixes");
}
void program(test::Suite& s){
#ifdef __APPLE__
    auto p=test::example(s.env);
    p.brief.stack="cpp";
    string code=R"src(#include <vector>
#include <string>
std::vector<std::string> simulate(const std::vector<std::string>& v){
    return {v.back()};
}
)src";
    p.brief.files={{"src/view.cpp",code}};p.brief.outputs={{"src/view.cpp","source"}};
    auto files=p.brief.files;
    files["src/view.cpp"]=R"src(#include <vector>
#include <string>
std::vector<std::string> simulate(const std::vector<std::string>& v){
    return {v.back()=="r"?"red":v.back()};
}
)src";
    auto opts=s.opts;opts.assure=true;
    auto t=initial(p,opts);
    t["files"]=files;t["hash"]=fingerprint(files);
    auto dir=s.dir/"trace";Journal log(s.env,dir);Inference client;
    Turn turn{s.env,p,dir,opts,client,log,t};
    t["tests"]={{"hash",t.at("hash")},{"spec",p.spec},{"pass",true},{"sealed",true},{"fresh",false}};
    t["planOK"]=true;t["calls"]=1;
    auto saved=t;
    auto ask=parse(R"({"check":{"purpose":"Check first changed output","trace":{"input":["a","r","g","r","b"]}}})");
    auto wrong=ask;wrong["check"]["trace"]["outputs"]="other";
    s.rejects([&](){turn.apply(wrong,"review");},"write-denied");
    s.check(same(t,saved),"no-op-on-error");
    turn.apply(ask,"review");
    auto& row=t.at("inquiries").front();auto note=text(row,"observation");
    s.check(text(row,"method")=="trace"&&flag(row,"ok")&&note.find("[[2,2],[4,4]]")!=string::npos,"real-transient-difference");
    s.check(same(t.at("files"),files)&&same(t.at("tests"),saved.at("tests"))&&!has(t,"review")&&!flag(t,"submitted"),"no-implicit-result");
    s.rejects([&](){turn.apply(ask,"review");},"already-checked");
    auto stateful=files;
    stateful["src/view.cpp"]=R"src(#include <vector>
#include <string>
std::vector<std::string> simulate(const std::vector<std::string>& v){
    static int i=0;
    return {v.back()+std::to_string(++i)};
}
)src";
    auto unstable=trace_changes(s.env,p,stateful,ask.at("check").at("trace"));
    s.check(!flag(unstable,"ok")&&text(unstable,"stage")=="non-repeatable-in-reversed-order"&&
        text(unstable,"failed")=="candidate"&&!has(unstable,"full"),"order-sensitive-probe");
#else
    (void)s;
#endif
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);program(s);
        std::cout<<s.passed<<" trace assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
