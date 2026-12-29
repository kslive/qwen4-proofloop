#include "script.hpp"
#include "estuary.hpp"
using namespace proof;
namespace {
void folio(test::Suite& s){
    auto p=example(s.env,"folio");
    auto baseline=parse(R"([ [["F4",9],["H6",27],["M7",16],["Z3",24]],
      [["A1",2],["C2",2],["F4",1],["H6",2],["M7",2],["P9",1],["Z3",2]],
      {"program":[["F4",1,9],["M7",2,16],["Z3",2,24],["H6",2,27]],"total":76} ])");
    auto pack=[](const Json& j){
        return Json{{"rights.json",j[0].dump()},{"sound.json",j[1].dump()},{"release.json",j[2].dump()}};
    };
    auto passes=[&](const Json& q,bool final){return flag(p.evaluate(s.env,pack(q),final),"pass");};
    s.check(passes(baseline,false)&&passes(baseline,true),"folio-positive");
    s.check(!flag(p.evaluate(s.env,p.brief.files,true),"pass"),"incomplete-initial");
    int escaped=0;
    for(int i=0;i<8;i++){
        auto v=baseline;auto& rows=v[2]["program"];
        switch(i){
            case 0:v[0].push_back({"A1",13});break;
            case 1:v[0][3][1]=21;break;
            case 2:v[1].erase(5);break;
            case 3:v[1][3][1]=1;rows[3][1]=1;break;
            case 4:rows.erase(0);v[2]["total"]=67;break;
            case 5:std::reverse(rows.begin(),rows.end());break;
            case 6:v[2]["total"]=77;break;
            case 7:v[2]["private"]=true;break;
        }
        s.check(!passes(v,true),"folio-mutation");escaped+=passes(v,false);
    }
    s.check(escaped>=4,"hidden-discrimination");
    s.rejects([&](){p.brief.accept("recordings.json","[]");},"scope");
}
void estuary(test::Suite& s,bool programs){
    const auto fixed=read_json("examples/estuary.json"),cases=read_json("tests/native/estuary.json");
    auto rebuilt=schedule::rebuild(fixed,unsigned(num(fixed,"seed")));
    s.check(same(fixed,rebuilt),"cpp-reproduces-integration-corpus");
    const auto& solution=cases.at("solutions");
    const auto& mutants=cases.at("mutations");
    s.check(solution.size()==3&&mutants.size()==13,"target-shape");
    if(!programs)return;
    Environment env=s.env;env.root=fs::canonical(s.dir);
    for(const string path:{"policies/build.sb","policies/run.sb","fixtures/drivers/probe.cjs"})
        durable(env.root/path,read_file(s.env.root/path),false);
    auto load=[&](unsigned seed){
        auto doc=schedule::rebuild(fixed,seed);
        write_json(env.root/"examples/estuary.json",doc);
        return example(env,"estuary");
    };
    for(unsigned seed:{0u,UINT32_MAX,91827364u}){
        auto project=load(seed);
        for(bool audit:{false,true}){
            auto r=project.evaluate(env,solution,audit);
            if(!flag(r,"pass"))std::cerr<<clip(text(r,"note"),180)<<"\n";
            s.check(num(r,"count")==i64(audit?90:12)&&num(r,"passed")==num(r,"count")&&flag(r,"pass"),"target-calibration");
            if(audit)s.check(!has(r,"note"),"no-held-details");
        }
    }
    auto project=load(91827364u);int missed=0;
    for(const auto& row:mutants){
        auto files=solution;
        const string key="src/"+str(row[0])+".mjs";
        auto code=text(files,key);const auto& pattern=str(row[1]);auto at=code.find(pattern);
        s.check(at!=string::npos,"expected-mutation-location");
        code.replace(at,pattern.size(),str(row[2]));files[key]=code;
        auto r=project.evaluate(env,files,true);
        s.check(!flag(r,"pass")&&!has(r,"note")&&num(r,"count")==90,"detect-seeded-fault");
        missed+=flag(project.evaluate(env,files),"pass");
    }
    s.check(missed>0,"open-tests-missed-no-faults");
    std::cout<<"306 cases across three seeds. Rejected 13 faults. "<<missed<<" passed open tests.\n";
}
} // namespace
int main(int argc,char** argv){
    try{
        test::Suite s(argv[0]);
        bool programs=argc==2&&string_view(argv[1])=="--programs";
        require(programs||argc==1,"unexpected-options");
        folio(s);estuary(s,programs);
        std::cout<<s.passed<<" example checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
