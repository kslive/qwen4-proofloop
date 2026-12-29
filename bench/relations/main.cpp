#include "cases.hpp"
#include "engine.hpp"
#include <sys/stat.h>
namespace relationships {
namespace {
struct Root {
    fs::path d;
    bool ephemeral;
    Root(fs::path p,bool transient):d(std::move(p)),ephemeral(transient){
        require(fs::create_directory(d),"new-directory-required");
    }
    ~Root(){if(ephemeral){std::error_code ec;fs::remove_all(d,ec);}}
};
Project write_case(const Case& task,const fs::path& out,const Environment& env){
    auto dir=out/task.id;
    require(fs::create_directory(dir),"existing-case");
    write_json(dir/"proofloop.json",task.manifest());
    for(const auto* values:{&task.inputs,&task.initial})for(auto& [key,v]:values->items()){
        safe_path(key);durable(dir/key,str(v),false);
    }
    return load_project(env,dir);
}
Json stage(const Case& task,const fs::path& out,const Environment& env){
    auto p=write_case(task,out,env);
    require(!p.forecastable()&&task.solutions.size()==1&&task.defects.size()>=4&&task.faults.size()==task.defects.size(),"weak-controls");
    const auto& solution=task.solutions.front();
    auto open=p.evaluate(env,solution),audit=p.evaluate(env,solution,true);
    require(flag(open,"pass")&&flag(audit,"pass"),"bad-positive-"+task.id+"-"+clip(text(open,"note"),180)+"-"+clip(text(audit,"note"),150));
    auto start=p.evaluate(env,p.brief.files,true);
    require(!flag(start,"pass")&&(!p.code()||flag(start,"executed")),"ineffective-seed-"+task.id);
    set<string> seen{fingerprint(solution),fingerprint(p.brief.files)},names;
    Json faults=arr();
    for(size_t k=0;k<task.defects.size();++k){
        auto& defect=task.defects[k];
        require(seen.insert(fingerprint(defect)).second&&names.insert(task.faults.at(k)).second,"repeated-control-"+task.id);
        auto final=p.evaluate(env,defect,true);
        require(!flag(final,"pass")&&num(final,"count")==num(audit,"count")&&(!p.code()||flag(final,"executed")),
            "ineffective-fault-"+task.id+"-"+task.faults.at(k));
        require(flag(p.evaluate(env,defect),"pass"),"visible-defect-"+task.id+"-"+task.faults.at(k));
        faults.push_back({{"name",task.faults.at(k)},{"hash",fingerprint(defect)}});
    }
    p.unchanged();
    return {{"id",task.id},{"spec",p.spec},{"stack",p.brief.stack},{"scale",task.scale},
        {"valid",1},{"solution",fingerprint(solution)},{"hidden",num(audit,"count")},{"defects",task.defects.size()},
        {"passedOpen",task.defects.size()},{"faults",faults}};
}
}
}
int main(int argc,char** argv){
    using namespace relationships;
    umask(0077);
    try{
        const bool save=argc>=4&&string_view(argv[1])=="--write",check=argc>=3&&string_view(argv[1])=="--check";
        const int base=save?4:3;
        const bool programs=argc==base+1&&string_view(argv[base])=="--programs";
        require((save||check)&&(argc==base||programs)&&(!save||programs),"paired-inputs --check seed [--programs] | --write new-directory seed --programs");
        string token=argv[base-1];
        require(!token.empty()&&token.size()<=10&&token.find_first_not_of("0123456789")==string::npos,"expected-unsigned-seed");
        auto n=std::stoull(token);
        require(n<=UINT32_MAX,"expected-32-bit-seed");
        auto env=Environment::locate(fs::current_path(),fs::canonical(argv[0]).parent_path()/"bin");
        require(env.calculator,"calculator-required");
        Root root(save?fs::path(argv[2]):fs::temp_directory_path()/("input-controls-"+random_id()),!save);
        Json manifest={{"format","proofloop/relationships-1"},{"seed",n},{"cases",arr()}};
        for(auto factory:cohort()){
            auto task=factory(unsigned(n));
            if(task.code&&!programs){std::cout<<task.id<<" skipped (requires --programs)\n";continue;}
            Json stats=stage(task,root.d,env);manifest["cases"].push_back(stats);
            std::cout<<task.id<<" "<<pick(stats,{"valid","hidden","defects","passedOpen","scale"}).dump()<<std::endl;
        }
        write_json(root.d/"manifest.json",manifest);
        std::cout<<"study "<<fingerprint(manifest)<<'\n';
    }catch(const std::exception& e){std::cerr<<clean_message(e.what(),320)<<"\n";return 1;}
}
