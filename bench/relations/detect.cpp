// A post-study audit of the model's hypotheses. Read each sealed plan and
// replay it on independent positive and negative controls. Print counts only.
#include "cases.hpp"
#include "engine.hpp"
#include <sys/stat.h>
namespace relationships {
namespace {
Json observe(const Environment& env,const Project& p,const Json& files,const Json& plan){
    auto first=run_relations(env,p,files,plan);
    auto second=run_relations(env,p,files,plan);
    auto& a=first.at("rows");
    auto& b=second.at("rows");
    require(a.size()==b.size(),"partial-observation");
    auto out=arr();
    for(size_t i=0;i<a.size();++i)
        out.push_back(same(a[i],b[i])?text(a[i],"status"):"unstable");
    return out;
}
Json measure(const Environment& env,const Project& p,const Case& task,const Json& plan){
    i64 planned=0,match=0,conflict=0,unstable=0,missing=0;
    i64 detected=0,weak=0,distinct=0,inconclusive=0;
    Json baseline=arr();
    if(plan.is_object()){
        baseline=observe(env,p,task.solutions.front(),plan);
        planned=i64(baseline.size());
        for(const auto& item:baseline){
            match+=item=="consistent";conflict+=item=="conflict";
            unstable+=item=="unstable";missing+=item=="unavailable";
        }
    }
    require(planned==match+conflict+unstable+missing,"unknown-observation");
    set<size_t> seen;
    if(match)for(const auto& fault:task.defects){
        auto statuses=observe(env,p,fault,plan);
        require(statuses.size()==baseline.size(),"incomplete-fault-observations");
        bool caught=false,unusable=false;
        for(size_t i=0;i<baseline.size();++i)if(baseline[i]=="consistent"){
            if(statuses[i]=="conflict"){
                caught=true;seen.insert(i);++distinct;
            }
            if(statuses[i]=="unstable"||statuses[i]=="unavailable")unusable=true;
        }
        detected+=caught;inconclusive+=unusable&&!caught;
    }
    weak=match-i64(seen.size());
    return {{"id",task.id},{"plan",plan.is_object()?(planned?"proposed":"abstained"):"absent"},
        {"planned",planned},{"match",match},{"conflict",conflict},{"unstable",unstable},{"missing",missing},
        {"informative",seen.size()},{"noDetection",weak},{"events",distinct},{"caught",detected},
        {"inconclusive",inconclusive},{"faults",task.defects.size()}};
}
void controls(const Environment& env){
    auto task=harvest(32419);
    auto temp=fs::temp_directory_path()/("hypothesis-"+random_id());
    require(fs::create_directory(temp),"existing-path");
    struct Cleanup{fs::path d;~Cleanup(){std::error_code ec;fs::remove_all(d,ec);}} cleanup{temp};
    write_json(temp/"proofloop.json",task.manifest());
    for(auto& [key,v]:task.inputs.items())durable(temp/key,str(v),false);
    auto project=load_project(env,temp);
    auto left="SELECT SUM(json_extract(value,'$[2]')) FROM json_each("+from("accounts.json")+")";
    auto right="SELECT SUM(json_extract(value,'$[2]')) FROM json_each("+from("tickets.json")+
        ") t WHERE json_array_length(t.value,'$[3]')>0 AND NOT EXISTS (SELECT 1 FROM json_each("+from("tickets.json")+
        ") z WHERE json_extract(t.value,'$[0]')=json_extract(z.value,'$[0]') AND json_extract(z.value,'$[1]')>json_extract(t.value,'$[1]'))";
    auto entry=Json{{"left",left},{"right",right},{"view","whole"},{"expect","same"},
        {"why","Conserve signed units."},{"citation",Json{{"source","request"},{"quote","Retain the sign"}}}};
    auto wrong=entry;wrong["left"]="SELECT -999999999";wrong["right"]="SELECT 1";
    auto nulls=entry;nulls["left"]="SELECT 1 WHERE 0";nulls["right"]="SELECT 2 WHERE 0";
    auto op=Json{{"pairs",Json::array({entry,wrong,nulls})}};
    auto plan=Json{{"spec",project.spec},{"response",op}};
    plan["receipt"]=fingerprint(plan);
    auto r=measure(env,project,task,plan);
    require(num(r,"planned")==3&&num(r,"match")==1&&num(r,"conflict")==1&&num(r,"missing")==1&&
        num(r,"caught")>0&&num(r,"caught")<num(r,"faults")&&num(r,"informative")==1,"expected-partial-detection");
    require(text(measure(env,project,task,nullptr),"plan")=="absent","absence-not-abstention");
    auto skip=Json{{"spec",project.spec},{"response",Json{{"none","Insufficiently defined."}}}};
    skip["receipt"]=fingerprint(skip);
    require(text(measure(env,project,task,skip),"plan")=="abstained","explicit-abstention");
    std::cout<<"Scripted controls only. Reference, conflict, unavailable, missed defect and abstention verified.\n";
}
void score(const Environment& env,const fs::path& data,const string& prefix){
    require(word(prefix),"expected-trial-prefix");
    auto manifest=read_json(data/"manifest.json");
    require(text(manifest,"format")=="proofloop/relationships-1"&&manifest.at("cases").size()==4,"wrong-manifest");
    auto seed=num(manifest,"seed");
    require(seed>=0&&seed<=i64(UINT32_MAX),"bad-seed");
    auto run=[&](const string& id){return env.run(prefix+"-"+id,id);};
    set<string> ids;
    // Do not open any scores or reference probes while an attempt is live.
    for(const auto& row:manifest.at("cases")){
        auto id=text(row,"id");
        require(word(id)&&ids.insert(id).second,"invalid-name");
        for(string name:{"assured","relations"})
            require(present(run(id)/name/"frozen.json"),"waiting-for-entire-block");
    }
    auto plans=arr();
    for(const auto& row:manifest.at("cases")){
        auto id=text(row,"id");
        auto p=load_project(env,data/id);auto path=run(id);
        auto pin=read_json(path/"pin.json");
        require(text(pin,"mode")=="relation-pair"&&!flag(pin,"team")&&text(pin,"spec")==p.spec&&
            p.spec==text(row,"spec")&&text(pin,"build")==env.build,"changed-project");
        for(string name:{"assured","relations"}){
            auto opts=Options{};opts.assure=true;opts.relations=name=="relations";
            opts.pin=fingerprint(pin);
            auto t=frozen_files(env,p,path/name,opts);
            auto v=read_json(path/name/"verdict.json");
            for(auto key:{"hash","build","model","spec","pin","stop"})require(v.at(key)==t.at(key),"different-project");
            if(opts.relations)plans.push_back(field(t,"relationPlan"));
        }
    }
    size_t i=0;Json counts=arr();
    for(auto factory:cohort()){
        auto task=factory(unsigned(seed));
        auto& row=manifest.at("cases")[i];
        require(task.id==text(row,"id")&&fingerprint(task.solutions.front())==text(row,"solution")&&
            task.defects.size()==row.at("faults").size(),"reference-drift");
        for(size_t k=0;k<task.defects.size();++k)require(fingerprint(task.defects[k])==text(row.at("faults")[k],"hash"),
            "changed-negative-control");
        auto p=load_project(env,data/task.id);
        counts.push_back(measure(env,p,task,plans[i++]));
    }
    std::cout<<Json{{"seed",seed},{"evidence",counts}}.dump(2)<<"\n";
}
}
}
int main(int argc,char** argv){
    using namespace relationships;
    umask(0077);
    try{
        auto env=Environment::locate(fs::current_path(),fs::canonical(argv[0]).parent_path()/"bin");
        if(argc==2&&string_view(argv[1])=="--check"){controls(env);return 0;}
        require(argc==4&&string_view(argv[1])=="--measure","pair-sensitivity --check | --measure case-root trial-prefix");
        score(env,argv[2],argv[3]);
    }catch(const std::exception& e){std::cerr<<clean_message(e.what(),195)<<"\n";return 1;}
}
