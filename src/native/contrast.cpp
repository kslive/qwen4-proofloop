// Compare hypotheses with observations. The live view never uses the operator's
// implementation or score. A mismatch is a useful probe, not proof of intent.
#include "project.hpp"
namespace proof {
string witness_kind(const Json& before,const Json& after,const Json& proposed){
    const bool old_matches=same(before,proposed);
    const bool new_matches=same(after,proposed);
    if(old_matches&&new_matches)return "both-match";
    if(old_matches)return "only-original-matches";
    if(new_matches)return "only-candidate-matches";
    return same(before,after)?"same-output-neither-matches":"distinct-outputs-neither-matches";
}
string witness_hint(const string& kind){
    if(kind=="both-match")return "Both revisions already match. Find a new input that exposes the earlier defect.";
    if(kind=="only-original-matches")return "The original alone matches. Check for a regression and derive the intended output from the contract.";
    if(kind=="only-candidate-matches")return "Only the candidate matches. This distinguishes the revisions but cannot prove your expectation. Check it independently.";
    if(kind=="same-output-neither-matches")return "Both return the same unexpected output. Check the first divergent step and the expectation independently.";
    if(kind=="distinct-outputs-neither-matches")return "Neither revision matches and they disagree. Derive a smaller example from the contract before editing.";
    throw Error("unknown-contrast");
}
string audit_witness(bool in_domain,const Json& claim,const Json& independent,const Json& before,const Json& after){
    const auto ok=[](const Json& run){
        return flag(run,"ok")&&field(run,"outputs").is_array()&&run.at("outputs").size()==1;
    };
    if(!in_domain)return "outside-input-contract";
    if(!ok(independent))return "reference-run-unavailable";
    if(!same(independent.at("outputs")[0],claim))return "incorrect-expectation";
    if(!ok(before))return "original-run-unavailable";
    if(same(before.at("outputs")[0],claim))return "does-not-expose-original-defect";
    if(!ok(after))return "candidate-run-unavailable";
    if(!same(after.at("outputs")[0],claim))return "candidate-does-not-fix-case";
    return "verified";
}
Json contrast_runs(const Json& inputs,const Json& before,const Json& after){
    require(inputs.is_array()&&!inputs.empty(),"need-probe-inputs");
    const auto size=inputs.size();
    Json report={{"inputs",size},{"status","unavailable"}};
    for(auto& [key,v]:vector<std::pair<string,const Json*>>{{"original",&before},{"candidate",&after}}){
        if(!flag(*v,"ok")){
            report[key]=pick(*v,{"ok","stage","error"});return report;
        }
        require(field(*v,"outputs").is_array()&&v->at("outputs").size()==size,"invalid-observation-count");
    }
    Json items=arr();
    for(size_t i=0;i<size;i++){
        const auto& a=before.at("outputs")[i];
        const auto& b=after.at("outputs")[i];
        if(!same(a,b)){
            auto d=compare_case(a,b);
            // Change the labels. An older version is not a trusted oracle.
            if(has(d,"expected")){d["original"]=d.at("expected");d.erase("expected");}
            if(has(d,"actual")){d["candidate"]=d.at("actual");d.erase("actual");}
            for(auto [k,v]:{std::pair{"expectedCode","originalCode"},{"actualCode","candidateCode"},
                             {"wantLength","originalLength"},{"gotLength","candidateLength"}})
                if(has(d,k)){d[v]=d.at(k);d.erase(k);}
            items.push_back({{"index",i},{"firstDifference",d}});
        }
    }
    report["status"]="observed";report["different"]=items.size();report["changes"]=std::move(items);
    return report;
}
} // namespace proof
