#include "engine.hpp"
namespace proof {
// These shapes follow the public drivers. The check takes no expected value,
// user assertion, reference implementation, or hidden result.
void check_prediction_shape(const string& stack,const Json& input,const Json& answer){
    auto strings=[](const Json& list){
        return list.is_array()&&std::all_of(list.begin(),list.end(),[](const auto& e){return e.is_string();});
    };
    if(stack=="cpp"||stack=="swift"||stack=="kt"){
        require(strings(answer),"predict-an-array-of-output-strings-for-each-input");
    }else if(stack=="rn"){
        const auto& ops=field(input,"ops");
        require(ops.is_array()&&answer.is_array()&&answer.size()==ops.size()+1,
                "predict-one-initial-snapshot-and-one-after-each-operation");
        for(const auto& row:answer){
            require(exactly(row,{"text","enabled","events"})&&row.at("text").is_object()&&
                strings(row.at("enabled"))&&row.at("events").is_array()&&
                std::all_of(row.at("text").begin(),row.at("text").end(),[](const Json& v){return v.is_string();}),
                "each-snapshot-needs-a-text-map-of-strings-enabled-names-and-events");
        }
    }
}
namespace {
Json make_plan(const Project& project,const Json& files,const Json& report){
    const auto claims=project.claims(files,report);
    require(!claims.empty(),"empty-prediction-plan");
    Json binding=arr();
    for(const auto& item:claims)binding.push_back(Json::array({item.group,item.stimulus,item.expected}));
    const auto revision=fingerprint(files);
    const auto ticket=fingerprint(Json::array({"prediction-v1",project.spec,revision,binding}));
    return {{"spec",project.spec},{"hash",revision},{"ticket",ticket},{"count",claims.size()}};
}
Json judge(const Project& project,const Json& files,const Json& report,const Json& op){
    Json forecast=make_plan(project,files,report);
    if(exactly(op,{"uncertain"})&&nonempty(field(op,"uncertain"))){
        forecast["outcome"]="uncertain";
    }else{
        const auto& guesses=field(op,"predictions");
        const auto claims=project.claims(files,report);
        require(exactly(op,{"predictions","evidence"})&&nonempty(field(op,"evidence"))&&guesses.is_array()&&
            guesses.size()==claims.size(),"one-prediction-per-input-and-evidence");
        Json disputed=arr();
        for(size_t i=0;i<claims.size();++i){
            require(exactly(guesses[i],{"value"}),"each-prediction-needs-value");
            const auto& actual=guesses[i].at("value");
            if(project.code())check_prediction_shape(project.brief.stack,claims[i].stimulus,actual);
            if(!same(actual,claims[i].expected))
                disputed.push_back({{"index",i},{"group",claims[i].group},{"difference",compare_case(claims[i].expected,actual)}});
        }
        forecast["disputed"]=disputed;
        forecast["outcome"]=disputed.empty()?"agree":"dispute";
    }
    forecast["reply"]=op;
    forecast["recorded"]=true;
    forecast["receipt"]=fingerprint(forecast);
    return forecast;
}
}
Json stimuli(const Project& project,const Json& files,const Json& report){
    Json samples=arr();
    // Never use a group label as input. A user-authored label can give the answer away.
    for(const auto& claim:project.claims(files,report))samples.push_back(claim.stimulus);
    return samples;
}
bool grounded(const Brief& b,const Json& citation){
    if(!exactly(citation,{"source","quote"})||!nonempty(field(citation,"quote")))return false;
    const auto& key=text(citation,"source");const auto& quote=text(citation,"quote");
    const auto& evidence=key=="request"?b.request:key=="update"?b.update:key=="contract"?b.contract:text(b.inputs,key);
    return !evidence.empty()&&evidence.find(quote)!=string::npos;
}
namespace {
// A clarification is part of the user's brief. If a reviewer copies an exact
// quotation but mislabels that field, bind to its one possible location.
// Never move a citation across files, guess at edits or rank similar phrases.
string resolve_source(const Brief& b,const Json& citation){
    if(!exactly(citation,{"source","quote"})||!nonempty(field(citation,"quote")))return {};
    const auto& supplied=text(citation,"source");
    if(grounded(b,citation))return supplied;
    if(supplied!="request"&&supplied!="contract"&&supplied!="update")return {};
    const auto& quote=text(citation,"quote");
    if(trim(quote).size()<12||quote!=trim(quote))return {};
    string result;
    for(const string name:{"request","contract","update"}){
        if(!grounded(b,Json{{"source",name},{"quote",quote}}))continue;
        if(!result.empty())return {};
        result=name;
    }
    return result;
}
void verify_citation(const Brief& b,const Json& review){
    if(!review.is_object())return;
    if(!has(review,"citation")){
        require(!flag(review,"grounded")&&!has(review,"resolvedSource"),"citation-removed");
        return;
    }
    auto resolved=resolve_source(b,review.at("citation"));
    require(!resolved.empty()&&text(review,"resolvedSource")==resolved&&flag(review,"grounded"),"citation-record-changed");
}
}
void Turn::prepare_forecast(){
    auto& t=state;
    const bool needed=options.forecast&&options.arm=="full"&&!options.worker&&project.forecastable()&&
        flag(t,"updated")&&flag(t.at("tests"),"pass");
    t["forecastRequired"]=needed;
    if(!needed){
        t.erase("forecast");t.erase("forecastPlan");return;
    }
    auto plan=make_plan(project,t.at("files"),t.at("tests"));
    if(!same(plan,field(t,"forecastPlan"))){
        t.erase("forecast");t.erase("review");t["forecastPlan"]=plan;
    }
}
string Turn::resolve_forecast(const Json& op){
    auto& t=state;
    require(flag(t,"forecastRequired")&&project.forecastable()&&flag(field(t,"tests"),"pass")&&
        same(field(t,"forecastPlan"),make_plan(project,t.at("files"),t.at("tests"))),"no-current-prediction");
    auto result=judge(project,t.at("files"),t.at("tests"),op);
    t["forecast"]=result;t.erase("review");
    return "Independent expectation "+text(result,"outcome")+".";
}
void Turn::assess_review(const Json& op){
    auto& t=state;
    string verdict=text(op,"verdict");
    require(only(op,{"verdict","evidence","citation","resolutions"})&&(verdict=="pass"||verdict=="issue")&&
        nonempty(field(op,"evidence")),"review-needs-pass-or-issue-and-evidence");
    const auto& forecast=field(t,"forecast");
    auto resolved=resolve_source(project.brief,field(op,"citation"));
    bool cited=!resolved.empty();
    if(has(op,"citation"))require(cited,"citation-must-match-immutable-source");
    if(flag(t,"forecastRequired")){
        require(has(forecast,"receipt"),"missing-independent-expectation");
        require(verdict!="pass"||text(forecast,"outcome")=="agree"||cited,"cite-source-to-resolve-uncertainty");
    }
    check_relation_review(project.brief,t,op);
    auto review=op;
    if(flag(t,"relations")){
        if(has(op,"resolutions"))require(!t.at("context").empty()&&
            field(t.at("context").back(),"archived").empty(),"comparison-resolution-requires-complete-evidence");
        review["relationReceipt"]=t.at("relationReport").at("receipt");
        review["comparisonCall"]=num(t,"calls");
    }
    if(cited)review["resolvedSource"]=resolved;
    review["recorded"]=true;review["grounded"]=cited;
    if(flag(t,"reviewTools"))review["inquiries"]=inquiry_receipts(t);
    review["forecast"]=text(forecast,"receipt");review["spec"]=project.spec;review["hash"]=text(t,"hash");
    t.erase("coverage");
    t["review"]=review;
    if(verdict=="issue")t["submitted"]=false;
}
void verify_forecast(const Project& project,const Json& t){
    verify_citation(project.brief,field(t,"review"));
    bool needed=flag(t,"forecastEnabled")&&text(t,"arm")=="full"&&project.forecastable()&&flag(t,"updated")&&
        flag(field(t,"tests"),"pass");
    require(flag(t,"forecastRequired")==needed,"altered-forecast-binding");
    if(!needed){require(!has(t,"forecast"),"orphaned-forecast");return;}
    require(same(make_plan(project,t.at("files"),t.at("tests")),field(t,"forecastPlan")),"altered-forecast-plan");
    if(!has(t,"forecast"))return;
    const auto& prediction=t.at("forecast");
    require(same(judge(project,t.at("files"),t.at("tests"),prediction.at("reply")),prediction),"altered-forecast");
    const auto& review=field(t,"review");
    if(review.is_object()){
        require(text(review,"forecast")==text(prediction,"receipt"),"altered-review");
    }
}
} // namespace proof
