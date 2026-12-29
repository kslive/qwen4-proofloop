#include "engine.hpp"
#include "prefix.hpp"
namespace proof {
namespace {
bool current(const Json& state){
    const auto& checks=field(state,"tests");
    return flag(state,"updated")&&flag(checks,"sealed")&&!flag(checks,"fresh")&&
        text(checks,"hash")==text(state,"hash")&&text(checks,"spec")==text(state,"spec");
}
Json outcomes(const Json& report){
    Json outcomes=obj();
    for(const string key:{"checks","observed"}){
        for(const auto& item:field(report,key)){
            if(has(item,"id")&&field(item,"ok").is_boolean()){
                const string label=(key=="checks"?"group ":"case ")+text(item,"id");
                outcomes[label]=flag(item,"ok");
            }
        }
    }
    return outcomes;
}
Json file_ids(const Json& files){
    Json ids=obj();
    for(const auto& [p,x]:files.items())ids[p]=sha(str(x));
    return ids;
}
}
void Turn::test(){
    auto& t=state;
    auto r=project.evaluate(env,t.at("files"));
    require(text(r,"hash")==text(t,"hash")&&text(r,"spec")==project.spec&&flag(r,"sealed")&&!flag(r,"fresh"),"invalid-visible-receipt");
    t["pendingRun"]=false;t["testRuns"]=num(t,"testRuns")+1;
    t.erase("coverage");
    t["tests"]=std::move(r);
    t["spent"]=num(t,"spent")+num(t["tests"],"ms");
    observe();
    prepare_forecast();
    record(t,"verify",text(t["tests"],"note"));
}
void Turn::observe(){
    auto& t=state;
    if(!options.guided||options.worker||options.arm!="full"||!current(t))return;
    const auto v=t.at("tests");
    auto evidence=outcomes(v);
    Json failed=arr();
    for(const auto& [id,ok]:evidence.items())if(ok==false)failed.push_back(id);
    const auto revision=text(t,"hash");
    bool duplicate=false;
    set<string> attempts;
    for(const auto& prior:t.at("revisions")){
        if(same(prior.at("evidence"),evidence)){
            attempts.insert(text(prior,"hash"));
            if(text(prior,"hash")==revision)duplicate=true;
        }
    }
    attempts.insert(revision);
    if(!duplicate){
        auto id="R"+std::to_string(num(t,"testRuns"));
        t["revisions"].push_back({{"id",id},{"frame",log.seq+1},{"hash",revision},
            {"evidence",evidence},{"files",file_ids(t.at("files"))}});
    }
    if(flag(v,"pass")){t.erase("problem");return;}
    const auto key=fingerprint(Json::array({project.spec,failed}));
    t["problem"]=Json{{"key",key},{"failed",failed},{"attempts",attempts.size()},{"repeated",attempts.size()>1}};
}
bool Turn::investigate()const{
    const auto& t=state;
    const auto& issue=field(t,"problem");
    return options.guided&&options.arm=="full"&&!options.worker&&current(t)&&flag(t,"planOK")&&
        issue.is_object()&&!flag(field(t,"tests"),"pass")&&(flag(issue,"repeated")||flag(t,"loop")||flag(t,"stalled"))&&
        !contains(field(t,"investigated"),field(issue,"key"));
}
string Turn::issue()const{
    const auto& t=state;
    if(!current(t)||!field(t,"problem").is_object())return {};
    const auto& problem=t.at("problem");
    string hint="Unresolved open checks "+clip(field(problem,"failed").dump(),2200);
    if(flag(problem,"repeated"))hint+=". Different revisions reproduced these failures. Isolate one differing assumption.";
    return hint;
}
string Turn::revisions()const{
    const auto& t=state;
    if(!current(t)||flag(t.at("tests"),"pass")||field(t,"revisions").size()<2)return {};
    const auto latest=outcomes(t.at("tests"));
    const auto current_files=file_ids(t.at("files"));
    vector<Json> choices;
    for(const auto& r:t.at("revisions")){
        if(text(r,"hash")==text(t,"hash"))continue;
        Json lost=arr(),gains=arr(),changed=arr();
        for(const auto& [k,ok]:r.at("evidence").items()){
            if(latest.contains(k)&&latest[k]!=ok)(ok==true?lost:gains).push_back(k);
        }
        if(lost.empty())continue;
        for(const auto& [p,h]:r.at("files").items())if(current_files.at(p)!=h)changed.push_back(p);
        if(changed.empty())continue;
        choices.push_back({{"id",r.at("id")},{"formerlyPassing",lost},{"newlyPassing",gains},{"changed",changed}});
    }
    if(choices.empty())return {};
    std::stable_sort(choices.begin(),choices.end(),[](const auto& a,const auto& b){
        if(a["formerlyPassing"].size()!=b["formerlyPassing"].size())return a["formerlyPassing"].size()>b["formerlyPassing"].size();
        return a["newlyPassing"].size()<b["newlyPassing"].size();
    });
    if(choices.size()>3)choices.resize(3);
    const auto id=choices.front().at("id");
    Json restore={{"restore",{{"from",id},{"paths",Json::array({choices.front()["changed"].at(0)})}}}};
    return "Some checks regressed, even if the total improved. Evidence "+clip(Json(choices).dump(),2900)+
        "\nInspect prior bytes with "+Json{{"compare",id}}.dump()+". Preserve new fixes. If suitable, "+restore.dump()+
        " replaces only named changed files and runs a fresh check.";
}
string Turn::restore(const Json& op){
    auto& t=state;
    require(current(t)&&options.guided&&!options.worker&&options.arm=="full"&&op.size()==1,"checked-workspace-required");
    const bool compare=op.contains("compare");
    string id=compare?text(op,"compare"):text(op.at("restore"),"from");
    const auto& all=t.at("revisions");
    auto item=std::find_if(all.begin(),all.end(),[&](const auto& r){return text(r,"id")==id;});
    require(item!=all.end()&&text(*item,"hash")!=text(t,"hash"),"choose-a-different-checked-revision");
    auto past=log.frame(num(*item,"frame"));
    require(current(past)&&text(past,"spec")==project.spec&&text(past,"pin")==options.pin&&
        text(past,"arm")==options.arm&&text(past,"model")==model&&text(past,"hash")==text(*item,"hash")&&
        fingerprint(past.at("files"))==text(*item,"hash")&&contains(past.at("revisions"),*item)&&
        same(file_ids(past.at("files")),item->at("files"))&&same(outcomes(past.at("tests")),item->at("evidence")),"mismatched-revision");
    const auto& prior=past.at("files");
    const auto& current_files=t.at("files");
    if(compare){
        Json diff=arr();
        for(const auto& [path,value]:prior.items()){
            const auto& a=str(value);const auto& b=text(current_files,path);
            const auto offset=matched_prefix(a,b);
            if(offset==a.size()&&offset==b.size())continue;
            const size_t start=offset>140?offset-140:0;
            diff.push_back({{"path",path},{"byte",offset},{"line",1+std::count(a.begin(),a.begin()+offset,'\n')},
                {"previous",display_excerpt(a,start,440)},{"current",display_excerpt(b,start,440)}});
        }
        t["excerpt"]=clip(diff.dump(),12000);t["submitted"]=false;
        return "Untrusted differences "+id+" to current. "+text(t,"excerpt");
    }
    const auto& request=op.at("restore");const auto& selected=field(request,"paths");
    require(exactly(request,{"from","paths"})&&selected.is_array()&&!selected.empty(),"choose-specific-files");
    Json edits=arr();set<string> changed;
    for(const auto& p:selected){
        const auto& path=str(p);
        require(has(project.brief.outputs,path)&&prior.at(path)!=current_files.at(path)&&changed.insert(path).second,"choose-distinct-changed-writable-files");
        edits.push_back({{"path",path},{"content",prior.at(path)}});
    }
    auto before=text(t,"hash");
    auto msg=commit(changes(edits,current_files),true,"Restored from "+id+". Rechecking.");
    t["restores"].push_back({{"call",t["calls"]},{"id",id},{"before",before},{"after",t["hash"]},{"paths",selected}});
    return msg;
}
} // namespace proof
