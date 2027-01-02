#include "engine.hpp"

namespace proof {
// A broken command never executes. If one delimiter edit at the first mismatch
// yields a unique edit-only object, offer an independently checked draft.
// No string, file content, target, key or scalar token can be invented.
optional<Json> structural_draft(string_view source){
    string body=trim(source);
    if(body.empty()||body.front()!='{'||body.back()!='}')return std::nullopt;
    vector<char> expected;
    bool quoted=false,escaped=false;
    for(size_t n=0;n<body.size();n++){
        auto c=body[n];
        if(quoted){
            if(escaped){escaped=false;continue;}
            if(c=='\\')escaped=true;
            else if(c=='"')quoted=false;
            continue;
        }
        if(c=='"'){quoted=true;continue;}
        if(c=='{'||c=='['){
            if(expected.size()>=128)return std::nullopt;
            expected.push_back(c=='{'?'}':']');continue;
        }
        if(c!='}'&&c!=']')continue;
        if(expected.empty())return std::nullopt;
        if(c==expected.back()){expected.pop_back();continue;}
        if(expected.size()<2)return std::nullopt;
        optional<Json> unique;
        for(int variant=0;variant<4;variant++){
            auto draft=body;
            if(variant==0)draft.erase(n,1);
            else if(variant==1)draft.insert(n,1,expected.back());
            else if(variant==2)draft[n]=expected.back();
            else{
                if(n+1==draft.size()||draft[n+1]!=expected.back())continue;
                std::swap(draft[n],draft[n+1]);
            }
            Json op;
            try{op=parse(draft);}catch(const Error&){continue;}
            if(!only(op,{"changes","run"})||!field(op,"changes").is_array()||op.at("changes").empty()||
                (has(op,"run")&&!op.at("run").is_boolean()))return std::nullopt;
            if(unique&&!same(unique->at("changes"),op.at("changes")))return std::nullopt;
            unique=Json{{"byte",n},{"operation",variant==0?"delete":variant==1?"insert":variant==2?"replace":"transpose"},
                {"changes",op.at("changes")},{"before",string(1,c)},{"expected",string(1,expected.back())}};
        }
        return unique;
    }
    return std::nullopt;
}
namespace {
// A model can start a Markdown code block even when asked for bare JSON.
// Accept exactly one complete changes object for isolated testing. No
// prose, extra commands, duplicate keys or edits to the JSON itself.
optional<Json> marked_draft(string_view source){
    string body=trim(source);
    if(!body.starts_with("```json\n")&&!body.starts_with("```json\r\n"))return std::nullopt;
    body.erase(0,body.find('\n')+1);
    if(body.ends_with("\n```"))body.resize(body.size()-4);
    if(body.find("```")!=string::npos)return std::nullopt;
    Json op;
    try{op=parse(body);}catch(const Error&){return std::nullopt;}
    const auto& edits=field(op,"changes");
    if(!only(op,{"changes","run"})||!edits.is_array()||edits.empty()||
       (has(op,"run")&&!op.at("run").is_boolean()))return std::nullopt;
    return Json{{"operation","json-fence"},{"changes",edits}};
}
}
optional<string> Turn::salvage(string_view raw){
    if(!options.guided||options.worker||options.arm!="full"||!flag(state,"updated")||!flag(state,"planOK"))
        return std::nullopt;
    auto draft=structural_draft(raw);
    if(!draft&&focus_enabled(project.brief,options))draft=marked_draft(raw);
    if(!draft)return std::nullopt;
    try{
        auto checked=experiment(Json{{"trial",{{"changes",draft->at("changes")}}}});
        auto id=text(state.at("candidate"),"id");
        auto info=pick(*draft,{"byte","before","expected","operation"});
        info["id"]=id;info["call"]=num(state,"calls")+1;
        state["drafts"].push_back(info);
        const string message=text(info,"operation")=="json-fence"?
            "Markup around an edit. No edit was applied. The JSON changes were tested in isolation. ":
            "Invalid JSON. No edit was applied. A possible delimiter correction was tested in isolation. ";
        return message+
            info.dump()+"\n"+checked+"\nInspect with "+Json{{"inspect",id}}.dump()+
            ". If correct explicitly adopt with "+Json{{"adopt",id}}.dump()+". Otherwise submit a new action.";
    }catch(const Error&){return std::nullopt;}
}

// An invalid operation stays invalid. For a failed repair, check a
// possible path correction in isolation. All original strings must be
// present in the same snapshot. No partial edits or approximate matches.
optional<string> Turn::misplaced(const Json& op){
    const auto& b=project.brief;
    const auto& tests=field(state,"tests");
    if(!focus_enabled(b,options)||options.team||!flag(state,"updated")||!flag(state,"planOK")||
       has(state,"candidate")||has(state,"batch")||has(state,"repairSearch")||
       !flag(tests,"sealed")||flag(tests,"fresh")||flag(tests,"pass")||
       text(tests,"hash")!=text(state,"hash")||text(tests,"spec")!=project.spec)return {};
    if(!only(op,{"changes","run","note"})||!flag(op,"run"))return {};
    // The rejected note is never copied into the trial or the next prompt.
    if(has(op,"note")&&(text(op,"note").size()>4096||!nonempty(op.at("note"))))return {};
    const auto& edits=field(op,"changes");
    if(!edits.is_array()||edits.size()<2||edits.size()>16)return {};
    for(const auto& item:field(state,"drafts"))
        if(text(item,"operation")=="file-hint"&&text(item,"base")==text(state,"hash"))return {};

    const auto& files=state.at("files");
    const auto& path=text(edits.front(),"path");
    if(!has(b.outputs,path)||!has(files,path))return {};
    size_t bytes=0;
    for(const auto* group:{&files,&b.inputs})
        for(const auto& body:*group)bytes+=str(body).size();
    if(bytes>8*MiB)return {};

    // Require at least one match in the declared file. Every missing
    // span must point to a single other output. A read-only hit, a second
    // match (even overlapping) or a dependent edit rules out a suggestion.
    struct Range {string name;size_t start,end;};
    vector<Range> spans;
    string other;
    string declared=str(files.at(path));
    Json positions=arr(),patch=arr();
    for(const auto& e:edits){
        if(!exactly(e,{"path","old","new"})||text(e,"path")!=path||
           !field(e,"new").is_string()||text(e,"new").size()>32768)return {};
        const auto& old=text(e,"old");
        if(old.empty()||old.size()>8192||old==text(e,"new")||trim(old).empty())return {};
        const auto& current=str(files.at(path));
        auto at=current.find(old);
        string target=path;
        // An earlier replacement might make the original path valid.
        // Never redirect a match that could be intentional in edit order.
        const auto live=declared.find(old);
        if(at!=string::npos){
            if(current.find(old,at+1)!=string::npos||live==string::npos||
               declared.find(old,live+1)!=string::npos)return {};
            declared.replace(live,old.size(),text(e,"new"));
        }else{
            if(live!=string::npos||trim(old).size()<24)return {};
            for(const auto& body:b.inputs)if(str(body).find(old)!=string::npos)return {};
            for(const auto& [name,body]:files.items()){
                if(name==path)continue;
                auto pos=str(body).find(old);
                if(pos==string::npos)continue;
                if(at!=string::npos||!has(b.outputs,name)||str(body).find(old,pos+1)!=string::npos||
                   (!other.empty()&&other!=name))return {};
                other=target=name;
                at=pos;
            }
            if(at==string::npos)return {};
            positions.push_back(patch.size()+1);
        }
        for(const auto& span:spans)
            if(span.name==target&&at<span.end&&span.start<at+old.size())return {};
        spans.push_back({target,at,at+old.size()});
        patch.push_back(e);
        patch.back()["path"]=target;
    }
    if(positions.empty()||positions.size()==edits.size())return {};
    try{
        auto result=experiment(Json{{"trial",{{"changes",patch}}}});
        const auto id=text(state.at("candidate"),"id");
        Json info={{"operation","file-hint"},{"call",num(state,"calls")},{"id",id},
                   {"from",path},{"to",other},{"positions",positions}};
        auto record=info;
        record["base"]=state.at("hash");
        state["drafts"].push_back(std::move(record));
        return "Rejected edit. Current files unchanged. Tested one possible correction in isolation. "
            "Only the file name changed at the listed positions, counting from one. "
            "Check both files before accepting. "+info.dump()+"\n"+result;
    }catch(const Error&){return {};}
}
} // namespace proof
