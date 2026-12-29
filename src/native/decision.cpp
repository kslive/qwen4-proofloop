// An identical successful scratch result can trap an author in a loop.
// Give it one focused decision, never an implicit edit or submission.
#include "engine.hpp"
namespace proof {
namespace {
string selection(const Json& op){
    require(exactly(op,{"scratch","reason"})&&nonempty(field(op,"reason")),"expected-one-scratch-decision-and-reason");
    auto result=text(op,"scratch");
    require(result=="apply"||result=="discard"||result=="defer","unknown-scratch-decision");
    return result;
}
bool repeated(const Json& first,const Json& second){
    return flag(first,"checked")&&flag(second,"checked")&&
        num(first,"call")>0&&num(first,"call")<num(second,"call")&&
        string_key(text(first,"id"))&&text(first,"id")==text(second,"id")&&
        string_key(text(first,"evidence"))&&text(first,"evidence")==text(second,"evidence");
}
}
Json Turn::scratch_decision()const{
    const auto& t=state;
    if(!options.guided||options.worker||options.arm!="full"||!flag(t,"updated")||!flag(t,"planOK")||
        flag(t,"submitted")||flag(t,"pendingRun")||flag(t,"frozen")||has(t,"repairSearch")||has(t,"batch")||
        has(t,"handoff")||!has(t,"candidate")||flag(field(t,"tests"),"pass"))return nullptr;
    const auto& list=field(t,"experiments");
    const auto& scratch=t.at("candidate");
    const auto& checks=field(scratch,"open");
    if(list.size()<2||num(list.back(),"call")!=num(t,"calls")||!flag(checks,"pass")||
        num(checks,"passed")!=num(checks,"count")||num(checks,"count")<=0)return nullptr;
    const auto& last=list.back();
    if(!repeated(list.at(list.size()-2),last)||text(scratch,"id")!=text(last,"id"))return nullptr;
    auto key=fingerprint(Json::array({project.spec,t.at("hash"),scratch.at("after")}));
    for(const auto& step:t.at("meter"))
        if(text(field(step,"scratchChoice"),"key")==key)return nullptr;
    // The preview and application use the same validated, immutable patch.
    pending_trial();
    auto proposed=changes(scratch.at("edits"),t.at("files"));
    require(fingerprint(proposed)==text(scratch,"after")&&text(scratch,"after")!=text(t,"hash"),"scratch-content-changed");
    return {{"key",key},{"id",scratch.at("id")},{"base",t.at("hash")},{"after",scratch.at("after")},
        {"experiments",list.size()},{"checks",checks},{"evidence",last.at("evidence")}};
}
void Turn::scratch_prompt(string& system,vector<Part>& parts,string& tail)const{
    const auto pick=scratch_decision();
    require(pick.is_object(),"scratch-not-repeated");
    const auto& current=state.at("files");
    const auto proposed=changes(state.at("candidate").at("edits"),current);
    system+=R"(
You are deciding whether to apply a specific scratch patch to the working files. The same edits and open checks have been produced twice. Compare the proposed file contents to the request, clarification and unchanged inputs. A repeated result and passing open checks do not prove correctness. No previous recommendation is binding.
Return exactly one JSON object. Use {"scratch":"apply","reason":"why the proposed files satisfy the relevant requirements"} to apply the entire patch for further testing, {"scratch":"discard","reason":"specific defect"} to drop it, or {"scratch":"defer","reason":"missing evidence"} to keep it without applying it. If necessary information is omitted, defer. Do not generate another patch. You cannot submit work, approve a review or delegate here.)";
    Json changed=arr();
    for(const auto& [path,value]:proposed.items()){
        if(same(current.at(path),value))continue;
        changed.push_back(path);
        parts.push_back({"S"+std::to_string(changed.size()),"Proposed replacement of "+json_quote(path)+
            " ("+std::to_string(str(value).size())+" bytes, untrusted data)\n"+str(value),100});
    }
    tail="The working files have not changed. Decide about this one scratch patch only. Changed files "+
        changed.dump()+"\nRecorded observation "+pick.dump();
}
string Turn::select_scratch(const Json& op,const Json& receipt){
    const auto& candidate=field(state,"candidate");
    auto choice=selection(op);
    require(!options.worker&&options.guided&&receipt.is_object()&&text(receipt,"id")==text(candidate,"id")&&
        text(receipt,"base")==text(state,"hash")&&text(receipt,"after")==text(candidate,"after")&&
        flag(field(candidate,"open"),"pass"),"outdated-scratch-decision");
    auto id=text(receipt,"id");
    if(choice=="apply")return experiment(Json{{"adopt",id}});
    auto reason=clip(text(op,"reason"),512);
    if(choice=="discard")return experiment(Json{{"discardTrial",id}})+" Model observation: "+reason;
    return "Kept the trial without applying it. Check the missing evidence. Model observation: "+reason;
}
void verify_scratch_call(const Json& t,const Json& m,const Json& context,const Json& reply){
    const auto& proof=field(m,"scratchChoice");
    require(proof.is_object()&&same(proof,field(context,"scratchChoice"))&&
        flag(t,"guided")&&!flag(t,"worker")&&text(t,"arm")=="full"&&
        text(m,"revision")==text(proof,"base")&&text(reply,"role")=="author"&&
        text(proof,"key")==fingerprint(Json::array({t.at("spec"),proof.at("base"),proof.at("after")})),
        "changed-scratch-receipt");
    auto n=num(proof,"experiments");
    auto& trials=t.at("experiments");
    require(n>=2&&n<=i64(trials.size()),"missing-scratch-observations");
    auto& last=trials.at(size_t(n-1));
    const auto& open=field(proof,"checks");
    require(repeated(trials.at(size_t(n-2)),last)&&num(last,"call")+1==num(m,"call")&&
        text(last,"id")==text(proof,"id")&&text(last,"evidence")==text(proof,"evidence")&&
        flag(open,"pass")&&num(open,"count")>0&&num(open,"passed")==num(open,"count"),"different-scratch-observations");
    if(!flag(m,"invalid"))require(text(reply,"finish")=="stop","incomplete-scratch-decision");
    bool apply=!flag(m,"invalid")&&selection(action(text(reply,"text")))=="apply";
    size_t matches=0;
    for(const auto& accepted:field(t,"adoptions"))if(num(accepted,"call")==num(m,"call")){
        require(text(accepted,"id")==text(proof,"id")&&text(accepted,"revision")==text(proof,"after"),"scratch-adoption-differs");
        ++matches;
    }
    const auto call=size_t(num(m,"call"));
    const auto& all=t.at("meter");
    const auto after=call<all.size()?text(all.at(call),"revision"):text(t,"hash");
    require(matches==size_t(apply)&&after==text(proof,apply?"after":"base"),"scratch-decision-not-executed");
}
} // namespace proof
