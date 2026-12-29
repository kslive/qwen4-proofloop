#include "project.hpp"
#include <csignal>
#include <sys/stat.h>
using namespace proof;
int main(int argc,char** argv){
    umask(0077);std::signal(SIGPIPE,SIG_IGN);
    try{
        const auto env=Environment::locate(fs::current_path(),fs::canonical(argv[0]).parent_path()/"bin");
        size_t all=0,total=0,blind=0,materialized=0;
        set<string> filter;for(int i=1;i<argc;i++)filter.insert(argv[i]);
        for(const auto& entry:fs::directory_iterator(env.root/"fixtures")){
            if(entry.path().extension()!=".json")continue;
            string name=entry.path().stem().string();
            std::cerr<<"load "<<name<<"\n";
            auto p=load_fixture(env,name);
            ++all;
            if(p.code()){
                total+=p.visible.at(0)["cases"].size()+p.visible.at(1)["cases"].size()+p.hidden.at(0)["cases"].size();
                blind+=p.hidden.at(0)["cases"].size();
                if(!filter.contains(name)&&!filter.contains("all"))continue;
                Json cases=arr();
                for(auto& set:{p.visible,p.hidden})for(const auto& g:set)for(const auto& x:g.at("cases"))cases.push_back(x);
                Json inputs=arr();for(const auto& x:cases)inputs.push_back(x["input"]);
                for(bool reference:{false,true}){
                    Json files=reference?p.reference:p.brief.files;
                    files.erase("tests/new.json");
                    auto result=run_cases(env,p.brief.stack,files,inputs);
                    if(!flag(result,"ok")){
                        std::cerr<<text(result,"stage")<<" "<<clip(text(result,"error"),600)<<"\n";
                        throw Error("program-failed");
                    }
                    size_t passed=0;
                    for(size_t i=0;i<cases.size();i++)if(same(cases[i]["expected"],result["outputs"][i]))++passed;
                    std::cout<<name<<" "<<(reference?"reference":"seed")<<" "<<passed<<"/"<<cases.size()<<std::endl;
                    require(reference?passed==cases.size():passed<cases.size(),"calibration-mismatch");
                }
            }else{
                total+=p.required.size()+p.final_checks.size();blind+=p.final_checks.size();
                for(bool reference:{false,true}){
                    const auto& f=reference?p.reference:p.brief.files;
                    auto a=p.evaluate(env,f),b=p.evaluate(env,f,true);
                    size_t passed=num(a,"passed")+num(b,"passed");
                    std::cout<<name<<" "<<(reference?"reference":"seed")<<" "<<passed<<"/"<<num(a,"count")+num(b,"count")<<std::endl;
                    require(reference==(flag(a,"pass")&&flag(b,"pass")),"document-calibration");
                }
            }
            ++materialized;
        }
        std::cout<<all<<" fixtures "<<total<<" cases "<<blind<<" held out. Replayed "<<materialized<<"\n";
        require(all==21&&total==669&&blind==555,"unexpected-catalog");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
