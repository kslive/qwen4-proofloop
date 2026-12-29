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
optional<string> Turn::salvage(string_view raw){
    if(!options.guided||options.worker||options.arm!="full"||!flag(state,"updated")||!flag(state,"planOK"))
        return std::nullopt;
    auto draft=structural_draft(raw);
    if(!draft)return std::nullopt;
    try{
        auto checked=experiment(Json{{"trial",{{"changes",draft->at("changes")}}}});
        auto id=text(state.at("candidate"),"id");
        auto info=pick(*draft,{"byte","before","expected","operation"});
        info["id"]=id;info["call"]=num(state,"calls")+1;
        state["drafts"].push_back(info);
        return "Invalid JSON. No edit was applied. A possible delimiter correction was tested in isolation. "+
            info.dump()+"\n"+checked+"\nInspect with "+Json{{"inspect",id}}.dump()+
            ". If correct explicitly adopt with "+Json{{"adopt",id}}.dump()+". Otherwise submit a new action.";
    }catch(const Error&){return std::nullopt;}
}
} // namespace proof
