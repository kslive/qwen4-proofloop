#include "engine.hpp"
#include <thread>
namespace proof {
namespace {
Json request(const Project& p,const Json& files,const Json& jobs,i64 call){
    Json batch={{"model",model},{"synthetic",true},{"phase","dispatch"},{"base",fingerprint(files)},
        {"current",fingerprint(files)},{"spec",p.spec},{"jobs",jobs},{"files",keys(p.brief.outputs)},{"call",call}};
    batch["ticket"]=fingerprint(batch);
    return batch;
}
Options worker_options(const Json& t){
    Options o;
    o.pin=text(t,"pin");o.arm="control";o.effort=text(t,"effort");o.qwen_sampling=flag(t,"qwenSampling");
    o.forecast=false;o.worker=true;o.guided=false;o.force_compact=flag(t,"compact");
    return o;
}
Project assignment(const Project& p,const Json& snapshot,const Json& batch,size_t index){
    Project unit;
    const auto& job=batch.at("jobs").at(index);
    auto& b=unit.brief;
    b.id="worker-"+std::to_string(index);
    b.stack=p.brief.stack;
    b.request="Your assignment\n"+text(job,"goal")+"\nParent request for context only\n"+p.brief.request;
    if(!p.brief.update.empty())b.request+="\nLatest parent clarification\n"+p.brief.update;
    b.contract=p.brief.contract+"\nOwnership is restricted to the assigned output list. All other paths are read-only.";
    b.inputs=p.brief.inputs;
    for(const auto& [path,content]:snapshot.items()){
        if(contains(job.at("write"),path)){
            b.files[path]=content;b.outputs[path]=p.brief.outputs.at(path);
        }else b.inputs[path]=content;
    }
    unit.kind="worker";
    unit.spec=unit.origin=fingerprint(Json::array({"assignment",batch.at("ticket"),index,b.identity()}));
    return unit;
}
Json proposal(const Json& worker,const Json& snapshot,const Json& batch,size_t index){
    require(flag(worker,"worker")&&flag(worker,"frozen")&&!flag(worker,"waiting")&&
        worker.at("batches").empty()&&!has(worker,"batch"),"incomplete-worker");
    Json changed=arr();
    for(const auto& [name,content]:worker.at("files").items())if(snapshot.at(name)!=content)changed.push_back(name);
    auto p=pick(batch,{"ticket","base","spec","model"});
    p.update(pick(worker,{"submitted","calls","tokens","summary","stop"}));
    p["committed"]=true;p["index"]=index;p["changed"]=changed;p["revision"]=worker.at("hash");
    p["results"]=fingerprint(worker.at("meter"));
    return p;
}
Json collect(const Environment& env,const Project& p,const Json& snapshot,const fs::path& dir,
             const Json& batch,const Options& settings,Json& merged){
    Json reports=arr();
    for(size_t i=0;i<batch.at("jobs").size();i++){
        auto unit=assignment(p,snapshot,batch,i);
        auto worker=frozen_files(env,unit,dir/std::to_string(i),settings);
        reports.push_back(proposal(worker,snapshot,batch,i));
        for(const auto& path:reports.back().at("changed"))merged.at(str(path))=worker.at("files").at(str(path));
    }
    auto join=batch;
    join["phase"]="join";join["proposals"]=reports;join["current"]=fingerprint(snapshot);
    auto decision=env.tool("controller",{"assign"},join);
    if(text(decision,"action")!="join")merged=snapshot;
    p.brief.validate(merged);
    return {{"ticket",batch.at("ticket")},{"call",batch.at("call")},{"base",batch.at("base")},{"hash",fingerprint(merged)},
        {"jobs",batch.at("jobs")},{"decision",decision},{"reports",reports}};
}
}
optional<string> Turn::delegate(const Json& op){
    auto& t=state;
    auto batch=request(project,t.at("files"),op.at("delegate"),num(t,"calls")+1);
    try{
        auto permission=env.tool("controller",{"assign"},batch);
        require(text(permission,"action")=="dispatch","bad-assignment");
    }catch(const Error& e){
        require(!has(t,"batch"),"invalid-resumed-assignment");
        t["formatErrors"]=num(t,"formatErrors")+1;t["submitted"]=false;
        return "Assignments refused. "+clean_message(e.what());
    }
    const auto root=directory/"delegates"/text(batch,"ticket");
    private_dir(directory/"delegates");private_dir(root);
    bind_file(root/"dispatch.json",Json{{"batch",batch},{"snapshot",t.at("files")}});
    if(has(t,"batch"))require(same(batch,t.at("batch")),"changed-dispatch");
    else{t["batch"]=batch;save();}
    auto settings=worker_options(t);
    settings.can_start=options.can_start;
    const size_t count=batch.at("jobs").size();
    const size_t limit=std::min({client.slots,count,options.parallelism});
    require(limit>0,"empty-worker-capacity");
    // Process only independent assignments. The caller supplies one client.
    // Even with a single slot every assignment has an isolated durable context.
    std::atomic_size_t next=0;
    std::atomic_bool paused=false;
    vector<std::exception_ptr> errors(count);
    auto run=[&](){
        while(!paused.load()){
            auto i=next.fetch_add(1);
            if(i>=count)break;
            try{
                if(!settings.can_start()){paused.store(true);break;}
                auto unit=assignment(project,t.at("files"),batch,i);
                auto child=play(env,unit,root/std::to_string(i),settings,client);
                if(!flag(child,"frozen"))paused.store(true);
            }catch(...){errors[i]=std::current_exception();paused.store(true);}
        }
    };
    if(limit==1)run();
    else{
        vector<std::thread> active;
        try{for(size_t i=0;i<limit;++i)active.emplace_back(run);}
        catch(...){paused.store(true);for(auto& worker:active)worker.join();throw;}
        for(auto& worker:active)worker.join();
    }
    for(const auto& error:errors)if(error)std::rethrow_exception(error);
    if(paused.load())return std::nullopt;
    require(text(t,"hash")==text(batch,"base")&&!log.status().at("pending").get<i64>(),"changed-parent");
    auto merged=t.at("files");
    auto result=collect(env,project,t.at("files"),root,batch,settings,merged);
    bind_file(root/"result.json",result);
    auto joined=text(result.at("decision"),"action")=="join";
    auto msg=joined?commit(std::move(merged),true,"Batch verified. Rechecking the combined result."):"Batch discarded. An assignment did not finish.";
    t.erase("batch");t["submitted"]=false;
    t["batches"].push_back(result);
    Json notes=arr();
    for(const auto& r:result.at("reports"))notes.push_back(pick(r,{"index","changed","submitted","summary"}));
    return msg+"\nUntrusted worker reports\n"+notes.dump();
}
Json check_batches(const Environment& env,const Project& p,const fs::path& dir,const Json& t){
    i64 calls=0,tokens=0,workers=0,joined=0;
    set<i64> seen;
    require(flag(t,"assisted")||t.at("batches").empty(),"unexpected-delegation");
    for(const auto& batch:t.at("batches")){
        const auto call=num(batch,"call");
        const auto ticket=text(batch,"ticket");
        require(call>0&&call<=num(t,"calls")&&seen.insert(call).second&&string_key(ticket),"invalid-delegation-reference");
        const auto& meter=t.at("meter").at(call-1);
        auto receipt=read_json(dir/("turn-"+std::to_string(call)+".json"));
        auto op=action(text(receipt.at("result"),"text"));
        require(exactly(op,{"delegate"})&&text(meter,"revision")==text(batch,"base")&&
            fingerprint(receipt.at("result"))==text(meter,"resultHash"),"unauthorized-delegation");
        auto root=dir/"delegates"/ticket;
        auto initial=read_json(root/"dispatch.json");
        const auto& snapshot=initial.at("snapshot");
        p.brief.validate(snapshot);
        auto req=request(p,snapshot,op.at("delegate"),call);
        require(same(req,initial.at("batch"))&&text(req,"ticket")==ticket,"changed-dispatch");
        auto merged=snapshot;
        auto checked=collect(env,p,snapshot,root,req,worker_options(t),merged);
        require(same(batch,checked)&&same(checked,read_json(root/"result.json")),"changed-child-proposal");
        if(text(checked.at("decision"),"action")=="join")++joined;
        for(const auto& r:checked.at("reports")){calls+=num(r,"calls");tokens+=num(r,"tokens");++workers;}
    }
    return {{"calls",calls},{"tokens",tokens},{"workers",workers},{"batches",seen.size()},{"joined",joined}};
}
} // namespace proof
