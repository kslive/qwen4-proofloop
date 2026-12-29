#include "engine.hpp"
#include <sstream>
namespace proof {
namespace {
string content(const Json& value){return value.is_string()?str(value):value.dump();}
vector<string> paths(const Json& v){
    if(v.is_string())return {str(v)};
    require(v.is_array()&&!v.empty(),"expected-path-list");
    vector<string> result;
    for(const auto& item:v){
        require(nonempty(item),"invalid-path");result.push_back(str(item));
    }
    return result;
}
void touched(Json& t,const string& name){
    unique_push(t["seen"],name);unique_push(t["focus"],name);
}
string render(const Json& columns,const Json& rows,const string& format){
    if(format=="text"){
        require(columns.size()==1&&rows.size()==1&&rows[0][0].is_string(),"text-needs-one-string-cell");
        return str(rows[0][0]);
    }
    if(format=="rows")return rows.dump();
    if(format=="objects"){
        require(columns.get<set<string>>().size()==columns.size(),"duplicate-column-name");
        Json output=arr();
        for(const auto& row:rows){
            require(row.size()==columns.size(),"query-column-count");
            Json item=obj();
            for(size_t i=0;i<row.size();i++)item[str(columns[i])]=row[i];
            output.push_back(std::move(item));
        }
        return output.dump();
    }
    throw Error("choose-as-text-rows-or-objects");
}
string single_read(const Brief& b,const Json& f,const string& path){
    require(has(b.inputs,path)||has(f,path),"unknown-file");
    return text(has(f,path)?f:b.inputs,path);
}
string recall(const Json& events,const Json& request){
    require(only(request,{"id","find","start","offset"})&&(has(request,"id")!=has(request,"find")),"choose-history-id-or-find");
    auto id=text(request,"id"),query=text(request,"find");
    auto index=num(request,"start",0),offset=num(request,"offset",0);
    require(index>=0&&offset>=0,"invalid-offset");
    if(!id.empty()){
        require(id.size()>1&&id.size()<=16&&id[0]=='L'&&id.find_first_not_of("0123456789",1)==string::npos,"bad-event-id");
        auto key=std::stoull(id.substr(1));
        require(key<events.size(),"missing-event");
        return id+" "+display_excerpt(text(events.at(key),"note"),index);
    }
    require(!query.empty(),"empty-history-query");
    string result;
    for(size_t i=size_t(index);i<events.size();i++){
        const string& source=text(events[i],"note");
        auto found=source.find(query,size_t(offset));
        while(found!=string::npos){
            result+="L"+std::to_string(i)+" @"+std::to_string(found)+" "+display_excerpt(source,found>120?found-120:0,500)+"\n";
            auto next=found+query.size();
            if(result.size()>11500)return result+"Resume with start "+std::to_string(i)+" offset "+std::to_string(next);
            found=source.find(query,next);
        }
        offset=0;
    }
    return result.empty()?"No exact history match.":result;
}
}
Json Turn::changes(const Json& edits,const Json& original)const{
    require(edits.is_array()&&!edits.empty(),"expected-changes");
    auto snapshot=original;
    for(const auto& e:edits){
        const auto& path=text(e,"path");
        require(has(project.brief.outputs,path),"not-writable");
        auto& current=snapshot.at(path);
        string next;
        if(exactly(e,{"path","content"}))next=content(e["content"]);
        else{
            require(exactly(e,{"path","old","new"})&&nonempty(e["old"])&&e["new"].is_string(),"expected-content-or-replacement");
            const auto& old=str(e["old"]);next=str(current);
            auto first=next.find(old);
            require(first!=string::npos&&next.find(old,first+1)==string::npos,"expected-one-exact-match");
            next.replace(first,old.size(),str(e["new"]));
        }
        project.brief.accept(path,next);
        current=std::move(next);
    }
    return snapshot;
}
string Turn::commit(Json files,bool run,const string& description){
    project.brief.validate(files);
    auto& t=state;
    const auto revision=fingerprint(files);
    const auto before=text(t,"hash");
    Json modified=arr();
    for(const auto& [p,x]:files.items())if(t.at("files").at(p)!=x)modified.push_back(p);
    if(modified.empty()){
        t["pendingRun"]=run;
        return description+" No bytes changed.";
    }
    t["files"]=std::move(files);t["hash"]=revision;t["editPaths"]=modified;
    t["submitted"]=false;t["summary"]="";t["edits"]=num(t,"edits")+1;
    t["pendingRun"]=run||options.arm=="full";t["forecastRequired"]=false;
    for(const string key:{"review","reconsider","candidate","trialView","relationReport","coverage","forecast","forecastPlan","problem","tests","lookup","excerpt"})
        t.erase(key);
    t["stalled"]=false;t["loop"]=false;
    if(!has(t,"first"))t["first"]=Json{{"hash",revision},{"files",t.at("files")},{"calls",num(t,"calls")}};
    for(const auto& p:modified)touched(t,str(p));
    return description+" "+modified.dump();
}
string Turn::calculate(const Json& op){
    require(only(op,{"query","save","as","run"})&&nonempty(field(op,"query"))&&
        (!has(op,"run")||op["run"].is_boolean())&&(!has(op,"as")||op["as"].is_string()),
        "expected-query-optional-format-save-and-boolean-run");
    const auto& b=project.brief;
    const auto& before=state.at("files");
    const auto base=text(state,"hash");
    const auto sql=text(op,"query");
    Json result=select(env,b,before,sql);
    const auto& rows=result.at("rows");const auto& columns=result.at("columns");
    string message="Query returned "+std::to_string(rows.size())+" rows.";
    if(has(op,"save")){
        auto targets=paths(op["save"]);
        set<string> names(targets.begin(),targets.end());
        require(names.size()==targets.size(),"duplicate-output");
        for(const auto& p:names)require(has(b.outputs,p),"not-writable");
        Json files=before;
        const auto& form=text(op,"as");
        if(op["save"].is_array()){
            require((!has(op,"as")||form=="rows"||form=="text")&&columns==Json::array({"path","content"})&&
                rows.size()==names.size(),"multi-save-expects-exactly-path-content-and-one-row-per-file");
            for(const auto& r:rows){
                require(r.size()==2&&r[0].is_string()&&names.erase(str(r[0]))==1&&r[1].is_string(),"unexpected-missing-or-duplicate-target");
                files.at(str(r[0]))=r[1];
            }
            require(names.empty(),"missing-query-output");
        }else{
            require(has(op,"as"),"choose-as-text-rows-or-objects");
            files.at(targets.at(0))=render(columns,rows,form);
        }
        message+=" "+commit(std::move(files),flag(op,"run"),"Saved atomically.");
    }
    Json preview=arr();
    for(const auto& r:rows){if(preview.size()>=80)break;preview.push_back(r);}
    Json display={{"columns",columns},{"rows",preview},{"total",rows.size()}};
    if(!has(op,"save")){
        if(has(op,"as")){
            const auto& form=text(op,"as");
            auto rendered=render(columns,preview,form);
            if(form!="rows"){
                display.erase("rows");
                display[form]=form=="text"?Json(rendered):parse(rendered);
            }
        }
        if(flag(op,"run")){
            state["pendingRun"]=true;
            message+=" Requested checks on unchanged files.";
        }
    }
    const auto digest=fingerprint(result);
    state["computations"].push_back({{"query",sha(sql)},{"base",base},{"after",text(state,"hash")},{"rows",rows.size()},{"result",digest}});
    const auto body=display.dump();
    state["excerpt"]=display_excerpt(body,0);state["submitted"]=false;
    return message+" Data only. "+text(state,"excerpt");
}
string Turn::experiment(const Json& op){
    auto& t=state;
    const bool page=has(op,"inspect")&&only(op,{"inspect","start"});
    require(options.guided&&!options.worker&&(op.size()==1||page),"trial-or-adopt-must-stand-alone");
    if(has(op,"adopt")||has(op,"inspect")||has(op,"discardTrial")){
        const auto& old=field(t,"candidate");
        require(old.is_object()&&text(old,"id")==text(op,has(op,"adopt")?"adopt":has(op,"discardTrial")?"discardTrial":"inspect")&&text(old,"base")==text(t,"hash")&&
            text(old,"spec")==project.spec&&flag(old,"updated")==flag(t,"updated"),"stale-or-unknown-trial");
        auto next=changes(old.at("edits"),t.at("files"));
        require(fingerprint(next)==text(old,"after"),"trial-changed");
        auto identity=old;identity.erase("id");
        require(fingerprint(identity)==text(old,"id"),"trial-changed");
        if(has(op,"discardTrial")){
            t.erase("trialView");t.erase("candidate");t.erase("excerpt");t["submitted"]=false;
            return "Discarded the scratch trial. The current files are unchanged.";
        }
        if(has(op,"inspect")){
            require(!has(op,"start")||(op.at("start").is_number_integer()&&num(op,"start",-1)>=0),"invalid-trial-page");
            const auto body=old.at("edits").dump();
            auto start=size_t(num(op,"start",0));
            require(start<body.size(),"offset-exceeds-length");
            while(start>0&&(static_cast<unsigned char>(body[start])&192)==128)--start;
            const auto part=clip(string_view(body).substr(start),12000);
            auto view=Json{{"id",old.at("id")},{"start",start},{"end",start+part.size()},{"total",body.size()}};
            const bool duplicate=same(view,field(t,"trialView"));
            t["trialView"]=std::move(view);
            const string page_text=display_excerpt(body,start);
            t["excerpt"]=page_text;t["submitted"]=false;
            return string(duplicate?"Already inspected this page. ":"")+"Candidate edits only, current files unchanged. "+page_text;
        }
        auto id=text(old,"id");
        auto result=commit(std::move(next),true,"Adopted a checked trial.");
        t["adoptions"].push_back({{"id",id},{"call",num(t,"calls")},{"revision",text(t,"hash")}});
        return result;
    }
    const auto& trial=op.at("trial");
    require(only(trial,{"changes","inputs","contrast"})&&!trial.empty(),"trial-needs-changes-or-inputs");
    require(!has(trial,"contrast")||(trial.at("contrast").is_boolean()&&has(trial,"inputs")&&project.code()),
        "contrast-needs-program-inputs-and-boolean-flag");
    bool edit=has(trial,"changes"),probe=has(trial,"inputs");
    auto next=edit?changes(trial.at("changes"),t.at("files")):t.at("files");
    auto after=fingerprint(next);
    require(!edit||after!=text(t,"hash"),"no-change-to-try");
    Json data={{"base",text(t,"hash")},{"spec",project.spec},{"updated",flag(t,"updated")},{"after",after},
        {"edits",field(trial,"changes")},{"inputs",fingerprint(field(trial,"inputs"))}};
    if(flag(trial,"contrast"))data["contrast"]=true;
    Json evidence=obj();
    if(edit){
        auto result=project.evaluate(env,next);
        require(text(result,"hash")==after&&text(result,"spec")==project.spec&&flag(result,"sealed"),"trial-receipt");
        evidence["open"]=pick(result,{"passed","count","pass","note"});
        data["open"]=pick(result,{"passed","count","pass"});
    }
    const auto id=fingerprint(data);data["id"]=id;
    evidence["id"]=id;
    if(probe){
        const auto& inputs=trial.at("inputs");
        auto observed=project.probe(env,next,inputs);
        if(flag(trial,"contrast")){
            auto base=project.probe(env,project.brief.files,inputs);
            evidence["contrast"]=contrast_runs(inputs,base,observed);
        }
        evidence["observed"]=std::move(observed);
    }
    if(edit){t["candidate"]=std::move(data);t.erase("trialView");}
    t["experiments"].push_back({{"call",t.at("calls")},{"id",id},{"checked",edit},{"probe",probe},{"evidence",fingerprint(evidence)}});
    t["submitted"]=false;t["excerpt"]=display_excerpt(evidence.dump(),0);
    return "Isolated trial. Current files unchanged. "+text(t,"excerpt");
}

string Turn::apply(const Json& op,const string& mode){
    auto& t=state;
    const auto& b=project.brief;
    require(op.is_object()&&!op.empty(),"expected-action");
    if(mode=="design"){
        for(auto key:{"criteria","checks","risks"}){
            auto& field_value=field(op,key);
            require(field_value.is_array()&&!field_value.empty()&&std::all_of(field_value.begin(),field_value.end(),nonempty),"plan-needs-criteria-risks-and-checks");
        }
        t["plan"]=pick(op,{"criteria","risks","checks","proposal"});
        t["planOK"]=true;t["submitted"]=false;
        return "Recorded a separate plan.";
    }
    if(mode=="relations")return set_relations(op);
    if(mode=="coverage")return assess_coverage(op);
    if(mode=="forecast")return resolve_forecast(op);
    if(mode=="review"){
        if(has(op,"check"))return inquire(op);
        assess_review(op);
        return "Independent review "+text(t["review"],"verdict")+". "+text(t["review"],"evidence");
    }
    const auto& r=field(t,"review");
    if(text(r,"hash")==text(t,"hash")&&text(r,"verdict")=="issue"){
        if(has(op,"rebuttal")){
            require(exactly(op,{"rebuttal"})&&nonempty(op["rebuttal"])&&text(field(t,"reconsider"),"hash")!=text(t,"hash"),"new-evidence-or-edit-required");
            Json dispute{{"hash",text(t,"hash")},{"issue",r},{"answer",op["rebuttal"]}};
            t["reconsider"]=std::move(dispute);t.erase("review");t["submitted"]=false;
            return "A fresh context will evaluate the counterexample.";
        }
        require(!has(op,"done")||has(op,"changes"),"resolve-the-review-first");
    }
    if(has(op,"compute"))return compute(op);
    if(has(op,"query"))return calculate(op);
    if(has(op,"trial")||has(op,"adopt")||has(op,"inspect")||has(op,"discardTrial"))return experiment(op);
    if(has(op,"compare")||has(op,"restore"))return restore(op);
    require(only(op,{"read","find","changes","run","done","history","page","recall"}),"unsupported-action");
    require(!has(op,"run")||op.at("run").is_boolean(),"run-must-be-boolean");
    require(!has(op,"done")||nonempty(op.at("done")),"summary-required");
    require(!(has(op,"page")&&has(op,"history")),"one-paging-action");
    const auto& files=t.at("files");
    Json seen=arr(),recalls=arr();
    vector<string> messages;
    string excerpt;
    auto read_path=[&](const string& p){
        require(has(b.inputs,p)||has(files,p),"unknown-file");
        unique_push(seen,p);
    };
    if(has(op,"page")){
        const auto& page=op.at("page");
        require(only(page,{"path","start"})&&nonempty(field(page,"path"))&&(!has(page,"start")||field(page,"start").is_number_integer())&&num(page,"start")>=0,"invalid-page");
        excerpt=display_excerpt(single_read(b,files,text(page,"path")),size_t(num(page,"start")));
        messages.push_back("Read page of "+text(page,"path"));
    }
    if(has(op,"history")){
        excerpt=recall(t.at("events"),op["history"]);messages.push_back("History result");
    }
    if(has(op,"recall")){
        for(const auto& item:paths(op.at("recall"))){
            require(item.size()>1&&item.size()<17&&item[0]=='L'&&item.find_first_not_of("0123456789",1)==string::npos&&
                std::stoull(item.substr(1))<t.at("events").size(),"unknown-event");
            unique_push(recalls,item);
        }
        messages.push_back("Recalled "+recalls.dump());
    }
    if(has(op,"read")){
        for(const auto& name:paths(op["read"])){
            if(name=="*"){
                for(const auto& p:keys(b.inputs))read_path(p);
                for(const auto& p:keys(files))read_path(p);
            }else read_path(name);
        }
        messages.push_back("Read "+seen.dump());
    }
    if(has(op,"find")){
        require(nonempty(op["find"]),"empty-search");
        string needle=text(op,"find");
        for(const auto* group:{&b.inputs,&files}){
            for(const auto& [p,x]:group->items())if(str(x).find(needle)!=string::npos)read_path(p);
        }
        messages.push_back("Exact matches "+seen.dump());
    }
    // Complete validation first. One bad entry cancels the entire edit group.
    optional<Json> edited;
    if(has(op,"changes"))edited=changes(op.at("changes"),files);
    if(flag(op,"run"))messages.emplace_back("Requested fresh checks.");
    if(has(op,"done"))messages.emplace_back("Proposed completion.");
    require(edited.has_value()||!messages.empty(),"empty-operation");
    t["focus"]=arr();t["recall"]=recalls;
    for(const auto& p:seen)touched(t,str(p));
    if(edited)messages.push_back(commit(std::move(*edited),flag(op,"run"),"Committed atomically."));
    if(!excerpt.empty()){
        const auto key=fingerprint(pick(op,{"history","page"}));
        bool duplicate=text(t,"lookup")==key&&text(t,"excerpt")==excerpt;
        t["lookup"]=key;t["excerpt"]=excerpt;
        if(duplicate)messages.push_back("The same page was already returned. Choose another operation.");
        messages.push_back(excerpt);
    }else{t.erase("lookup");t.erase("excerpt");}
    if(flag(op,"run"))t["pendingRun"]=true;
    t["submitted"]=has(op,"done");t["summary"]=text(op,"done");
    std::ostringstream result;
    for(const auto& msg:messages)result<<msg<<"\n";
    return trim(result.str());
}
} // namespace proof
