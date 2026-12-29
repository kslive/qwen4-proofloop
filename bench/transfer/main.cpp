#include "set.hpp"
#include <sys/stat.h>
namespace transfer {
namespace {
struct Root{
    fs::path dir;bool transient;
    explicit Root(fs::path p,bool tmp):dir(std::move(p)),transient(tmp){
        require(fs::create_directory(dir),"choose-a-new-project-folder");
    }
    ~Root(){if(transient){std::error_code ec;fs::remove_all(dir,ec);}}
};
Json stage(const Exercise& x,const Environment& env,const fs::path& out){
    require(word(x.id)&&!x.outputs.empty()&&!x.solutions.empty()&&x.defects.size()>=3,"weak-calibration");
    auto dir=out/x.id;auto plan=x.plan();
    require(fs::create_directory(dir),"duplicate-project");
    durable(dir/"proofloop.json",plan.dump()+"\n",false);
    auto brief=plan;brief["format"]="proofloop/brief-1";brief.erase("checks");brief.erase("audit");
    durable(dir/"brief.json",brief.dump()+"\n",false);
    for(const auto* values:{&x.inputs,&x.initial})for(auto& [key,v]:values->items()){
        safe_path(key);
        require(v.is_string(),"expected-file-bytes");
        durable(dir/key,str(v),false);
    }
    auto p=load_project(env,dir);
    auto q=load_project(env,dir,true);
    require(p.brief.identity()==q.brief.identity()&&q.hidden.empty(),"brief-input-mismatch");
    auto check=[&](const Json& files,bool audit){
        p.brief.validate(files);
        auto r=p.evaluate(env,files,audit);
        require(flag(r,"sealed")&&flag(r,"fresh")==audit&&num(r,"count")>0&&(!x.code||flag(r,"executed")),
                "failed-to-execute-"+x.id+"-"+clip(text(r,"note"),180));
        return r;
    };
    int total=0,passed=0;
    set<string> known;
    for(const auto& solution:x.solutions){
        require(known.insert(fingerprint(solution)).second,"duplicate-positive");
        auto a=check(solution,false);
        require(flag(a,"pass"),"rejected-visible-solution-"+x.id+"-"+clip(text(a,"note"),180));
        auto b=check(solution,true);
        require(flag(b,"pass"),"rejected-held-solution-"+x.id+"-"+to_string(num(b,"passed"))+"-of-"+to_string(num(b,"count")));
        total=int(num(b,"count"));
    }
    require(!flag(check(p.brief.files,true),"pass"),"already-correct-"+x.id);
    for(const auto& d:x.defects){
        require(known.insert(fingerprint(d)).second,"duplicate-negative-"+x.id);
        auto after=check(d,true);
        require(!flag(after,"pass")&&num(after,"count")==total,"missed-seeded-fault-"+x.id+"-"+to_string(known.size()-x.solutions.size()));
        passed+=flag(check(d,false),"pass");
    }
    require(passed>0,"no-hidden-discrimination-"+x.id);
    p.unchanged();q.unchanged();
    return {{"id",x.id},{"stack",p.brief.stack},{"spec",p.spec},{"reference",x.solutions.size()},
            {"mutants",x.defects.size()},{"escaped",passed},{"checks",total},{"scale",x.scale}};
}
void generate(const Environment& env,const fs::path& path,unsigned seed,bool programs){
    Json report={{"format","proofloop/transfer-1"},{"seed",seed},{"cases",arr()}};
    int i=0;
    for(auto factory:{cirrus,moraine,trestle,saffron,spindle,orrery}){
        auto x=factory(seed+unsigned(i)*65537u);
        ++i;
        if(!programs&&x.code)continue;
        auto r=stage(x,env,path);
        report["cases"].push_back(r);
        std::cout<<x.id<<" "<<r["reference"]<<" valid, "<<r["mutants"]<<" defects, "
            <<r["escaped"]<<" passed public checks, "<<r["checks"]<<" held checks"<<std::endl;
    }
    require(!report["cases"].empty(),"empty-cohort");
    durable(path/"manifest.json",report.dump(2)+"\n",false);
    std::cout<<"study "<<fingerprint(report)<<"\n";
}
} // namespace
} // namespace transfer
int main(int argc,char** argv){
    using namespace transfer;
    umask(0077);
    try{
        const bool save=argc>=4&&string_view(argv[1])=="--write",check=argc>=3&&string_view(argv[1])=="--check";
        const int base=save?4:3;
        const bool programs=argc==base+1&&string_view(argv[base])=="--programs";
        require((save||check)&&(argc==base||programs),"transfer --check seed | --write new-directory seed [--programs]");
        string token=argv[base-1];
        require(!token.empty()&&token.size()<=10&&token.find_first_not_of("0123456789")==string::npos,"expected-unsigned-seed");
        auto n=std::stoull(token);
        require(n<=UINT32_MAX,"expected-32-bit-seed");
        auto env=Environment::locate(fs::current_path(),fs::canonical(argv[0]).parent_path()/"bin");
        require(env.calculator,"calculator-required");
        Root root(save?fs::path(argv[2]):fs::temp_directory_path()/("proofloop-"+random_id()),!save);
        generate(env,root.dir,unsigned(n),programs);
    }catch(const std::exception& e){std::cerr<<clean_message(e.what(),320)<<"\n";return 1;}
}
