#include "engine.hpp"

namespace proof {
namespace {
string operation(const Json& state){return "turn-"+std::to_string(num(state,"calls")+1)+".json";}
Json binding(const Project& project,const Options& options){
    require(word(options.pin)&&string_key(project.spec),"invalid-experiment-identity");
    require(options.arm=="full"||options.arm=="control","unknown-comparison-arm");
    require(options.effort=="high"||options.effort=="low"||options.effort=="xhigh"||options.effort=="off","unknown-effort");
    require(!options.team||(options.arm=="full"&&!options.worker),"invalid-coordination-mode");
    require(options.parallelism>0,"invalid-parallelism");
    require(!options.relations||(options.assure&&options.guided&&options.arm=="full"&&!options.worker),
        "relations-require-an-assured-parent");
    return {{"schema",3},{"model",model},{"synthetic",true},{"pin",options.pin},{"arm",options.arm},
        {"effort",options.effort},{"qwenSampling",options.qwen_sampling},{"assisted",options.team},{"worker",options.worker},{"guided",options.guided},
        {"relations",options.relations},{"reviewTools",options.review_tools&&options.assure&&options.guided&&!options.worker&&options.arm=="full"},
        {"assurance",options.assure&&!options.worker&&options.arm=="full"},{"forecastEnabled",options.forecast},{"compact",options.force_compact},{"parallelism",options.parallelism},
        {"spec",project.spec},{"contractId",project.brief.identity()},{"modelChecks",project.model_checks},
        {"required",project.required},{"finalChecks",project.final_checks}};
}
Json frozen_body(const Json& t){
    return pick(t,{"model","spec","pin","arm","contractId","hash","files","stop","submitted","summary","calls","build"});
}
void ensure_bound(const Environment& env,const Project& project,const Options& options,const Json& t){
    const auto plan=binding(project,options);
    for(const auto& [key,v]:plan.items())require(field(t,key)==v,"incompatible-checkpoint");
    require(text(t,"build")==env.build,"changed-executable-or-policy");
    require(text(t,"hash")==fingerprint(t.at("files")),"damaged-live-workspace");
    project.brief.validate(t.at("files"));
    require(num(t,"calls")==i64(t.at("meter").size())&&t.at("context").size()==t.at("meter").size()+size_t(flag(t,"waiting")),"incomplete-call-record");
    verify_forecast(project,t);
    verify_coverage(project,t);
    verify_inquiries(t);
    verify_relations(project,t);
}
Json validate_calls(const fs::path& directory,const Json& t){
    i64 tokens=0;
    Json last_prediction;
    string predicted_revision;
    for(size_t i=0;i<t.at("meter").size();i++){
        const auto& m=t.at("meter").at(i);
        auto r=read_json(directory/("turn-"+std::to_string(i+1)+".json"));
        require(exactly(r,{"request","result"})&&text(r,"request")==text(m,"requestHash")&&
            fingerprint(r.at("result"))==text(m,"resultHash")&&text(r.at("result"),"model")==model&&
            num(r.at("result"),"tokens")==num(m,"tokens")&&
            text(t.at("context")[i],"request")==text(m,"requestHash"),"invalid-call-receipt");
        const auto& result=r.at("result");
        const auto& mode=text(m,"action");
        const auto& raw=text(result,"text");
        require(text(t.at("context")[i],"action")==mode,"reply-mode-mismatch");
        if(mode=="decide")verify_scratch_call(t,m,t.at("context")[i],result);
        else require(!has(m,"scratchChoice")&&!has(t.at("context")[i],"scratchChoice"),"unexpected-scratch-receipt");
        if(mode=="relations"&&!flag(m,"invalid"))verify_relation_call(t,m,result);
        const auto& review=field(t,"review");
        if(flag(t,"relations")&&num(review,"comparisonCall")==i64(i+1)){
            require(mode=="review"&&!flag(m,"invalid")&&text(m,"revision")==text(t,"hash")&&
                text(result,"role")=="check"&&text(result,"finish")=="stop"&&
                same(action(raw),pick(review,{"verdict","evidence","citation","resolutions"})),
                "comparison-verdict-reply-mismatch");
        }
        if(mode=="review"&&!flag(m,"invalid")&&flag(t,"reviewTools"))verify_inquiry_call(t,m,result);
        if(has(m,"dataFrame")){
            auto recovered=data_frame(mode,raw);
            require(flag(t,"guided")&&!flag(t,"worker")&&text(result,"finish")=="stop"&&
                recovered&&same(recovered->receipt,m.at("dataFrame")),"data-frame-receipt-mismatch");
        }
        if(mode=="forecast"&&!flag(m,"invalid")){
            require(text(result,"role")=="check"&&text(result,"finish")=="stop","wrong-prediction-source");
            last_prediction=has(m,"dataFrame")?data_frame(mode,raw)->value:action(raw);
            predicted_revision=text(m,"revision");
        }
        if(has(t,"coverage")&&i+1==t.at("meter").size()){
            require(text(m,"action")=="coverage"&&text(r.at("result"),"role")=="check"&&
                same(action(text(r.at("result"),"text")),t.at("coverage").at("response")),"coverage-reply-mismatch");
        }
        tokens+=num(m,"tokens");
    }
    if(has(t,"forecast"))require(predicted_revision==text(t,"hash")&&
        same(last_prediction,t.at("forecast").at("reply")),"forecast-reply-mismatch");
    require(tokens==num(t,"tokens"),"token-total-mismatch");
    return {{"calls",num(t,"calls")},{"tokens",tokens}};
}
void remember(Json& t,const string& mode,const string& answer,const string& message,const string& before){
    const auto after=text(t,"hash");
    const bool pivot=mode=="alternate"||mode=="investigate";
    const bool auxiliary=mode=="relations"||mode=="design"||mode=="forecast"||mode=="review"||mode=="coverage";
    const bool control=text(t,"arm")=="control";
    const bool success=(!flag(t,"assurance")||has(t,"coverage"))&&flag(t,"submitted")&&(control||(flag(field(t,"tests"),"pass")&&text(field(t,"review"),"verdict")=="pass"));
    if(before!=after){
        auto key=fingerprint(Json::array({before,after,t.at("updated"),t.at("seen")}));
        if(t.at("transitions").contains(key)){
            t["loop"]=true;
            auto& transition=t["transitions"].at(key);
            if(flag(transition,"switched"))t["stalled"]=true;
            if(pivot||control)transition["switched"]=true;
        }else t["transitions"][key]={{"switched",pivot}};
    }
    // Two distinct read-only observations can have the same generic log
    // message. Only a genuinely new observed result advances the loop.
    string observation;
    if(mode=="review"&&!field(t,"inquiries").empty()){
        const auto& item=t.at("inquiries").back();
        if(num(item,"call")==num(t,"calls"))observation=text(item,"result");
    }
    const auto& view=field(t,"view");
    const bool lookup=num(view,"call",-1)==num(t,"calls")&&text(view,"revision")==after;
    const auto sig=lookup?text(view,"key"):fingerprint(Json::array({mode=="explore"?"pre":"active",after,message,observation,
        pick(field(t,"tests"),{"pass","note","checks"}),pick(t,{"updated","seen","excerpt","planOK","forecastRequired"}),
        pick(field(t,"review"),{"hash","verdict"}),field(field(t,"reconsider"),"hash")}));
    const auto response=sha(answer);
    bool repeated=false;
    if(before==after&&!success)for(const auto& item:t.at("history")){
        if(text(item,"key")!=sig)continue;
        repeated=true;
        if((flag(item,"alternative")&&text(t,"switchedAt")==after)||
           ((control||auxiliary)&&(text(item,"echo")==response||flag(item,"repeated"))))t["stalled"]=true;
    }
    if(repeated)t["loop"]=true;
    if(pivot)t["switchedAt"]=after;
    t["history"].push_back({{"key",sig},{"echo",response},{"alternative",pivot},{"repeated",repeated}});
}
void validate_reply(const Json& request,const Json& reply){
    const auto& finish=text(reply,"finish");
    require(text(reply,"model")==model&&text(reply,"role")==text(request,"role")&&
        text(reply,"effort")==text(request,"effort")&&num(reply,"ms")>=0,"wrong-inference-scope");
    require(((finish=="stop"||finish=="length")&&field(reply,"text").is_string()&&num(reply,"tokens")>0)||
            (finish=="cycle"&&num(reply,"chunks")>0),"incomplete-inference");
}
void reject(Json& t,const string& reason,string& message){
    t["formatErrors"]=num(t,"formatErrors")+1;t["submitted"]=false;t["pendingRun"]=false;
    message="Action refused. "+clean_message(reason);
}
}
Json initial(const Project& project,const Options& options){
    auto t=binding(project,options);
    t["files"]=project.brief.files;t["hash"]=fingerprint(project.brief.files);t["updated"]=project.brief.update.empty();
    for(auto key:{"pendingRun","submitted","waiting","planOK","stalled","loop","frozen","forecastRequired"})t[key]=false;
    for(auto key:{"calls","tokens","spent","edits","testRuns","formatErrors","abandoned","compactions"})t[key]=0;
    for(auto key:{"meter","context","events","drafts","seen","focus","recall","revisions","restores","computations","experiments","inquiries","batches","investigated","recoveries","history"})t[key]=arr();
    t["transitions"]=obj();t["summary"]="";
    return t;
}
Json state_gate(const Environment& env,const Json& t,const Json& extra){
    auto request=pick(t,{"model","synthetic","spec","hash","arm","contractId","required","finalChecks","calls","tokens",
        "updated","planOK","stalled","submitted","loop","modelChecks","forecastRequired","forecastPlan","assurance"});
    request["coverage"]=pick(field(t,"coverage"),{"recorded","spec","hash","receipt","evidence","claim","decision","required","covered"});
    if(flag(t,"assurance")){
        request["claim"]=sha(text(t,"summary"));
        request["evidence"]=fingerprint(Json::array({t.at("contractId"),field(t,"review"),field(t,"tests")}));
    }
    request["forecast"]=pick(field(t,"forecast"),{"recorded","spec","hash","ticket","receipt","outcome"});
    request["tests"]=pick(field(t,"tests"),{"spec","hash","sealed","fresh","checks","count","pass","passed"});
    request["review"]=pick(field(t,"review"),{"spec","hash","recorded","verdict","grounded","forecast"});
    request.update(extra);
    return env.tool("controller",{"step"},request);
}
void Turn::save(){
    require(fingerprint(state.at("files"))==text(state,"hash"),"revision-not-bound");
    log.save(state);
    write_json(directory/"state.json",state);
}
void Turn::tick(const string& mode){
    auto& t=state;
    const auto before=text(t,"hash");
    const auto call=num(t,"calls")+1;
    const bool submitted=flag(t,"submitted");
    const auto file=directory/operation(t);
    const bool deciding=mode=="decide";
    const auto choice=deciding?scratch_decision():Json(nullptr);
    if(deciding)require(choice.is_object(),"scratch-not-repeated");
    const auto q=question(mode);
    const auto ticket=fingerprint(q.request);
    Json card=q.receipt;
    if(deciding)card["scratchChoice"]=choice;
    card["action"]=mode;card["call"]=call;card["request"]=ticket;
    if(flag(t,"waiting")){
        require(!t.at("context").empty()&&same(t.at("context").back(),card),"prompt-replay-diverged");
    }else{
        require(!present(file),"unexpected-prior-response");
        t["waiting"]=true;t["context"].push_back(card);
        save();
    }
    Json reply;
    if(present(file)){
        const auto cached=read_json(file);
        require(exactly(cached,{"request","result"})&&text(cached,"request")==ticket,"reply-request-mismatch");
        reply=cached.at("result");validate_reply(q.request,reply);
    }else{
        reply=client.ask(q.request);
        validate_reply(q.request,reply);
        bind_file(file,Json{{"request",ticket},{"result",reply}});
    }

    auto complete=text(reply,"finish")=="stop";
    auto answer=text(reply,"text");
    string message;
    bool invalid=false;
    bool integrated=false;
    const bool pivot=mode=="alternate"||mode=="investigate";
    const bool branching=has(t,"repairSearch");
    if(branching)require(branch_mode()==mode,"wrong-proposal-step");
    Json op;
    optional<DataFrame> frame;
    if(complete){
        try{
            try{op=action(answer);}
            catch(const Error& ex){
                if(deciding||!options.guided||options.worker||string_view(ex.what())!="return-one-json-action")throw;
                frame=data_frame(mode,answer);
                if(!frame)throw;
                op=frame->value;
            }
            if(has(op,"delegate")){
                require(!deciding&&!branching&&options.team&&!options.worker&&flag(t,"planOK")&&flag(t,"updated")&&
                    mode!="relations"&&mode!="review"&&mode!="forecast"&&mode!="design"&&mode!="coverage"&&exactly(op,{"delegate"}),"delegation-not-available-here");
            }
        }catch(const Error& e){
            invalid=true;reject(t,e.what(),message);
            if((mode=="work"||mode=="alternate"||mode=="repair"||mode=="investigate")&&
                string_view(e.what())=="return-one-json-action"){
                if(auto suggestion=salvage(answer))message=*suggestion;
            }
        }
        if(!invalid&&has(op,"delegate")){
            auto joined=delegate(op);
            if(!joined)return;  // A child yielded. The full parent receipt is already durable.
            integrated=true;message=*joined;
        }
    }
    if(pivot){
        if(mode=="investigate"){
            const auto issue=text(field(t,"problem"),"key");
            if(!issue.empty())unique_push(t["investigated"],issue);
        }
        t["loop"]=false;t["stalled"]=false;
    }
    if(flag(card,"compacted"))t["compactions"]=num(t,"compactions")+1;
    t["waiting"]=false;t["calls"]=call;
    t["tokens"]=num(t,"tokens")+num(reply,"tokens");t["spent"]=num(t,"spent")+num(reply,"ms");
    if(!complete){
        invalid=true;
        t["loop"]=true;t["submitted"]=false;
        message=text(reply,"finish")=="cycle"?"The response entered an exact cycle. Change strategy.":"Incomplete response. Make one smaller edit.";
    }else if(!invalid&&!integrated){
        try{
            if(options.worker)require(only(op,{"done","changes","find","read","history","page","recall"}),"worker-scope");
            message=deciding?select_scratch(op,choice):branching?branch_action(op,mode):apply(op,mode);
        }catch(const Error& e){
            invalid=true;reject(t,e.what(),message);
            const string_view why(e.what());
            if(!deciding&&!branching&&
               (mode=="work"||mode=="alternate"||mode=="repair"||mode=="investigate")&&
               (why.starts_with("expected-one-exact-match")||why.starts_with("note-needs-"))){
                if(auto hint=misplaced(op))message=*hint;
            }
        }
    }
    if(!flag(t,"updated")){
        t["updated"]=true;t["submitted"]=false;t["pendingRun"]=false;
        for(auto key:{"tests","review","forecast","forecastPlan","candidate","trialView","coverage"})t.erase(key);
        t["forecastRequired"]=false;
        message+=" A clarification arrived. Reassess the complete task.";
    }
    // A malformed independent opinion cannot retract or grant the author's submission.
    if(invalid&&(mode=="forecast"||mode=="review"||mode=="coverage"||mode=="relations"))t["submitted"]=submitted;
    auto meter=reply;meter.erase("text");
    meter["revision"]=before;meter["action"]=mode;meter["call"]=call;
    meter["invalid"]=invalid;meter["requestHash"]=ticket;meter["resultHash"]=fingerprint(reply);
    meter["outputBytes"]=answer.size();
    if(deciding)meter["scratchChoice"]=choice;
    if(frame)meter["dataFrame"]=frame->receipt;
    t["meter"].push_back(std::move(meter));
    close_handoff(mode,invalid);
    if(branching)branch_finish(mode,invalid);
    else remember(t,mode,answer,message,before);
    record(t,mode,message);save();
    options.on_event(stats(t));
}
Json play(const Environment& env,const Project& project,const fs::path& path,const Options& opts,const Inference& client){
    project.unchanged();
    private_dir(path);
    Lease lock(path/"owner.lock");
    Journal log(env,path);
    require(!log.pending,"unresolved-external-effect");
    Json t=log.previous;
    Turn turn{env,project,path,opts,client,log,t};
    if(t.is_null()){
        require(!present(path/"state.json")&&!present(path/"frozen.json"),"missing-trial-journal");
        t=initial(project,opts);t["build"]=env.build;
        turn.save();
    }else{
        ensure_bound(env,project,opts,t);validate_calls(path,t);
        write_json(path/"state.json",t);
    }
    if(flag(t,"frozen")){
        require(!flag(t,"waiting")&&same(read_json(path/"frozen.json"),frozen_body(t)),"invalid-frozen-record");
        if(opts.team)check_batches(env,project,path,t);
        return t;
    }
    if(flag(t,"waiting")&&!present(path/operation(t))){
        require(!t.contains("batch"),"missing-delegation-receipt");
        t["abandoned"]=num(t,"abandoned")+1;
        t["waiting"]=false;t["context"].erase(t["context"].end()-1);
        record(t,"interrupted","No durable model reply. No workspace action was taken.");
        turn.save();
    }
    for(;;){
        if(has(t,"repairSearch")){
            if(!opts.can_start())return t;
            auto action=turn.branch_mode();
            if(action=="isolate"){
                turn.isolate();turn.save();opts.on_event(stats(t));
            }else turn.tick(action);
            continue;
        }
        if(flag(t,"pendingRun")){
            require(!opts.worker,"worker-cannot-run-parent-checks");
            turn.test();turn.save();opts.on_event(stats(t));
        }
        // A scratch decision may change files but can never approve them.
        if(turn.scratch_decision().is_object()){
            if(!opts.can_start())return t;
            turn.tick("decide");continue;
        }
        const auto next=state_gate(env,t,Json{{"investigate",turn.investigate()}});
        auto mode=text(next,"action");
        if(has(t,"handoff")&&(mode=="work"||mode=="repair"||mode=="alternate"))mode="recover";
        require(mode!="block"&&mode!="pause"&&!mode.empty(),"invalid-engine-transition");
        if(mode=="review"&&flag(t,"relations")){
            if(!has(t,"relationPlan"))mode="relations";
            else if(!has(t,"relationReport")){
                require(!flag(t,"waiting"),"pending-before-relation-check");
                if(!opts.can_start())return t;
                auto result=run_relations(env,project,t.at("files"),t.at("relationPlan"));
                t["relationReport"]=std::move(result);
                record(t,"compare","Checked independent hypotheses on the current revision.");
                turn.save();opts.on_event(stats(t));continue;
            }
        }
        if(mode=="freeze"||mode=="stalled"){
            if(!opts.worker&&text(field(t,"tests"),"hash")!=text(t,"hash")){
                turn.test();turn.save();
            }
            if(mode=="stalled"&&turn.handoff()){turn.save();opts.on_event(stats(t));continue;}
            project.unchanged();
            if(mode=="freeze"&&flag(t,"relations"))
                require(has(t,"relationReport")&&text(field(t,"review"),"relationReceipt")==text(t.at("relationReport"),"receipt"),
                        "required-comparisons-unreviewed");
            t["frozen"]=true;t["stop"]=mode;
            record(t,mode,text(next,"reason"));
            require(!log.pending&&!flag(t,"waiting")&&!has(t,"batch"),"pending-before-freeze");
            bind_file(path/"frozen.json",frozen_body(t));
            turn.save();opts.on_event(stats(t));return t;
        }
        if(mode=="run"){t["pendingRun"]=true;turn.save();continue;}
        if(!opts.can_start())return t;
        turn.tick(mode);
        if(flag(t,"waiting"))return t;
    }
}
Json frozen_files(const Environment& env,const Project& project,const fs::path& path,const Options& opts){
    require(present(path/"progress.sqlite"),"missing-trial");
    Journal log(env,path);
    auto& t=log.previous;
    require(flag(t,"frozen")&&!flag(t,"waiting")&&!log.pending&&!has(t,"batch")&&!has(t,"repairSearch"),"incomplete-trial");
    ensure_bound(env,project,opts,t);
    validate_calls(path,t);
    require(same(t,read_json(path/"state.json"))&&same(read_json(path/"frozen.json"),frozen_body(t)),"changed-submission");
    return t;
}
Json grade(const Environment& env,const Project& project,const fs::path& path,const Options& opts,bool persist){
    require(!opts.worker,"worker-has-no-audit");
    auto t=frozen_files(env,project,path,opts);
    auto workers=check_batches(env,project,path,t);
    if(!project.probes.empty()&&flag(field(t,"tests"),"pass")){
        const auto measured=project.observe_probes(env,t.at("files"));
        require(same(measured,field(field(t,"tests"),"probeResults")),"non-reproducible-public-probe");
    }
    if(has(t,"relationReport")){
        auto repeat=run_relations(env,project,t.at("files"),t.at("relationPlan"));
        require(same(repeat,t.at("relationReport")),"non-reproducible-observations");
    }
    auto hidden=project.evaluate(env,t.at("files"),true);
    require(flag(hidden,"fresh")&&flag(hidden,"sealed"),"missing-independent-audit");
    project.unchanged();
    auto gate=state_gate(env,t,{{"frozen",true},{"audit",hidden}});
    auto result=pick(t,{"spec","hash","model","pin","arm","effort","qwenSampling","calls","tokens","spent","edits","testRuns","stop","submitted","formatErrors","compactions","build"});
    result["gate"]=gate;result["hidden"]=hidden;result["workers"]=workers;result["project"]=project.brief.id;
    result["allCalls"]=num(t,"calls")+num(workers,"calls");result["allTokens"]=num(t,"tokens")+num(workers,"tokens");
    result["local"]=flag(field(t,"tests"),"pass");result["review"]=text(field(t,"review"),"verdict");
    result["forecast"]=text(field(t,"forecast"),"outcome");result["restores"]=t.at("restores").size();
    result["recoveries"]=t.at("recoveries").size();
    result["dataFrames"]=frame_count(t);
    result["searches"]=field(t,"searches").size();
    result["sourceProbes"]=num(stats(t),"sourceProbes");
    result["inquiries"]=field(t,"inquiries").size();
    if(flag(t,"relations"))result["comparisons"]=relation_counts(t);
    result["assurance"]=flag(t,"assurance");
    if(has(t,"coverage"))result["evidence"]=pick(t.at("coverage"),{"covered","required","decision"});
    result["firstHash"]=text(field(t,"first"),"hash");
    if(persist)write_json(path/"verdict.json",result);
    return result;
}
Json delivery(const Environment& env,const Project& project,const fs::path& path,const Options& opts){
    auto verdict=grade(env,project,path,opts,true);
    if(text(verdict.at("gate"),"action")=="accept"){
        auto t=frozen_files(env,project,path,opts);
        export_files(path/"delivery",project.brief,t.at("files"));
    }
    return verdict;
}
} // namespace proof
