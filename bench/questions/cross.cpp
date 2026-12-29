// Run only after both arms of the forecast study have been graded.
// The independent forecast is fixed before we load the controls.
// Report aggregate discrepancies. No answers, prompts or model files are exported.
#include "tasks.hpp"
#include "contrast.hpp"
#include "engine.hpp"
#include <iostream>
#include <sys/stat.h>
namespace questions {
namespace {
Json frozen(const Environment& env,const Project& p,const fs::path& dir,const string& name){
    auto pin=read_json(dir/"pin.json");
    require(text(pin,"mode")=="prediction-pair"&&!flag(pin,"team")&&text(pin,"build")==env.build&&
            text(pin,"spec")==p.spec,"changed-trial");
    Options opts;
    opts.pin=fingerprint(pin);
    opts.forecast=name=="forecast";
    auto t=frozen_files(env,p,dir/name,opts);
    auto v=read_json(dir/name/"verdict.json");
    require(text(v,"spec")==p.spec&&text(v,"hash")==text(t,"hash")&&
            text(v,"pin")==opts.pin&&text(v,"build")==env.build,"changed-audit");
    verify_forecast(p,t);
    return t;
}
Json observations(const Environment& env,const Project& p,const Json& files){
    auto result=p.observe_probes(env,files);
    require(text(result,"spec")==p.spec&&text(result,"hash")==fingerprint(files)&&
        text(result,"receipt")==fingerprint(pick(result,{"spec","hash","answers"})),"wrong-observations");
    return result.at("answers");
}
Json replay(const Environment& env,const Project& p,const fs::path& path,const Task& task){
    auto review=frozen(env,p,path,"review");
    auto forecast=frozen(env,p,path,"forecast");
    bool distinct=!same(review.at("files"),forecast.at("files"));
    auto row=Json{{"task",task.id},{"distinct",distinct},{"probes",task.probes.size()},{"usable",false}};
    const auto& reply=field(field(forecast,"forecast"),"reply");
    if(!has(reply,"predictions")){row["reason"]="no-prediction";return row;}
    if(!distinct){row["reason"]="same-files";return row;}
    if(!flag(field(review,"tests"),"pass")||!flag(field(forecast,"tests"),"pass")){
        row["reason"]="incomplete-open-checks";return row;
    }
    Json predicted=arr();
    for(const auto& guess:reply.at("predictions"))predicted.push_back(guess.at("value"));
    require(predicted.size()==task.probes.size(),"wrong-prediction-size");
    auto get=[&](const Json& t){
        auto answers=observations(env,p,t.at("files"));
        require(same(answers,t.at("tests").at("probeResults").at("answers")),"changed-measurement");
        return answers;
    };
    auto left=get(review),right=get(forecast);
    auto comparison=contrast(predicted,left,right);
    // Reverse candidate order as well as running each program twice inside observe_probes.
    auto other=get(forecast),first=get(review);
    require(same(left,first)&&same(right,other),"order-dependent-observations");
    auto swapped=contrast(predicted,other,first);
    require(num(comparison,"leftOnly")==num(swapped,"rightOnly")&&
        num(comparison,"rightOnly")==num(swapped,"leftOnly"),"order-dependent-witness");
    row.update(Json{{"usable",true},{"candidates",2},{"repeated",true},{"comparison",comparison}});
    // Controls are opened only after the actual pair has been compared.
    auto positive=observations(env,p,task.solutions.at(0));
    require(same(positive,task.correct),"changed-reference-behavior");
    i64 pass=0,caught=0,missed=0,falseAlarm=0,split=0,uncertain=0,correct=0;
    for(size_t i=0;i<positive.size();++i)correct+=same(predicted[i],positive[i]);
    for(const auto& files:task.defects){
        auto bare=p.evaluate(env,files);
        if(!flag(bare,"pass"))continue;
        ++pass;
        auto mutated=observations(env,p,files);
        require(same(mutated,bare.at("probeResults").at("answers")),"unstable-fault");
        auto hint=text(contrast(predicted,positive,mutated),"action");
        if(hint=="inspect-right")++caught;
        else if(hint=="tie")++missed;
        else if(hint=="inspect-left")++falseAlarm;
        else if(hint=="split")++split;
        else ++uncertain;
    }
    require(caught+missed+falseAlarm+split+uncertain==pass,"incomplete-accounting");
    row["validDisputes"]=int(!same(left,predicted)&&same(left,positive))+
                         int(!same(right,predicted)&&same(right,positive));
    row["matchesReference"]=int(same(left,positive))+int(same(right,positive));
    row["correctPredictions"]=correct;
    row["controls"]={{"total",task.defects.size()},{"passedOpen",pass},{"faultIndicated",caught},
        {"indistinguishable",missed},{"wrongSide",falseAlarm},{"split",split},{"premiseConflict",uncertain}};
    return row;
}
void score(const Environment& env,const fs::path& cases,const string& prefix){
    require(word(prefix),"expected-trial-prefix");
    auto manifest=read_json(cases/"manifest.json");
    require(text(manifest,"format")=="proofloop/public-questions-1"&&manifest.at("cases").size()==2,"wrong-manifest");
    auto seed=num(manifest,"seed");
    require(seed>=0&&seed<=i64(UINT32_MAX),"bad-seed");
    auto location=[&](const string& id){return env.run(prefix+"-"+id,id);};
    for(auto id:{"marquee","cairn"})for(auto name:{"review","forecast"}){
        auto path=location(id)/name;
        require(present(path/"frozen.json")&&present(path/"verdict.json"),"waiting-for-entire-block");
    }
    Json rows=arr();
    for(auto factory:{marquee,cairn}){
        auto task=factory(unsigned(seed));
        auto p=load_project(env,cases/task.id);
        const auto& list=manifest.at("cases");
        auto found=std::find_if(list.begin(),list.end(),[&](const Json& v){return text(v,"id")==task.id;});
        require(found!=list.end()&&text(*found,"spec")==p.spec&&text(*found,"truthDigest")==fingerprint(task.correct),
                "changed-questions");
        rows.push_back(replay(env,p,location(task.id),task));p.unchanged();
    }
    std::cout<<Json{{"format","proofloop/post-study-cross-check-1"},{"diagnostic",true},{"rows",rows}}.dump(2)<<"\n";
}
}
} // namespace questions
int main(int argc,char** argv){
    using namespace questions;
    umask(0077);
    try{
        contrast_tests();
        if(argc==2&&string_view(argv[1])=="--check"){std::cout<<"Checked agreement, disagreement, abstention and order.\n";return 0;}
        require(argc==4&&string_view(argv[1])=="--measure","cross-check --check | --measure case-root trial-prefix");
        auto env=Environment::locate(fs::current_path(),fs::canonical(argv[0]).parent_path()/"bin");
        score(env,argv[2],argv[3]);
    }catch(const std::exception& e){std::cerr<<clean_message(e.what(),155)<<"\n";return 1;}
}
