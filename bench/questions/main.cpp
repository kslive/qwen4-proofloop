#include "tasks.hpp"
#include <sys/stat.h>
namespace questions {
namespace {
struct Root {
    fs::path path;
    bool ephemeral;
    explicit Root(fs::path p,bool transient):path(std::move(p)),ephemeral(transient){
        require(fs::create_directory(path),"select-an-unused-directory");
    }
    ~Root(){if(ephemeral){std::error_code ec;fs::remove_all(path,ec);}}
};
Json stage(const Task& t,const fs::path& out,const Environment& env){
    auto dir=out/t.id;
    require(fs::create_directory(dir),"existing-case");
    auto plan=t.plan();plan["probes"]=t.probes;
    write_json(dir/"proofloop.json",plan);
    for(const auto* values:{&t.inputs,&t.initial})for(const auto& [key,v]:values->items()){
        safe_path(key);durable(dir/key,str(v),false);
    }
    auto p=load_project(env,dir);
    require(!p.probes.empty()&&p.probes.size()==t.correct.size()&&t.solutions.size()==1&&t.defects.size()>=4,"weak-controls");
    const auto& solution=t.solutions.front();
    auto open=p.evaluate(env,solution);
    auto audit=p.evaluate(env,solution,true);
    require(flag(open,"pass")&&flag(audit,"pass"),"bad-positive-"+t.id+"-"+clip(text(open,"note"),180));
    auto predictions=p.claims(solution,open);
    for(size_t i=0;i<predictions.size();++i)
        require(same(predictions[i].expected,t.correct[i]),"wrong-prediction-control-"+t.id);
    auto start=p.evaluate(env,p.brief.files,true);
    require(!flag(start,"pass"),"seed-already-passes");
    set<string> seen{fingerprint(solution)};
    int survived=0,distinguished=0;
    for(const auto& defect:t.defects){
        require(seen.insert(fingerprint(defect)).second,"repeated-control");
        auto final=p.evaluate(env,defect,true);
        require(!flag(final,"pass")&&num(final,"count")==num(audit,"count")&&(!p.code()||flag(final,"executed")),
            "ineffective-fault-"+t.id+"-"+to_string(seen.size()-1));
        auto visible=p.evaluate(env,defect);
        if(!flag(visible,"pass"))continue;
        ++survived;
        const auto& answers=field(field(visible,"probeResults"),"answers");
        if(!same(answers,t.correct))++distinguished;
    }
    require(survived>distinguished&&distinguished>0,"uninformative-probes-"+t.id+"-"+to_string(survived)+"-"+to_string(distinguished));
    p.unchanged();
    return {{"id",t.id},{"spec",p.spec},{"stack",p.brief.stack},{"scale",t.scale},
        {"valid",1},{"hidden",num(audit,"count")},{"defects",t.defects.size()},{"passedOpen",survived},
        {"distinguished",distinguished},{"probes",predictions.size()},{"truthDigest",fingerprint(t.correct)}};
}
}
}
int main(int argc,char** argv){
    using namespace questions;
    umask(0077);
    try{
        const bool save=argc>=4&&string_view(argv[1])=="--write",check=argc>=3&&string_view(argv[1])=="--check";
        const int base=save?4:3;
        const bool programs=argc==base+1&&string_view(argv[base])=="--programs";
        require((save||check)&&(argc==base||programs),"questions --check seed | --write new-directory seed [--programs]");
        string token=argv[base-1];
        require(!token.empty()&&token.size()<=10&&token.find_first_not_of("0123456789")==string::npos,"expected-unsigned-seed");
        auto n=std::stoull(token);
        require(n<=UINT32_MAX,"expected-32-bit-seed");
        auto env=Environment::locate(fs::current_path(),fs::canonical(argv[0]).parent_path()/"bin");
        require(env.calculator,"calculator-required");
        Root root(save?fs::path(argv[2]):fs::temp_directory_path()/("questions-"+random_id()),!save);
        Json manifest={{"format","proofloop/public-questions-1"},{"seed",n},{"cases",arr()}};
        for(auto factory:{marquee,cairn}){
            auto task=factory(unsigned(n));
            if(task.code&&!programs)continue;
            Json stats=stage(task,root.path,env);
            manifest["cases"].push_back(stats);
            std::cout<<task.id<<" "<<pick(stats,{"valid","hidden","defects","passedOpen","distinguished","probes","scale"}).dump()<<std::endl;
        }
        write_json(root.path/"manifest.json",manifest);
        std::cout<<"study "<<fingerprint(manifest)<<'\n';
    }catch(const std::exception& e){std::cerr<<clean_message(e.what(),320)<<"\n";return 1;}
}
