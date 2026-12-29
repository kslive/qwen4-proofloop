#include "script.hpp"
using namespace proof;
namespace {
void exercise(test::Suite& s){
    auto p=test::example(s.env);
    auto files=p.brief.files;
    files["one.txt"]="Cedar";files["two.txt"]="Pine";
    auto tag=p.spec,revision=fingerprint(files);
    auto done=initial(p,s.opts);
    done.update(Json{{"updated",true},{"planOK",true},{"submitted",true},{"frozen",true},
        {"files",files},{"calls",5},{"tokens",4500},{"hash",revision},
        {"tests",p.evaluate(s.env,files)},{"audit",p.evaluate(s.env,files,true)},
        {"review",{{"spec",tag},{"hash",revision},{"recorded",true},{"verdict","pass"}}}});
    auto decision=[&](const Json& state){return text(s.env.tool("controller",{"step"},state),"action");};
    auto change=[](Json state,const string& where,const Json& value){
        state[Json::json_pointer(where)]=value;return state;
    };
    auto expect=[&](Json state,string name){s.check(decision(state)==name,"expected-"+name);};
    auto deny=[&](const Json& state,string name){s.check(decision(state)!="accept","denied-"+name);};
    expect(done,"accept");
    using Mutations=vector<std::pair<string,Json>>;
    for(auto& [key,v]:Mutations{{"offline",true},{"cancelled",true},{"stalled",true},{"model","other"},
        {"synthetic",false},{"spec",""},{"hash",""},{"submitted",false},{"planOK",false},{"review",obj()},
        {"updated",false},{"finalChecks",arr()},{"required",arr()},{"tests",nullptr},{"audit",nullptr},
        {"review/verdict","issue"},{"review/verdict",""},{"tests/fresh",true},{"audit/fresh",false},
        {"review/spec",revision},{"review/recorded",false},{"review/hash",tag},{"forecastRequired",true}})
        deny(change(done,"/"+key,v),key);
    for(const string key:{"tests","audit"}){
        for(auto& [where,v]:Mutations{{"sealed",false},{"checks/0/ok",false},{"checks/0/spec",revision},
           {"checks/0/hash",tag},{"checks/0/id","other"},{"hash",tag},{"spec",revision},{"checks",arr()},
           {"pass",false},{"passed","2"},{"passed",0},{"count",nullptr},{"count",3},{"count",0}}){
            deny(change(done,"/"+key+"/"+where,v),key+"-"+where);
        }
        auto x=done;
        x[key]["checks"].erase(0);
        deny(x,key+"-short");
        auto copied=x[key]["checks"][0];
        x[key]["checks"].push_back(copied);
        deny(x,key+"-duplicate");
        x[key]["checks"].push_back(copied);
        deny(x,key+"-long");
    }
    auto progress=done;progress["frozen"]=false;
    expect(progress,"freeze");
    expect(change(progress,"/review",nullptr),"review");
    expect(change(progress,"/planOK",false),"design");
    expect(change(progress,"/updated",false),"explore");
    progress["review"]["verdict"]="issue";
    expect(progress,"repair");
    expect(change(progress,"/loop",true),"alternate");
    progress.erase("tests");progress.erase("review");progress.erase("audit");
    expect(progress,"run");
    progress["tokens"]=2000000;progress["calls"]=1045;
    expect(progress,"run");
    expect(change(progress,"/stalled",true),"stalled");
    auto candidate=done;candidate["modelChecks"]=true;
    expect(candidate,"candidate");
    const auto external=sha("independent");
    auto proof=[&](const string& id,bool held){
        return open_receipt(external,files,Json{{id,true}},held);
    };
    auto confirmed=candidate;
    confirmed["independent"]={{"contractId",done["contractId"]},{"candidate",tag},{"spec",external},{"hash",revision},
        {"bound",true},{"authority","operator"},{"required",Json::array({"open"})},{"finalChecks",Json::array({"final"})},
        {"open",proof("open",false)},{"audit",proof("final",true)}};
    expect(confirmed,"accept");
    for(auto& [where,v]:Mutations{{"contractId",revision},{"hash",tag},{"candidate",revision},{"spec",tag},
        {"authority","model"},{"bound",false},{"audit/fresh",false},{"audit/checks/0/ok",false},
        {"required",arr()},{"open/sealed",false},{"open/hash",tag},{"open/spec",tag},{"open/passed",0},
        {"open/pass",false},{"audit/count",-1},{"audit/checks/0/spec",tag},{"audit/checks/0/hash",tag},
        {"audit/checks/0/id","open"}})
        deny(change(confirmed,"/independent/"+where,v),"external-"+where);
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" gate checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
