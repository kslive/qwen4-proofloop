#include "script.hpp"
using namespace proof;

namespace {
void exercise(test::Suite& s){
    auto& e=s.env;
    auto values=Json::array({"a\tb\r\n","é🙂","","\n\n5\nword"});
    s.check(unpack_results(frame_inputs(values))==values,"exact-binary-frame");
    for(const string input:{"","2\n1\nx","1\n2\nA","01\n0\n","1\n-1\n","1\n0\nx","0\n","4097\n","1\n1\n\xff"})
        s.rejects([&](){unpack_results(input);},"malformed-results");
    s.rejects([&](){unpack_results(string("1\n1\n\0",5));},"nul-result");
    s.rejects([&](){frame_inputs(Json::array({8}));},"requires-strings");
    auto p=test::example(e);
    auto opts=s.opts;auto t=initial(p,opts);
    auto dir=s.dir/"compute";Journal log(e,dir);
    Inference offline;
    Turn turn{e,p,dir,opts,offline,log,t};
    auto op=parse(R"({"compute":{"source":"#include <string>\n#include <vector>\nusing namespace std;\nvector<string> calculate(const vector<string>& x){return x;}","inputs":["trees"]}})");
    auto hash=t["hash"];
    auto disabled=e;disabled.compute=false;
    Turn off{disabled,p,dir,opts,offline,log,t};
    s.rejects([&](){off.apply(op,"work");},"explicitly-off");
    if(!e.compute){
        s.rejects([&](){turn.apply(op,"work");},"unavailable");
        return;
    }
    auto action=[&](Json fields){auto next=op;next["compute"].update(fields);return turn.apply(next,"work");};
    for(auto fields:{
        Json{{"source",""}},Json{{"inputs","trees"}},Json{{"inputs",Json::array({"trees","trees"})}},
        Json{{"inputs",Json::array({"hidden-test"})}},Json{{"outputs",Json::array({"trees"})}},
        Json{{"outputs",Json::array({"one.txt","one.txt"})}},Json{{"outputs",Json::array({"../unknown"})}},
        Json{{"command","unlisted"}},Json{{"source","int main(){}"}}
    })s.rejects([&](){action(fields);},"shape-or-scope");
    auto mixed=op;mixed["done"]="finished";
    s.rejects([&](){turn.apply(mixed,"work");},"standalone");
    opts.worker=true;
    s.rejects([&](){turn.apply(op,"work");},"no-new-worker-capabilities");
    opts.worker=false;opts.guided=false;
    s.rejects([&](){turn.apply(op,"work");},"not-guided");
    opts.guided=true;
    auto preview=turn.apply(op,"work");
    if(!flag(t["computations"].back(),"ok"))throw Error(clip(preview,460));
    s.check(preview.find("cedar\\npine")!=string::npos&&!has(t,"candidate")&&
        t.at("files")==p.brief.files&&num(t["computations"].back(),"executions")==2,"preview-only");
    s.check(text(t.at("computations").back(),"source")==sha(text(op["compute"],"source")),"source-digest");
    auto diagnostic=action({{"source","this is not valid C++"}});
    s.check(diagnostic.find("Calculation failed")!=string::npos&&diagnostic.find(s.dir.string())==string::npos&&
        !flag(t["computations"].back(),"ok")&&!has(t,"candidate"),"safe-build-failure");
    s.rejects([&](){action({{"outputs",Json::array({"one.txt","two.txt"})}});},"wrong-output-count");
    if(e.compute_json){
        const auto src=R"cpp(#include "json.hpp"
using namespace std;
vector<string> calculate(const vector<string>&){
    nlohmann::json j={{"n",2}};
    return {j.dump()};
})cpp";
        auto json=action({{"inputs",arr()},{"source",src}});
        s.check(json.find(R"({\"n\":2})")!=string::npos,"optional-json");
    }
    const auto src=R"cpp(#include <vector>
#include <string>
#include <sstream>
using namespace std;
vector<string> calculate(const vector<string>& input){
    vector<string> out;
    istringstream lines(input.at(0));
    string w;
    while(getline(lines,w)){w[0]=char(w[0]-'a'+'A');out.push_back(w);}
    return out;
})cpp";
    auto out=action({{"outputs",Json::array({"one.txt","two.txt"})},{"source",src}});
    const auto id=text(t.at("candidate"),"id");
    s.check(string_key(id)&&out.find(id)!=string::npos&&out.find("\"pass\":true")!=string::npos,"open-before-adoption");
    s.check(t.at("files")==p.brief.files&&t["hash"]==hash&&num(t,"edits")==0&&!flag(t,"submitted"),"no-implicit-promotion");
    s.check(t.at("computations").back().at("trial")==id,"candidate-receipt");
    auto before=t;
    turn.apply({{"inspect",id}},"work");
    s.check(t["hash"]==hash&&text(t,"excerpt").find("Pine")!=string::npos,"visible-proposal");
    turn.apply({{"adopt",id}},"work");
    s.check(num(t,"edits")==1&&flag(t,"pendingRun")&&!flag(t,"submitted")&&t["files"]["two.txt"]=="Pine","explicit-promotion");
    s.rejects([&](){turn.apply({{"adopt",id}},"work");},"cannot-adopt-again");
    auto installed=t;
    t["submitted"]=true;t["pendingRun"]=false;
    t["review"]={{"verdict","issue"},{"evidence","plausible alternate"}};
    auto report=action({{"outputs",Json::array({"one.txt","two.txt"})},{"source",src}});
    auto receipt=t.at("computations").back();
    s.check(report.find("match the current bytes")!=string::npos&&flag(receipt,"matchesCurrent")&&
        num(receipt,"executions")==2&&!has(receipt,"trial")&&!has(t,"candidate"),"already-correct-result");
    s.check(!flag(t,"submitted")&&!flag(t,"pendingRun")&&text(t.at("review"),"verdict")=="issue"&&
        num(t,"edits")==1&&t["hash"]==installed["hash"]&&same(t["files"],installed["files"]),"match-not-authority");
    s.check(same(t["experiments"],installed["experiments"])&&same(t["adoptions"],installed["adoptions"]),"no-trial");
    auto identical=t;
    t["files"]["two.txt"]="Birch";t["hash"]=fingerprint(t.at("files"));
    action({{"outputs",Json::array({"one.txt","two.txt"})},{"source",src}});
    s.check(!flag(t.at("computations").back(),"matchesCurrent")&&has(t,"candidate")&&
            t["files"]["two.txt"]=="Birch","all-outputs-need-to-agree");
    auto other=t["candidate"];
    t["files"]=identical.at("files");t["hash"]=identical.at("hash");
    t["candidate"]=other;
    action({{"outputs",Json::array({"one.txt","two.txt"})},{"source",src}});
    s.check(same(t.at("candidate"),other),"independent-trial-untouched");
    s.rejects([&](){turn.apply({{"adopt",other.at("id")}},"work");},"cannot-adopt-stale-trial");
    try{check_cpp("calculate.cpp","#include <bits/stdc++.h>\n");throw Error("accepted-unsupported-header");}
    catch(const Error& ex){s.check(clean_message(ex.what()).find("individual-standard-headers")!=string::npos,"header-feedback");}
    check_cpp("calculate.cpp","// #include <bits/stdc++.h>\n");
    t=before;t["hash"]=sha("different");
    s.rejects([&](){turn.apply({{"adopt",id}},"work");},"outdated-base");
    t=before;t["candidate"]["edits"][0]["content"]="Elm";
    s.rejects([&](){turn.apply({{"adopt",id}},"work");},"changed-draft");
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" computation checks passed, sandbox "<<s.env.compute<<", JSON "<<s.env.compute_json<<"\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
