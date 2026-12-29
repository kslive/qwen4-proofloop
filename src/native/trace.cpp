// Read-only change localization. Compare a whole input and intact prefixes
// on the two public revisions. The independent audit never runs here.
#include "project.hpp"
namespace proof {
namespace {
Json observed_trace(const Project& project,const Environment& env,const Json& files,const Json& samples){
    auto forward=project.probe(env,files,samples);
    if(!flag(forward,"ok"))return Json{{"ok",false},{"stage",text(forward,"stage")}};
    auto backwards=samples;
    std::reverse(backwards.begin(),backwards.end());
    auto reverse=project.probe(env,files,backwards);
    if(!flag(reverse,"ok"))return Json{{"ok",false},{"stage",text(reverse,"stage")}};
    auto& a=forward.at("outputs");
    auto& b=reverse.at("outputs");
    require(a.is_array()&&b.is_array()&&a.size()==samples.size()&&a.size()==b.size(),"partial-trace");
    std::reverse(b.begin(),b.end());
    if(!same(a,b))return Json{{"ok",false},{"stage","non-repeatable-in-reversed-order"}};
    return Json{{"ok",true},{"outputs",std::move(a)}};
}
Json describe(size_t length,const Json& a,const Json& b){
    Json row={{"steps",length},{"different",!same(a,b)}};
    if(flag(row,"different")){
        auto report=contrast_runs(Json::array({nullptr}),
            {{"ok",true},{"outputs",Json::array({a})}},{{"ok",true},{"outputs",Json::array({b})}});
        auto first=report.at("changes").at(0).at("firstDifference");
        row["firstDifference"]=first;
    }
    return row;
}
}
Json trace_batch(const string& stack,const Json& req){
    require(only(req,{"input","path","from"})&&has(req,"input")&&(!has(req,"path")||req.at("path").is_string()),
        "trace-needs-an-input-and-optional-array-pointer");
    const auto& input=req.at("input");
    input_shape(stack,input);
    string path=has(req,"path")?text(req,"path"):stack=="rn"?"/ops":"";
    if(has(req,"from"))require(req.at("from").is_number_integer()&&num(req,"from")>0,"trace-start-is-one-based");
    auto first=size_t(num(req,"from",1));
    try{
        const auto pointer=Json::json_pointer(path);
        const auto& ops=input.at(pointer);
        require(ops.is_array()&&first>0&&first<=ops.size(),"trace-needs-a-nonempty-sequence");
        Json samples=arr(),skeleton=input;
        skeleton.at(pointer)=arr();
        // Page by serialized bytes, preserving the original full input on
        // every page. Never replace a complete test with a shorter version.
        size_t used=0,n=first;
        constexpr size_t workspace=1024u*1024u;
        for(;n<ops.size();++n){
            auto part=skeleton;
            part.at(pointer)=Json(ops.begin(),ops.begin()+n);
            auto bytes=part.dump().size();
            if(used&&used+bytes>workspace)break;
            input_shape(stack,part);
            samples.push_back(std::move(part));
            used+=bytes;
        }
        samples.push_back(input);
        Json plan={{"samples",std::move(samples)},{"first",first},{"length",ops.size()}};
        if(n<ops.size())plan["next"]=n;
        return plan;
    }catch(const Json::exception&){throw Error("trace-needs-a-valid-array-pointer");}
}
Json summarize_trace(const Json& plan,const Json& original,const Json& candidate){
    auto count=plan.at("samples").size();
    auto first=num(plan,"first"),length=num(plan,"length");
    require(first>=1&&length>=first&&count>0&&i64(count)<=length-first+1,"invalid-trace-plan");
    Json result=pick(plan,{"first","length","next"});
    result["ok"]=false;
    for(const auto* attempt:{&original,&candidate}){
        if(!flag(*attempt,"ok")){
            result["failed"]=attempt==&original?"original":"candidate";
            result["stage"]=text(*attempt,"stage");
            return result;
        }
        require(attempt->at("outputs").is_array()&&attempt->at("outputs").size()==count,"incomplete-trace");
    }
    const auto& a=original.at("outputs");const auto& b=candidate.at("outputs");
    result["ok"]=true;result["tested"]=count;
    result["full"]=describe(size_t(length),a.back(),b.back());
    // Emit intervals of differing outputs. A difference may disappear and
    // reappear, so a binary search would miss valid earlier observations.
    Json spans=arr();
    size_t deltas=0;
    for(size_t i=0;i<count;++i){
        auto steps=i==count-1?length:first+i64(i);
        if(same(a[i],b[i]))continue;
        if(!deltas)result["firstObserved"]=describe(size_t(steps),a[i],b[i]);
        ++deltas;
        if(!spans.empty()&&spans.back()[1].get<i64>()+1==steps)spans.back()[1]=steps;
        else spans.push_back(Json::array({steps,steps}));
    }
    result["different"]=deltas;
    result["repeated"]=true;
    result["comparedOutputs"]=fingerprint(Json::array({a,b}));
    result["differentRanges"]=std::move(spans);
    return result;
}
Json trace_changes(const Environment& env,const Project& project,const Json& files,const Json& req){
    require(project.code(),"trace-needs-program");
    project.unchanged();
    auto plan=trace_batch(project.brief.stack,req);
    auto& inputs=plan.at("samples");
    auto original=observed_trace(project,env,project.brief.files,inputs);
    auto candidate=observed_trace(project,env,files,inputs);
    project.unchanged();
    return summarize_trace(plan,original,candidate);
}
} // namespace proof
