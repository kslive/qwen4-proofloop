#include "engine.hpp"
namespace proof {
Journal::Journal(const Environment& e,fs::path d,string file):env(e),directory(std::move(d)),name(std::move(file)){
    private_dir(directory);
    require(name=="progress.sqlite"||name=="independent.sqlite","unexpected-journal");
    if(present(directory/name)){
        auto restored=invoke("restore");
        update(restored);
        previous=std::move(restored.at("data"));
    }
}
Json Journal::invoke(const string& op,const Json& input,string parameter)const{
    vector<string> args{(directory/name).string(),op};
    if(!parameter.empty())args.push_back(std::move(parameter));
    return env.tool("proofdb",std::move(args),input);
}
void Journal::update(const Json& r){
    require(has(r,"seq")&&has(r,"head")&&has(r,"pending"),"invalid-journal-state");
    seq=num(r,"seq");pending=num(r,"pending");head=text(r,"head");
}
void Journal::save(const Json& data){update(invoke("save",data,head));}
Json Journal::frame(i64 at)const{
    require(at>=1&&at<=seq,"unknown-snapshot");
    auto r=invoke("frame",nullptr,std::to_string(at));
    require(text(r,"head")==head&&num(r,"pending")==0,"revision-head-changed");
    return std::move(r.at("data"));
}
Json Journal::status()const{
    if(head=="root"&&!present(directory/name))return Json{{"head",head},{"seq",0},{"pending",0}};
    auto r=invoke("status");
    require(text(r,"head")==head,"revision-head-changed");
    return r;
}
Json Journal::effect(const string& kind,const string& id,const Json& intent,const string& decision,const Json& evidence){
    require(kind=="begin"||kind=="lookup"||kind=="settle","unknown-effect");
    Json payload{{"id",sha(id)},{"intent",fingerprint(intent)}};
    if(kind=="settle"){
        require(!evidence.is_null(),"missing-evidence");
        payload["result"]=decision;payload["proof"]=fingerprint(evidence);
    }
    auto r=invoke(kind,payload);
    update(r);
    return r.at("decision");
}

Inference local_client(const Environment& env,const string& path,bool team){
    auto send=[&env,path](const string& mode,Json request){
        request["model"]=model;request["source"]="synthetic-v1";
        auto response=env.tool("controller",{mode,path},request);
        require(text(response,"model")==model&&text(response,"role")==text(request,"role"),"foreign-model-response");
        return response;
    };
    Json probe={{"role","probe"},{"effort","off"}};
    Inference client;
    client.ask=[send](const Json& r){return send("infer",r);};
    client.count=[send,probe](const string& value){
        auto r=probe;r["user"]=value;
        i64 n=num(send("count",r),"tokens");
        require(n>0,"invalid-token-count");return n;
    };
    if(team)client.slots=size_t(std::max<i64>(1,num(send("capacity",probe),"slots",1)));
    return client;
}
} // namespace proof
