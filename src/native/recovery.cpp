#include "engine.hpp"
namespace proof {
namespace {
string strategy(const Json& t){
    if(!flag(t,"planOK"))return "plan";
    if(!flag(field(t,"tests"),"pass"))return num(t,"edits")?"repair":"construct";
    if(flag(t,"forecastRequired")&&!has(t,"forecast"))return "predict";
    const auto& review=field(t,"review");
    if(text(review,"verdict")=="issue")return "challenge";
    if(text(review,"verdict")!="pass")return "review";
    return flag(t,"submitted")?"evidence":"deliver";
}
Json observation(const Json& state){
    // Changing the phrasing, the proposal or a revision ID does not buy
    // extra attempts. A different set of verified outcomes does.
    Json evidence=obj();
    const auto& tests=field(state,"tests");
    for(const string key:{"checks","observed"}){
        for(const auto& item:field(tests,key)){
            if(has(item,"id")&&field(item,"ok").is_boolean())evidence[key+"-"+text(item,"id")]=flag(item,"ok");
        }
    }
    return evidence;
}
}
bool Turn::handoff(){
    auto& t=state;
    // A large project can hit a navigation cycle after a partial fix.
    // Give that exact set of open failures one fresh attempt, with no
    // extra search or authority to submit a partially checked candidate.
    bool partial=focus_enabled(project.brief,options)&&num(t,"edits")>0&&
                 flag(t,"planOK")&&!flag(field(t,"tests"),"pass");
    if((!flag(t,"assurance")&&!partial)||options.worker||!flag(t,"updated")||!flag(t,"stalled")||
       has(t,"handoff")||has(t,"batch")||flag(t,"waiting")||flag(t,"frozen"))return false;
    const auto& v=field(t,"tests");
    require(text(v,"hash")==text(t,"hash")&&text(v,"spec")==project.spec&&flag(v,"sealed")&&
            !flag(v,"fresh"),"recovery-requires-current-tests");
    const auto goal=strategy(t);
    const auto outcomes=observation(t);
    const auto key=fingerprint(Json::array({project.spec,goal,outcomes}));
    for(const auto& prior:t.at("recoveries"))if(text(prior,"key")==key){
        if(!options.guided||!options.assure||flag(v,"pass")||(goal!="repair"&&goal!="construct")||
            has(t,"repairSearch"))return false;
        for(const auto& search:field(t,"searches"))if(text(search,"key")==key)return false;
        t["repairSearch"]={{"key",key},{"base",t.at("hash")},{"spec",project.spec},
            {"tests",fingerprint(v)},{"proposals",arr()},{"at",t.at("calls")}};
        t["loop"]=false;t["stalled"]=false;t["submitted"]=false;
        t.erase("excerpt");t.erase("switchedAt");
        record(t,"search","Same open failures after a fresh start. Requesting independent scratch proposals.");
        return true;
    }
    Json request={{"key",key},{"goal",goal},{"base",t.at("hash")},{"after",t.at("calls")},
        {"open",pick(v,{"passed","count","pass"})}};
    // Preserve all work. A checked ancestor is a reference, never a silently
    // restored answer. Only explicit changes can replace any current file.
    t["handoff"]=request;
    t["loop"]=false;t["stalled"]=false;
    t.erase("excerpt");t.erase("switchedAt");
    record(t,"recovery","Fresh context requested for "+goal+". The current workspace and evidence are intact.");
    return true;
}
void Turn::close_handoff(const string& mode,bool invalid){
    auto& t=state;
    if(!has(t,"handoff"))return;
    auto row=t.at("handoff");
    row["action"]=mode;row["call"]=t.at("calls");row["invalid"]=invalid;
    row["changed"]=text(row,"base")!=text(t,"hash");
    row["submitted"]=flag(t,"submitted");
    t["recoveries"].push_back(row);
    t.erase("handoff");
}
string Turn::strategy_prompt()const{
    const auto& t=state;
    const auto& request=t.at("handoff");
    auto goal=text(request,"goal");
    string message="The previous process stalled. This is a new context. Reconstruct the goal from the actual request and files. "
        "Preserve correct work. Do not rely on an earlier agent's conclusion. ";
    if(goal=="deliver")return message+R"(Independently decide whether delivery is justified. If so return {"done":"facts, evidence and limitations"}. If not, repair the specific omission. Do not ask for unchanged content.)";
    if(goal=="challenge")return message+"Address this objection with one concrete fix, or refute it with source evidence in a rebuttal. "+
        pick(field(t,"review"),{"verdict","evidence"}).dump();
    if(goal=="construct"&&env.compute&&options.guided&&!project.code())return message+
        "Use an isolated C++ calculation to test a different approach. Process the original inputs directly. Inspect the returned trial before adopting it.";
    if(goal=="construct"&&env.calculator&&!project.code())return message+
        "Use an executable query on the available data to compute the result. Inspect the shape with SELECT if unsure. Save output only when the calculation is justified.";
    if(goal=="construct")return message+"Produce the first concrete edit. The current files and the open failures are included.";
    return message+"Trace the first visible mismatch backwards. Try a different algorithm. Compare checked revisions before discarding a previous success. "
        "Use only a focused experiment, explicit restoration or checked edit to change the result.";
}
} // namespace proof
