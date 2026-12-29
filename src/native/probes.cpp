#include "project.hpp"
namespace proof {
namespace {
using Pointer=Json::json_pointer;
Pointer pointer(const string& path){
    require(path.find('\0')==string::npos,"invalid-json-pointer");
    try{return Pointer(path);}
    catch(const Json::exception&){throw Error("invalid-json-pointer");}
}
Json selected(const string& bytes,const string& path){
    auto index=pointer(path);
    auto value=parse(bytes,"probe-requires-json");
    try{return value.at(index);}
    catch(const Json::exception&){throw Error("missing-probe-location");}
}
Json artifacts(const vector<Checkpoint>& probes,const Brief& brief,const Json& files){
    Json answers=arr();
    for(const auto& row:probes){
        const auto& value=text(files,row.path);
        if(brief.outputs.at(row.path)=="text")answers.push_back(value);
        else answers.push_back(selected(value,row.at));
    }
    return answers;
}
}
void Project::define_probes(const Json& rows){
    require(kind=="project"&&!predictions&&!model_checks&&probes.empty()&&rows.is_array()&&!rows.empty(),
        "operator-probes-only");
    set<string> unique;
    vector<Checkpoint> plan;
    for(const auto& q:rows){
        require(only(q,{"from","select","path","at"})&&nonempty(field(q,"from"))&&
            (!has(q,"select")||q.at("select").is_string())&&(!has(q,"at")||q.at("at").is_string()),
            "invalid-probe");
        const auto& from=text(q,"from");
        require(has(brief.inputs,from),"probe-source-must-be-an-immutable-input");
        const auto& bytes=text(brief.inputs,from);
        Json input=has(q,"select")||code()?selected(bytes,text(q,"select")):Json(bytes);
        Checkpoint item;
        if(code()){
            require(!has(q,"path")&&!has(q,"at"),"code-probe-uses-program-output");
            input_shape(brief.stack,input);
            item.stimulus=std::move(input);
        }else{
            item.path=text(q,"path");
            item.at=text(q,"at");
            require(!item.path.empty()&&has(brief.outputs,item.path),"probe-must-target-an-output");
            require(text(brief.outputs,item.path)=="json"||item.at.empty(),"text-probe-must-cover-entire-output");
            pointer(item.at);
            item.stimulus={{"input",input},{"output",item.path},{"at",item.at}};
        }
        require(unique.insert(fingerprint(item.stimulus)).second,"duplicate-probe");
        plan.push_back(std::move(item));
    }
    probes=std::move(plan);
}
Json Project::observe_probes(const Environment& env,const Json& files)const{
    require(!probes.empty()&&!spec.empty(),"no-probe-plan");
    brief.validate(files);
    Json answers;
    if(code()){
        Json inputs=arr();
        for(const auto& row:probes)inputs.push_back(row.stimulus);
        auto first=probe(env,files,inputs);
        require(flag(first,"ok"),"probe-did-not-run");
        auto again=probe(env,files,inputs);
        require(flag(again,"ok")&&same(first.at("outputs"),again.at("outputs")),"unstable-probe-results");
        answers=std::move(first["outputs"]);
    }else answers=artifacts(probes,brief,files);
    require(answers.is_array()&&answers.size()==probes.size(),"incomplete-probe-observation");
    Json result={{"spec",spec},{"hash",fingerprint(files)},{"answers",std::move(answers)}};
    result["receipt"]=fingerprint(result);
    return result;
}
vector<Expectation> Project::claims(const Json& files,const Json& report)const{
    if(probes.empty()){
        require(bool(predictions),"no-prediction-provider");
        return predictions(files);
    }
    require(!predictions&&flag(report,"sealed")&&flag(report,"pass")&&!flag(report,"fresh")&&
        text(report,"spec")==spec&&text(report,"hash")==fingerprint(files),"probe-needs-current-open-checks");
    const auto& receipt=field(report,"probeResults");
    const auto& answers=field(receipt,"answers");
    require(exactly(receipt,{"spec","hash","answers","receipt"})&&text(receipt,"spec")==spec&&
        text(receipt,"hash")==text(report,"hash")&&answers.is_array()&&answers.size()==probes.size()&&
        text(receipt,"receipt")==fingerprint(pick(receipt,{"spec","hash","answers"})),"invalid-probe-receipt");
    if(!code())require(same(answers,artifacts(probes,brief,files)),"changed-probe-output");
    vector<Expectation> result;
    for(size_t i=0;i<probes.size();++i)
        result.push_back({probes[i].stimulus,answers[i],"probe-"+std::to_string(i+1)});
    return result;
}
} // namespace proof
