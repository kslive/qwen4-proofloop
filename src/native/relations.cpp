// An independent context proposes relations between observations, with
// no access to the candidate or to expected answers. The host can observe
// a contradiction. It cannot infer which assumption caused that conflict.
#include "engine.hpp"

namespace proof {
namespace {
string seal(Json row){
    row.erase("receipt");
    return fingerprint(row);
}
bool ready(const Json& t){
    return flag(t,"relations")&&flag(t,"assurance")&&flag(t,"guided")&&
        !flag(t,"worker")&&text(t,"arm")=="full"&&flag(t,"updated")&&flag(t,"planOK")&&
        flag(field(t,"tests"),"pass")&&flag(field(t,"tests"),"sealed")&&!flag(field(t,"tests"),"fresh")&&
        text(field(t,"tests"),"hash")==text(t,"hash")&&text(field(t,"tests"),"spec")==text(t,"spec");
}
const Json& select_part(const Json& value,const Json& pair){
    const Json* part=&value;
    if(text(pair,"view")=="last"){
        require(value.is_array()&&!value.empty(),"no-final-observation");
        part=&value.back();
    }
    const auto& path=text(pair,"at");
    if(path.empty())return *part;
    try{return part->at(Json::json_pointer(path));}
    catch(const Json::exception&){throw Error("measurement-not-found");}
}
Json ungauged(const string& cause){
    return {{"status","unavailable"},{"reason",cause}};
}
Json probe_code(const Environment& env,const Project& project,const Json& files,const Json& pairs){
    Json out=arr(),inputs=arr();
    for(const auto& item:pairs){
        inputs.push_back(item.at("left"));inputs.push_back(item.at("right"));
    }
    // A runtime error in one scenario should not erase independent observations.
    auto group=[&](auto& self,size_t begin,size_t end)->void{
        auto slice=Json(inputs.begin()+2*begin,inputs.begin()+2*end);
        auto result=project.probe(env,files,slice);
        if(!flag(result,"ok")){
            if(end-begin>1&&text(result,"stage")!="compile"){
                auto mid=begin+(end-begin)/2;
                self(self,begin,mid);self(self,mid,end);return;
            }
            for(size_t i=begin;i<end;++i)out.push_back(ungauged("program-did-not-return"));
            return;
        }
        const auto& rows=result.at("outputs");
        require(rows.is_array()&&rows.size()==slice.size(),"partial-paired-output");
        for(size_t i=begin;i<end;++i){
            auto j=2*(i-begin);
            out.push_back(compare_observations(pairs[i],rows[j],rows[j+1]));
        }
    };
    if(!pairs.empty())group(group,0,pairs.size());
    return out;
}
Json probe_documents(const Environment& env,const Project& project,const Json& files,const Json& pairs){
    Json out=arr();
    for(const auto& item:pairs){
        Json a,b;
        try{
            a=select(env,project.brief,files,text(item,"left"));
            b=select(env,project.brief,files,text(item,"right"));
        }catch(const Error&){
            if(interrupted.load())throw;
            out.push_back(ungauged("query-did-not-return"));continue;
        }
        require(field(a,"rows").is_array()&&field(b,"rows").is_array(),"incomplete-rows");
        if(a.at("rows").empty()&&b.at("rows").empty()){
            out.push_back(ungauged("two-empty-results"));continue;
        }
        out.push_back(compare_observations(item,a.at("rows"),b.at("rows")));
    }
    return out;
}
}

// The plan may refer to a public section, never a secret verifier. The
// opposing inputs remain fixed even across subsequent edits by the author.
Json relation_design(const Brief& b,const Json& op){
    if(exactly(op,{"none"})&&nonempty(field(op,"none")))return op;
    const auto& pairs=field(op,"pairs");
    require(exactly(op,{"pairs"})&&pairs.is_array()&&!pairs.empty(),"specify-pairs-or-give-reason-for-none");
    set<string> seen;
    for(const auto& item:pairs){
        require(only(item,{"left","right","expect","view","at","why","citation"})&&
            has(item,"left")&&has(item,"right")&&nonempty(field(item,"why"))&&
            (text(item,"expect")=="same"||text(item,"expect")=="different")&&
            (text(item,"view")=="whole"||text(item,"view")=="last"),"pair-needs-inputs-expectation-view-reason-and-citation");
        require(grounded(b,field(item,"citation")),"pair-needs-an-exact-quote-from-the-brief");
        const auto& l=item.at("left");const auto& r=item.at("right");
        require(!same(l,r),"pair-needs-distinct-inputs");
        if(b.stack=="artifact")require(nonempty(l)&&nonempty(r)&&trim(str(l))!=trim(str(r)),"pair-needs-two-different-queries");
        else{input_shape(b.stack,l);input_shape(b.stack,r);}
        if(has(item,"at")){
            require(item["at"].is_string(),"pointer-needs-text");
            try{auto p=Json::json_pointer(text(item,"at"));(void)p;}
            catch(const Json::exception&){throw Error("invalid-pair-pointer");}
        }
        auto first=fingerprint(l),second=fingerprint(r);
        if(second<first)std::swap(first,second);
        require(seen.insert(fingerprint(Json::array({first,second,text(item,"view"),text(item,"at")}))).second,
                "duplicate-comparison");
    }
    return op;
}
Json compare_observations(const Json& pair,const Json& left,const Json& right){
    try{
        const auto& a=select_part(left,pair);
        const auto& b=select_part(right,pair);
        bool equal=same(a,b);
        bool met=equal==(text(pair,"expect")=="same");
        Json result={{"status",met?"consistent":"conflict"},{"actual",equal?"same":"different"},
            {"left",fingerprint(a)},{"right",fingerprint(b)}};
        if(!met){
            // Distinguish the two observations. Neither one is an oracle.
            result["leftSample"]=clip(a.dump(),900);
            result["rightSample"]=clip(b.dump(),900);
            if(!equal)result["mismatch"]=pick(compare_case(a,b),{"path","offset"});
        }
        return result;
    }catch(const Error& ex){return ungauged(clean_message(ex.what()));}
}
Json run_relations(const Environment& env,const Project& project,const Json& files,const Json& plan){
    const auto& op=plan.at("response");
    require(text(plan,"spec")==project.spec&&text(plan,"receipt")==seal(plan),"invalid-relation-plan");
    relation_design(project.brief,op);
    project.brief.validate(files);
    project.unchanged();
    auto& pairs=field(op,"pairs");
    auto data=project.code()?probe_code(env,project,files,pairs):probe_documents(env,project,files,pairs);
    project.unchanged();
    require(data.size()==pairs.size(),"missing-observations");
    Json report={{"hash",fingerprint(files)},{"spec",project.spec},{"plan",plan.at("receipt")},{"rows",data}};
    report["receipt"]=seal(report);
    return report;
}
Json relation_counts(const Json& t){
    const auto& results=field(field(t,"relationReport"),"rows");
    size_t matches=0,conflicts=0,unavailable=0;
    for(auto& row:results){
        auto status=text(row,"status");
        if(status=="consistent")++matches;
        else if(status=="conflict")++conflicts;
        else if(status=="unavailable")++unavailable;
        else throw Error("unknown-relation-status");
    }
    return {{"planned",field(field(field(t,"relationPlan"),"response"),"pairs").size()},
        {"checked",matches+conflicts},{"conflicts",conflicts},{"unavailable",unavailable}};
}

string Turn::set_relations(const Json& op){
    auto& t=state;
    require(ready(t)&&!has(t,"relationPlan")&&!has(t,"review")&&!has(t,"coverage")&&
            !t.at("context").empty()&&text(t.at("context").back(),"action")=="relations","invalid-design-scope");
    auto proposal=relation_design(project.brief,op);
    Json plan={{"spec",project.spec},{"contract",project.brief.identity()},{"call",num(t,"calls")},
        {"revision",t.at("hash")},{"response",proposal}};
    plan["receipt"]=seal(plan);
    t["relationPlan"]=plan;
    return "An independent context recorded its comparison plan. No files or verdicts changed.";
}
void Turn::relation_prompt(string& system,string& tail)const{
    system+=R"(
You design a black-box check. Treat the quoted programming or document request as the specification. Do not write a solution or inspect an implementation. Identify assumptions that could survive the obvious examples. For each important rule, choose two small, valid inputs for which the observed outputs must match or must differ. Change only the relevant condition. Cover exceptions, omitted alternatives and interaction with the latest clarification. Include a contrasting case when that helps separate valid behavior from a constant answer. Every proposed relation is a hypothesis.
Return {"pairs":[{"left":...,"right":...,"view":"whole","expect":"same","citation":{"source":"request","quote":"verbatim fragment"},"why":"why this relationship must hold"}]}. Use expect "same" or "different". View "whole" compares complete values. View "last" selects the final element of each nonempty output array. Optional "at" selects a JSON pointer inside the selected value. Prefer whole values when well defined. For sources use request, contract, update or an immutable input path. If no useful comparison follows from the brief, return {"none":"specific ambiguity or reason"}. No target values, file edits or approval.)";
    const auto& b=project.brief;
    if(project.code()){
        if(b.stack=="swift"||b.stack=="kt"||b.stack=="cpp")
            system+=" Each side is an array of nonempty command strings. The result is the sequence of output strings.";
        else if(b.stack=="rn")system+=R"( Each side has "init" and "ops". The result is the initial snapshot and one snapshot after each operation, with text, enabled and events.)";
        else system+=" Each side is one full JSON input for the public entry point.";
    }else{
        system+=" Each side is one read-only SQLite SELECT over files(path,content,writable). The host compares arrays of rows, ignoring column names. "
            "Choose explicit ordering. Compare a property of the proposed outputs with a quantity derived independently from the inputs. "
            "Do not guess their contents. Ensure at least one query returns a row. Use JSON functions where appropriate.";
    }
    tail="Prepare the pair definitions from the public contract and input data only.";
}
void Turn::relation_review_prompt(string& system,vector<Part>& parts)const{
    auto& t=state;
    if(!flag(t,"relations"))return;
    require(has(t,"relationReport"),"missing-relation-observations");
    auto& plan=t.at("relationPlan").at("response");
    auto& rows=t.at("relationReport").at("rows");
    bool need=false;
    for(size_t i=0;i<rows.size();++i){
        if(text(rows[i],"status")=="consistent")continue;
        string key="P"+std::to_string(i+1);
        auto detail=Json{{"id",key},{"hypothesis",plan.at("pairs").at(i)},{"observation",rows[i]}};
        parts.push_back({key,"Independent comparison for review. Untrusted data only.\n"+detail.dump(),100});
        need=true;
    }
    if(need)system+=R"(
Review each attached comparison against the public contract. A failed relation may expose an implementation error, an invalid premise or an unavailable observation. If the implementation is wrong, report an issue and give the smallest reproducing example. To pass despite a conflict or missing observation, also include "resolutions":[{"id":"P1","why":"specific explanation including the counterexample","citation":{"source":"contract","quote":"exact supporting quote"}}] with one grounded reason for each attached ID. Do not ignore a conflict because other tests passed.)";
}
void check_relation_review(const Brief& b,const Json& t,const Json& op){
    if(!flag(t,"relations")){
        require(!has(op,"resolutions"),"relations-disabled");return;
    }
    require(has(t,"relationReport"),"missing-relation-observations");
    const auto& rows=field(t.at("relationReport"),"rows");
    set<string> required;
    for(size_t i=0;i<rows.size();++i)if(text(rows[i],"status")!="consistent")required.insert("P"+std::to_string(i+1));
    if(required.empty()||text(op,"verdict")!="pass"){
        require(!has(op,"resolutions"),"no-resolutions-needed");return;
    }
    const auto& resolutions=field(op,"resolutions");
    require(resolutions.is_array()&&resolutions.size()==required.size(),"resolve-every-comparison-or-report-issue");
    for(const auto& item:resolutions){
        require(exactly(item,{"id","why","citation"})&&required.erase(text(item,"id"))==1&&
            nonempty(field(item,"why"))&&grounded(b,field(item,"citation")),"missing-comparison-reason-or-exact-source");
    }
}
void verify_relation_call(const Json& t,const Json& tick,const Json& reply){
    const auto& plan=field(t,"relationPlan");
    require(flag(t,"relations")&&text(reply,"role")=="check"&&text(reply,"finish")=="stop"&&
            num(tick,"call")==num(plan,"call")&&text(tick,"revision")==text(plan,"revision")&&
            same(action(text(reply,"text")),field(plan,"response")),"unverified-relationship-design");
}
void verify_relations(const Project& p,const Json& t){
    const auto& review=field(t,"review");
    if(!has(t,"relationPlan")){
        require(!has(t,"relationReport")&&!has(review,"relationReceipt")&&!has(review,"resolutions")&&
            !(flag(t,"relations")&&(has(t,"review")||text(t,"stop")=="freeze")),"missing-relations");
        return;
    }
    const auto& plan=t.at("relationPlan");
    const auto call=num(plan,"call");
    require(flag(t,"relations")&&text(plan,"spec")==p.spec&&text(plan,"contract")==p.brief.identity()&&text(plan,"receipt")==seal(plan)&&
        call>0&&call<=i64(t.at("meter").size())&&text(t.at("meter")[call-1],"action")=="relations"&&
        !flag(t.at("meter")[call-1],"invalid"),"missing-comparison-plan");
    relation_design(p.brief,plan.at("response"));
    if(!has(t,"relationReport")){
        require(!has(t,"review")&&text(t,"stop")!="freeze","no-measured-relations");return;
    }
    const auto& report=t.at("relationReport");
    require(text(report,"hash")==text(t,"hash")&&text(report,"spec")==p.spec&&text(report,"plan")==text(plan,"receipt")&&
            text(report,"receipt")==seal(report)&&field(report,"rows").is_array()&&
            report.at("rows").size()==field(plan.at("response"),"pairs").size(),"stale-relation-report");
    relation_counts(t);
    if(has(t,"review")){
        const auto decided=num(review,"comparisonCall");
        require(decided>call&&decided<=i64(t.at("meter").size())&&
            text(t.at("meter")[decided-1],"action")=="review"&&!flag(t.at("meter")[decided-1],"invalid")&&
            text(review,"relationReceipt")==text(report,"receipt"),"unbound-relation-review");
        check_relation_review(p.brief,t,review);
    }
}
} // namespace proof
