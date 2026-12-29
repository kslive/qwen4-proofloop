#include "script.hpp"
using namespace proof;
namespace {
const auto ready=parse(R"({"decision":"ready","items":[
    {"ids":["R1","C1","F1"],"path":"one.txt","quote":"Cedar","why":"Correct first name."},
    {"ids":["F2"],"path":"two.txt","quote":"Pine","why":"Correct second name."}]})");
const auto source=parse(R"({"source":"request","quote":"in that order"})");
Json design(){
    auto eq=Json{{"view","whole"},{"expect","same"},{"why","The first line must match regardless of case."},{"citation",source},
        {"left","SELECT lower(content) FROM files WHERE path='one.txt'"},
        {"right","SELECT substr(content,1,5) FROM files WHERE path='trees'"}};
    auto ne=eq;
    ne["right"]="SELECT lower(content) FROM files WHERE path='two.txt'";
    ne["expect"]="different";ne["why"]="The two trees differ.";
    return {{"pairs",Json::array({eq,ne})}};
}
Json sealed(const Project& p,Json op){
    Json plan={{"spec",p.spec},{"response",op}};
    plan["receipt"]=fingerprint(plan);
    return plan;
}
void shapes(test::Suite& s){
    auto p=test::example(s.env);
    auto b=p.brief;
    auto d=design();
    s.check(same(relation_design(b,d),d),"valid");
    auto skip=Json{{"none","The task has no observable transformation."}};
    s.check(same(relation_design(b,skip),skip),"explicit-abstention");
    for(auto raw:{R"({})",R"({"pairs":[]})",R"({"none":""})",R"({"none":"skip","pairs":[]})"})
        s.rejects([&](){relation_design(b,parse(raw));},"empty-hypothesis");
    for(auto raw:{R"({"view":"all"})",R"({"expect":"similar"})",R"({"left":12})",R"({"why":""})",R"({"left":true})",
                 R"({"at":42})",R"({"at":"foo"})",R"({"at":"/x~9"})",R"({"citation":{"source":"request","quote":"guessed"}})",
                 R"({"citation":{"source":"one.txt","quote":"Cedar"}})",R"({"change":"one.txt"})"}){
        auto bad=d;bad["pairs"][0].update(parse(raw));
        s.rejects([&](){relation_design(b,bad);},"unsupported-hypothesis");
    }
    auto same_one=d;same_one["pairs"][0]["right"]=same_one["pairs"][0]["left"];
    s.rejects([&](){relation_design(b,same_one);},"identical-inputs");
    auto repeated=d;
    repeated["pairs"][1]=repeated["pairs"][0];repeated["pairs"][1]["expect"]="different";
    s.rejects([&](){relation_design(b,repeated);},"duplicate");
    repeated["pairs"][1]["left"].swap(repeated["pairs"][1]["right"]);
    s.rejects([&](){relation_design(b,repeated);},"swapped");
    auto a=parse(R"([0,{"a/":{"~":["needle","foo"]}}])");
    auto z=a;z[0]=1;
    auto pair=d.at("pairs")[0];
    auto check=[&](const Json& l,const Json& r,const char* status){
        s.check(text(compare_observations(pair,l,r),"status")==status,status);
    };
    check(a,z,"conflict");pair["view"]="last";check(a,z,"consistent");check(a,arr(),"unavailable");
    pair["at"]="/a~1/~0/0";check(a,z,"consistent");
    z[1]["a/"]["~"][0]="other";
    check(a,z,"conflict");pair["expect"]="different";check(a,z,"consistent");
    pair["at"]="/a~1/~0/00";check(a,z,"unavailable");
    pair["at"]="/missing";check(a,z,"unavailable");
    for(string target:{"cpp","kt","swift"}){
        b.stack=target;
        s.rejects([&](){relation_design(b,d);},"reject-query-as-program");
        auto fn=d.at("pairs")[0];fn["left"]=Json::array({"a"});fn["right"]=Json::array({"b"});
        auto shaped=Json{{"pairs",Json::array({fn})}};
        s.check(same(relation_design(b,shaped),shaped),"typed-tape");
        shaped["pairs"][0]["left"].push_back(42);
        s.rejects([&](){relation_design(b,shaped);},"reject-invalid-tape");
    }
}
void flow(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.assure=true;opts.relations=true;
    auto dir=s.dir/"checkpoint";
    auto d=design();
    auto solution=test::solve;solution["done"]="private-author-detail";
    auto hypothesis=d;hypothesis["pairs"][0]["why"]="private-design-detail";
    test::Script tape({test::plan,solution,hypothesis,test::pass,ready});
    opts.can_start=[&](){return tape.requests.size()<3;};
    auto pause=play(s.env,p,dir,opts,tape.client());
    s.check(has(pause,"relationPlan")&&!has(pause,"relationReport")&&!flag(pause,"frozen"),"stop-after-design");
    auto blinded=tape.requests.at(2).dump();
    s.check(text(tape.requests.at(2),"role")=="check"&&blinded.find("cedar")!=string::npos,"read-contract-inputs");
    for(string bad:{"Cedar","Pine","protected-first","private-author-detail","ambiguous order"})
        s.check(blinded.find(bad)==string::npos,"blind-to-edits");
    auto no_checks=opts;no_checks.relations=false;
    s.rejects([&](){play(s.env,p,dir,no_checks,tape.client());},"downgrade");
    opts.can_start=[](){return true;};
    auto t=play(s.env,p,dir,opts,tape.client());
    s.check(flag(t,"submitted")&&flag(t,"frozen")&&num(t,"calls")==5&&num(t,"edits")==1,"resume");
    s.check(tape.requests.at(3).dump().find("private-design-detail")==string::npos,"positive-hypotheses-hidden-from-review");
    s.check(tape.requests.at(4).dump().find("private-design-detail")==string::npos,"independent-coverage");
    auto v=grade(s.env,p,dir,opts);
    auto counts=v.at("comparisons");
    s.check(text(v.at("gate"),"action")=="accept"&&num(counts,"planned")==2&&num(counts,"checked")==2&&
        num(counts,"unavailable")==0&&num(counts,"conflicts")==0,"verified-final-observations");
    for(string key:{"relationReport","relationPlan"}){
        auto bad=t;bad.erase(key);
        s.rejects([&](){verify_relations(p,bad);},"binding-required");
    }
    for(string path:{"/relationReport/rows/0/status","/relationReport/plan","/relationReport/spec","/relationReport/hash",
                     "/relationPlan/response/pairs/0/why","/review/relationReceipt","/relationPlan/contract","/relationPlan/receipt"}){
        auto bad=t;bad[Json::json_pointer(path)]="tampered";
        s.rejects([&](){verify_relations(p,bad);},"changed-observation");
    }
    auto response=test::make_reply(tape.requests.at(2),d);
    s.rejects([&](){verify_relation_call(t,t.at("meter")[2],response);},"changed-reply");
    auto abstain=Json{{"none","No distinct pair justified."}};
    test::Script skip({test::plan,solution,abstain,test::pass,ready});
    auto empty=play(s.env,p,s.dir/"abstain",opts,skip.client());
    s.check(flag(empty,"frozen")&&num(relation_counts(empty),"planned")==0,"abstention-not-a-pass-count");
    auto block=opts;block.assure=false;
    s.rejects([&](){play(s.env,p,s.dir/"no-authority",block,skip.client());},"requires-assurance");
    block=opts;block.worker=true;
    s.rejects([&](){play(s.env,p,s.dir/"child",block,skip.client());},"no-recursive-design");
}
void objections(test::Suite& s){
    auto p=test::example(s.env);
    auto opts=s.opts;opts.assure=true;opts.relations=true;
    auto d=design();
    d["pairs"][1]["expect"]="same";
    auto unavailable=d.at("pairs")[0];
    unavailable["right"]="SELECT content FROM files WHERE 0";
    unavailable["left"]="SELECT path FROM files WHERE 0";
    d["pairs"].push_back(unavailable);
    auto pass=test::pass;
    pass["resolutions"]=Json::array({
        Json{{"id","P2"},{"why","The input names are different."},{"citation",source}},
        Json{{"id","P3"},{"why","The two queries exclude every row."},{"citation",source}}
    });
    auto incomplete=pass;incomplete["resolutions"].erase(incomplete["resolutions"].begin());
    auto invented=pass;invented["resolutions"][0]["citation"]["quote"]="made up";
    auto forged=pass;forged["resolutions"][0]["id"]="P3";
    test::Script tape({test::plan,test::solve,d,test::pass,incomplete,pass,ready});
    auto dir=s.dir/"conflict";
    auto t=play(s.env,p,dir,opts,tape.client());
    s.check(num(t,"formatErrors")==2&&num(t,"edits")==1&&flag(t,"frozen"),"cannot-ignore-conflict");
    const auto& observed=t.at("relationReport");
    s.check(text(observed.at("rows")[1],"status")=="conflict"&&text(observed.at("rows")[2],"reason")=="two-empty-results","no-empty-match");
    for(size_t n=3;n<6;n++){
        auto input=tape.requests.at(n).dump();
        s.check(input.find("P2")!=string::npos&&input.find("P3")!=string::npos&&input.find("two-empty-results")!=string::npos,"evidence-present");
    }
    for(auto invalid:{invented,forged,incomplete,test::pass})
        s.rejects([&](){check_relation_review(p.brief,t,invalid);},"needs-grounded-answer");
    auto v=grade(s.env,p,dir,opts);
    s.check(text(v.at("gate"),"action")=="accept"&&num(v["comparisons"],"unavailable")==1&&
        num(v["comparisons"],"conflicts")==1&&num(v["comparisons"],"checked")==2,"resolved-not-erased");
    auto off=t;off["relations"]=false;
    s.rejects([&](){check_relation_review(p.brief,off,pass);},"no-inert-resolution");
    auto blocked=design();
    blocked["pairs"][0]["right"]="DELETE FROM files";
    auto rejected=run_relations(s.env,p,t.at("files"),sealed(p,blocked));
    s.check(text(rejected.at("rows")[0],"status")=="unavailable"&&text(rejected.at("rows")[1],"status")=="consistent","isolate-invalid-query");
    auto bad=sealed(p,d);bad["response"]=design();
    s.rejects([&](){run_relations(s.env,p,t.at("files"),bad);},"proposal-changed-after-submission");
    // Open tests intentionally do not cover the second output here.
    p.visible.erase(p.visible.begin()+1);p.seal(s.env);
    auto wrong=test::solve;wrong["changes"][1]["content"]="Cedar";
    auto issue=Json{{"verdict","issue"},{"evidence","The same tree appears twice."}};
    auto fix=parse(R"({"changes":[{"path":"two.txt","content":"Pine"}],"run":true,"done":"fixed"})");
    test::Script repair({test::plan,wrong,design(),issue,fix,test::pass,ready});
    auto corrected=play(s.env,p,s.dir/"repair",opts,repair.client());
    s.check(num(corrected,"edits")==2&&flag(corrected,"submitted")&&num(relation_counts(corrected),"conflicts")==0,"invalidate-on-edit");
    s.check(repair.requests[3].dump().find("leftSample")!=string::npos&&
        repair.requests[5].dump().find("leftSample")==string::npos,"rerun-fixed-hypotheses");
    s.check(text(grade(s.env,p,s.dir/"repair",opts).at("gate"),"action")=="accept","new-revision-accepted");
}
#ifdef __APPLE__
void native(test::Suite& s){
    auto dir=s.dir/"tape";private_dir(dir);
    auto spec=parse(R"({"format":"proofloop/1","synthetic":true,"id":"echo","stack":"cpp","request":"Echo in that order.",
        "contract":"Preserve all items.","inputs":["sample.txt"],"outputs":{"src/echo.cpp":"source"},
        "checks":[{"id":"one","cases":[{"input":["x"],"expected":["x"]}]}],
        "audit":[{"id":"hold","cases":[{"input":["a","b"],"expected":["a","b"]}]}]})");
    write_json(dir/"proofloop.json",spec);durable(dir/"sample.txt","z",false);
    auto cpp=load_project(s.env,dir);
    Json files={{"src/echo.cpp","#include <vector>\n#include <string>\nstd::vector<std::string> simulate(const std::vector<std::string>& v){if(v.front()==\"SILENT\")return {};return v;}\n"}};
    auto pair=design().at("pairs")[0];
    pair["left"]=Json::array({"a","b"});pair["right"]=Json::array({"c","b"});pair["view"]="last";
    auto full=pair;full["view"]="whole";full["expect"]="different";
    auto unavailable=pair;unavailable["left"]=Json::array({"SILENT"});
    auto op=Json{{"pairs",Json::array({pair,full,unavailable})}};
    auto observed=run_relations(s.env,cpp,files,sealed(cpp,op));
    auto& rows=observed.at("rows");
    s.check(rows.size()==3&&text(rows[0],"status")=="consistent"&&text(rows[1],"status")=="consistent"&&
            text(rows[2],"status")=="unavailable","real-compiled-program");
    files["src/echo.cpp"]="malformed\n";
    auto fail=run_relations(s.env,cpp,files,sealed(cpp,op));
    for(auto& row:fail.at("rows"))s.check(text(row,"status")=="unavailable","compile-failure-not-consistent");
}
#endif
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        shapes(s);
        if(s.env.calculator){flow(s);objections(s);}
#ifdef __APPLE__
        native(s);
#endif
        std::cout<<s.passed<<" independent comparison assertions passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
