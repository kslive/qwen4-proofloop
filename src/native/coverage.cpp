#include "engine.hpp"
#include <sstream>
namespace proof {
// Preserve what the operator wrote. No model can remove a paragraph, an
// output or a clarification by drafting a shorter plan.
Json obligations(const Brief& b){
    auto rows=obj();
    auto add=[&](const string& prefix,const string& name,const string& value){
        std::istringstream input(value);string line;
        int n=0;
        while(std::getline(input,line)){
            auto body=trim(line);
            if(!body.empty())rows[prefix+std::to_string(++n)]={{"source",name},{"text",body}};
        }
    };
    add("R","request",b.request);
    add("C","contract",b.contract);
    add("U","update",b.update);
    int n=0;
    for(const auto& [path,type]:b.outputs.items()){
        rows["F"+std::to_string(++n)]={{"path",path},{"format",type}};
    }
    require(!rows.empty()&&n>0,"empty-obligations");
    return rows;
}
namespace {
void eligible(const Json& t){
    const auto& v=field(t,"review");const auto& checks=field(t,"tests");
    for(const auto& r:{&v,&checks})
        require(text(*r,"hash")==text(t,"hash")&&text(*r,"spec")==text(t,"spec"),"evidence-on-different-revision");
    require(flag(t,"assurance")&&!flag(t,"worker")&&text(t,"arm")=="full"&&flag(t,"planOK")&&flag(t,"updated")&&
        flag(t,"submitted")&&nonempty(field(t,"summary"))&&flag(checks,"pass")&&flag(checks,"sealed")&&
        !flag(checks,"fresh")&&flag(v,"recorded")&&text(v,"verdict")=="pass","coverage-prerequisites");
}
Json validate(const Project& p,const Json& t,const Json& op){
    eligible(t);
    const auto& items=field(op,"items");
    require(exactly(op,{"decision","items"})&&text(op,"decision")=="ready"&&items.is_array()&&!items.empty(),
            "need-ready-with-items-or-issue-with-id-and-why");
    const auto required=obligations(p.brief);
    auto missing=required;
    Json evidence=arr();
    for(const auto& row:items){
        const auto& ids=field(row,"ids");const auto& path=text(row,"path");
        require(exactly(row,{"ids","path","quote","why"})&&ids.is_array()&&!ids.empty()&&
            field(row,"quote").is_string()&&nonempty(field(row,"why")),"each-item-needs-ids-path-quote-why");
        require(has(p.brief.outputs,path),"cite-an-actual-output-for-"+clip(ids.dump(),88));
        const auto& data=text(t.at("files"),path);
        const auto& needle=text(row,"quote");
        const auto pos=data.find(needle);
        require((data.empty()||!needle.empty())&&pos!=string::npos,"copy-an-exact-snippet-from-"+clip(path,90));
        for(const auto& id:ids){
            const auto key=str(id);
            require(has(required,key),"unknown-obligation-"+clip(key,60));
            if(has(required.at(key),"path"))
                require(path==text(required.at(key),"path"),"wrong-output-for-"+key);
            missing.erase(key);
        }
        evidence.push_back({{"path",path},{"ids",ids},{"offset",pos},{"length",needle.size()},{"file",sha(data)}});
    }
    require(missing.empty(),"uncovered-obligations-"+clip(Json(keys(missing)).dump(),260));
    Json proof={{"decision","ready"},{"required",required.size()},{"covered",required.size()},
        {"recorded",true},{"spec",p.spec},{"hash",fingerprint(t.at("files"))},{"claim",sha(text(t,"summary"))},
        {"evidence",fingerprint(Json::array({t.at("contractId"),t.at("review"),t.at("tests")}))},
        {"obligations",fingerprint(required)},{"response",op},{"anchors",std::move(evidence)},{"call",t.at("calls")}};
    proof["receipt"]=fingerprint(proof);
    return proof;
}
}
string Turn::assess_coverage(const Json& op){
    auto& t=state;
    eligible(t);
    if(text(op,"decision")=="issue"){
        const auto id=text(op,"id");
        require(exactly(op,{"decision","id","why"})&&nonempty(field(op,"why"))&&
            has(obligations(project.brief),id),"state-one-listed-id-and-why");
        const auto finding="Unresolved obligation "+id+". "+text(op,"why");
        assess_review({{"verdict","issue"},{"evidence",finding}});
        return finding;
    }
    auto proof=validate(project,t,op);
    t["coverage"]=std::move(proof);
    return "Independent evidence recorded for every obligation.";
}
void verify_coverage(const Project& p,const Json& t){
    if(!has(t,"coverage")){
        require(!flag(t,"assurance")||text(t,"stop")!="freeze","missing-independent-coverage");
        return;
    }
    const auto& row=t.at("coverage");
    require(same(row,validate(p,t,row.at("response"))),"mismatched-coverage");
    require(num(row,"call")==num(t,"calls")&&!t.at("meter").empty()&&
        text(t.at("meter").back(),"action")=="coverage"&&!flag(t.at("meter").back(),"invalid"),"missing-coverage-call");
}
} // namespace proof
