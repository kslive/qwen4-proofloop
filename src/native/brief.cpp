#include "engine.hpp"
namespace proof {
namespace {
constexpr auto assessment="assessment.json";
Project assessor(const Environment& env,const Project& brief){
    const auto& original=brief.brief;
    Project exam;
    exam.kind="assessment";exam.model_checks=true;exam.unchanged=brief.unchanged;
    auto& b=exam.brief;
    b.stack="artifact";b.id=original.id;
    b.request="Create a falsifiable assessment for a separate context of the same model. Only assessment.json is writable. Never solve by changing the initial project.";
    b.inputs=original.inputs;
    b.inputs.update(original.files);
    b.outputs={{assessment,"json"}};b.files={{assessment,R"({"rules":[]})"}};
    b.contract="Request\n"+original.request;
    if(!original.update.empty())b.contract+="\nLatest clarification\n"+original.update;
    b.contract+="\nProject contract\n"+original.contract+"\nTarget stack "+original.stack+
        "\nTarget outputs "+original.outputs.dump()+R"(
Write {"rules":[{"quote":"verbatim fragment of a requirement","targets":["exact output path"],"test":{...}}]}. Cover each output. Use separate rules for independent obligations. Quote the request, clarification or contract verbatim. Prefer checks that allow equivalent answers. Challenge common mistakes and verify arithmetic and boundary conditions.
)";
    if(brief.code()){
        b.contract+=R"(Use {"cases":[{"input":...,"expected":...}]} with executable examples for the original entry point. Predict results independently and use the actual types.)";
    }else{
        b.contract+=R"(Use {"path":"name","equals":...} for a unique exact output. Use actual JSON values for JSON and strings for text.)";
        if(env.calculator)b.contract+=R"( For invariants and multiple valid results use {"sql":"SELECT ..."} on files(path,content,writable). Name every target path explicitly. Return one cell with 1 for pass or 0 for fail. The predicate must run on the initial files.)";
    }
    exam.required=Json::array({"grounded-checks"});exam.final_checks=Json::array({"well-formed"});
    exam.spec=exam.origin=fingerprint(Json::array({"assessment-v2",b.identity(),brief.origin}));
    exam.checker=[env,brief,spec=exam.spec](const Json& files,bool audit){
        string problem;
        try{compile_assessment(env,brief,parse(text(files,assessment)));}
        catch(const Error& ex){problem=clean_message(ex.what(),320);}
        auto receipt=open_receipt(spec,files,Json{{audit?"well-formed":"grounded-checks",problem.empty()}},audit);
        receipt["note"]=problem.empty()?"Well formed. Check the meaning, coverage and arithmetic of the rules.":problem;
        return receipt;
    };
    return exam;
}
Options assessment_options(const Options& opts,const Project& b,const Project& exam){
    auto o=opts;o.arm="full";o.team=false;o.parallelism=1;
    o.pin=fingerprint(Json::array({opts.pin,b.origin,"assessment",exam.spec}));
    return o;
}
Options implementation_options(const Options& opts,const Project& b,const Project& task,const Json& plan){
    auto o=opts;o.arm="full";
    o.pin=fingerprint(Json::array({opts.pin,b.origin,plan.at("hash"),"implementation",task.spec,opts.team}));
    return o;
}
set<string> alternatives(const string& kind,const string& value){
    set<string> tests;
    if(kind=="text"){
        size_t end=value.size();
        if(end){
            --end;
            while(end>0&&(static_cast<unsigned char>(value[end])&192)==128)--end;
        }
        tests={"",value+"?",value.substr(0,end)};
        tests.erase(value);return tests;
    }
    auto x=parse(value);
    tests.insert("null");
    if(x.is_array()){
        tests.insert("[]");
        if(!x.empty()){
            auto shorter=x;shorter.erase(shorter.begin());tests.insert(shorter.dump());
        }
        auto reversed=x;std::reverse(reversed.begin(),reversed.end());tests.insert(reversed.dump());
        auto longer=x;longer.push_back(nullptr);tests.insert(longer.dump());
    }else if(x.is_object()){
        tests.insert("{}");
        if(!x.empty()){
            auto shorter=x;shorter.erase(shorter.begin());tests.insert(shorter.dump());
        }
        for(const auto& [name,v]:x.items()){
            Json changed=x;
            if(v.is_boolean())changed[name]=!v.get<bool>();
            else if(v.is_number())changed[name]=v.get<double>()+1.0;
            else if(v.is_string())changed[name]=str(v)+"?";
            else changed[name]=v.is_null()?Json(0):Json(nullptr);
            tests.insert(changed.dump());
            if(tests.size()>=8)break;
        }
    }else{
        for(auto sample:{"0","1","false","true","\"\"","\"changed\""})tests.insert(sample);
    }
    tests.erase(x.dump());return tests;
}
Json sensitivity(const Environment& env,const Project& task,const Json& files){
    Json report=arr();
    if(task.code())return report;
    for(const auto& [name,kind]:task.brief.outputs.items()){
        size_t tried=0,rejected=0;
        for(const auto& replacement:alternatives(str(kind),text(files,name))){
            ++tried;
            auto modified=files;modified[name]=replacement;
            if(!flag(task.evaluate(env,modified),"pass"))++rejected;
        }
        report.push_back({{"tried",tried},{"rejected",rejected}});
    }
    return report;
}
bool insensitive(const Json& report){
    for(const auto& row:report)if(num(row,"tried")>0&&num(row,"rejected")==0)return true;
    return false;
}
struct Record {
    Project exam,task;
    Options first,second;
    Json plan,implementation,graded,summary;
};
Record verify_candidate(const Environment& env,const Project& b,const fs::path& dir,const Options& opts){
    b.unchanged();
    Record r;
    r.exam=assessor(env,b);r.first=assessment_options(opts,b,r.exam);
    r.plan=frozen_files(env,r.exam,dir/"assessment",r.first);
    auto criteria=grade(env,r.exam,dir/"assessment",r.first,false);
    require(text(criteria.at("gate"),"action")=="candidate","invalid-assessment");
    auto proposal=parse(text(r.plan.at("files"),assessment));
    r.task=compile_assessment(env,b,proposal);
    r.second=implementation_options(opts,b,r.task,r.plan);
    r.implementation=frozen_files(env,r.task,dir/"work",r.second);
    r.graded=grade(env,r.task,dir/"work",r.second,false);
    require(text(r.graded.at("gate"),"action")=="candidate","missing-candidate");
    auto report=sensitivity(env,r.task,r.implementation.at("files"));
    require(!insensitive(report),"insensitive-assessment");
    r.summary=read_json(dir/"summary.json");
    require(text(r.summary,"revision")==text(r.implementation,"hash")&&text(r.summary,"assessment")==text(r.plan,"hash")&&
        r.summary.at("accepted")==false&&text(r.summary,"authority")=="model"&&num(r.summary,"exported")==i64(b.brief.outputs.size())&&
        same(r.summary.at("sensitivity"),report),"mismatched-candidate-summary");
    verify_export(dir/"work"/"candidate",b.brief,r.implementation.at("files"));
    return r;
}
void check_decision(const Environment& env,const fs::path& dir,const Json& binding,const Json& result,bool save){
    Json body={{"arm","operator"},{"model",model},{"spec",binding.at("spec")},{"hash",binding.at("revision")},
        {"pin",binding.at("pin")},{"binding",binding},{"result",result}};
    Journal proof(env,dir,"independent.sqlite");
    if(save&&proof.previous.is_null())proof.save(body);
    Journal log(env,dir,"independent.sqlite");
    require(log.seq==1&&!log.pending&&same(log.previous,body),"unconfirmed-decision");
}
}
Project compile_assessment(const Environment& env,const Project& b,const Json& proposal){
    require(b.kind=="brief"&&b.spec.empty()&&!b.model_checks,"expected-untested-brief");
    const auto& rules=field(proposal,"rules");
    require(exactly(proposal,{"rules"})&&rules.is_array()&&!rules.empty(),"expected-nonempty-rules-array");
    set<string> coverage;
    Json checks=arr();
    vector<Expectation> predictions;
    for(const auto& row:rules){
        string name="claim-"+std::to_string(checks.size()+1);
        require(exactly(row,{"quote","targets","test"})&&nonempty(field(row,"quote")),name+" needs quote targets and test");
        const auto& quote=text(row,"quote");
        const auto& brief=b.brief;
        require(brief.request.find(quote)!=string::npos||brief.update.find(quote)!=string::npos||
            brief.contract.find(quote)!=string::npos,name+" needs a verbatim requirement");
        const auto& targets=row.at("targets");
        require(targets.is_array()&&!targets.empty(),name+" needs real targets");
        set<string> unique;
        for(const auto& t:targets){
            require(nonempty(t)&&has(brief.outputs,str(t))&&unique.insert(str(t)).second,name+" needs distinct output paths");
            coverage.insert(str(t));
        }
        auto test=row.at("test");
        if(b.code()){
            require(exactly(test,{"cases"})&&test.at("cases").is_array()&&!test.at("cases").empty(),name+" needs test cases");
            for(const auto& sample:test.at("cases")){
                require(exactly(sample,{"input","expected"}),name+" needs input and expected");
                input_shape(brief.stack,sample.at("input"));
                predictions.push_back({sample.at("input"),sample.at("expected"),name});
            }
        }else if(exactly(test,{"path","equals"})){
            require(targets.size()==1&&targets[0]==test["path"],name+" must check its own target");
            predictions.push_back({Json{{"output",test.at("path")}},test.at("equals"),name});
        }else if(exactly(test,{"sql"})){
            const auto& query=text(test,"sql");
            for(const auto& t:targets)require(query.find(str(t))!=string::npos,name+" must mention each target");
            auto result=select(env,brief,brief.files,query);
            const auto& rows=result.at("rows");
            require(rows.size()==1&&rows[0].size()==1&&(rows[0][0].is_null()||rows[0][0]==0||rows[0][0]==1),
                name+" needs one Boolean cell even before edits");
        }else throw Error(name+" unsupported predicate");
        test["id"]=name;checks.push_back(test);
    }
    require(coverage.size()==b.brief.outputs.size(),"cover-every-output");
    auto p=b;
    p.kind="generated";p.origin=fingerprint(Json::array({b.origin,proposal}));
    p.visible=p.hidden=checks;p.model_checks=true;
    if(!predictions.empty())p.predictions=[claims=std::move(predictions)](const Json&){return claims;};
    p.seal(env);
    return p;
}
Json brief_run(const Environment& env,const Project& b,const fs::path& dir,const Options& opts,const Inference& client){
    require(b.kind=="brief"&&opts.arm=="full"&&!opts.worker,"brief-requires-full-run");
    private_dir(dir);Lease lock(dir/"brief.lock");
    auto exam=assessor(env,b);
    auto first=assessment_options(opts,b,exam);
    auto plan=play(env,exam,dir/"assessment",first,client);
    if(!flag(plan,"frozen"))return {{"phase","assessment"},{"pending",true}};
    auto prepared=grade(env,exam,dir/"assessment",first);
    if(text(prepared.at("gate"),"action")!="candidate"){
        Json bad={{"phase","assessment"},{"pending",false},{"accepted",false},{"reason","invalid-assessment"},
            {"calls",num(plan,"calls")},{"tokens",num(plan,"tokens")},{"authority","model"},{"exported",0}};
        bind_file(dir/"summary.json",bad);return bad;
    }
    auto proposal=parse(text(plan.at("files"),assessment));
    auto task=compile_assessment(env,b,proposal);
    auto second=implementation_options(opts,b,task,plan);
    auto t=play(env,task,dir/"work",second,client);
    if(!flag(t,"frozen"))return {{"phase","work"},{"pending",true}};
    auto v=grade(env,task,dir/"work",second);
    require(text(v.at("gate"),"action")!="accept","model-cannot-authorize-acceptance");
    auto candidate=text(v.at("gate"),"action")=="candidate";
    auto report=candidate?sensitivity(env,task,t.at("files")):arr();
    auto weak=insensitive(report);
    b.unchanged();
    const auto exported=candidate&&!weak?t.at("files").size():0;
    Json summary={{"phase","complete"},{"pending",false},{"accepted",false},{"authority","model"},{"exported",exported},
        {"reason",weak?"insensitive-check":text(v.at("gate"),"reason")},{"revision",text(t,"hash")},{"assessment",text(plan,"hash")},
        {"proposed",proposal.at("rules").size()},{"sensitivity",report},{"calls",num(plan,"calls")+num(v,"allCalls")},
        {"tokens",num(plan,"tokens")+num(v,"allTokens")},{"workers",num(v.at("workers"),"workers")}};
    if(exported)export_files(dir/"work"/"candidate",b.brief,t.at("files"));
    bind_file(dir/"summary.json",summary);
    return summary;
}
Json brief_verify(const Environment& env,const Project& b,const fs::path& dir,const Options& opts,const Project& independent){
    require(b.kind=="brief"&&independent.kind=="project"&&!independent.model_checks&&b.brief.identity()==independent.brief.identity(),"mismatched-contract");
    Lease lock(dir/"brief.lock");
    auto r=verify_candidate(env,b,dir,opts);
    auto& t=r.implementation;
    Json binding={{"pin",opts.pin},{"revision",text(t,"hash")},{"candidate",r.task.spec},{"contractId",b.brief.identity()},
        {"spec",independent.spec},{"assessment",text(r.plan,"hash")}};
    require(independent.spec!=r.task.spec,"different-assessor-required");
    independent.unchanged();
    bind_file(dir/"independent.json",binding);
    auto open=independent.evaluate(env,t.at("files"));
    auto audit=independent.evaluate(env,t.at("files"),true);
    independent.unchanged();b.unchanged();
    require(same(read_json(dir/"independent.json"),binding),"changed-verifier-binding");
    frozen_files(env,r.exam,dir/"assessment",r.first);
    frozen_files(env,r.task,dir/"work",r.second);
    verify_export(dir/"work"/"candidate",b.brief,t.at("files"));
    Json external=binding;
    external.update({{"authority","operator"},{"bound",true},{"hash",t.at("hash")},{"required",independent.required},
        {"finalChecks",independent.final_checks},{"open",open},{"audit",audit}});
    auto decision=state_gate(env,t,{{"frozen",true},{"audit",r.graded.at("hidden")},{"independent",external}});
    bool ok=text(decision,"action")=="accept";
    Json outcome={{"accepted",ok},{"authority","operator"},{"revision",t.at("hash")},{"verifier",independent.spec},
        {"reason",text(decision,"reason")},{"open",Json::array({open["passed"],open["count"]})},
        {"audit",Json::array({audit["passed"],audit["count"]})},{"modelCalls",0},{"exported",ok?t.at("files").size():0}};
    check_decision(env,dir,binding,outcome,true);
    bind_file(dir/"independent-result.json",outcome);
    if(ok)export_files(dir/"work"/"delivery",b.brief,t.at("files"));
    return outcome;
}
Json brief_status(const Environment& env,const Project& b,const fs::path& dir,const Options& opts){
    Json result={{"project",b.brief.id},{"mode",opts.team?"team":"solo"}};
    for(auto phase:{"assessment","work"}){
        if(present(dir/phase/"progress.sqlite")){
            Journal log(env,dir/phase);
            result[phase]=stats(log.previous);
        }
    }
    if(present(dir/"summary.json")){
        auto summary=read_json(dir/"summary.json");
        require(summary.at("accepted")==false&&text(summary,"authority")=="model","untrusted-brief-summary");
        if(num(summary,"exported"))verify_candidate(env,b,dir,opts);
        result["summary"]=summary;
    }
    if(present(dir/"independent-result.json")){
        auto record=read_json(dir/"independent.json"),outcome=read_json(dir/"independent-result.json");
        auto candidate=verify_candidate(env,b,dir,opts);
        check_decision(env,dir,record,outcome,false);
        require(text(record,"pin")==opts.pin&&text(record,"revision")==text(candidate.implementation,"hash")&&
            text(record,"contractId")==b.brief.identity()&&text(record,"assessment")==text(candidate.plan,"hash")&&
            text(record,"candidate")==candidate.task.spec&&text(record,"spec")==text(outcome,"verifier"),"unrelated-decision");
        if(flag(outcome,"accepted"))verify_export(dir/"work"/"delivery",b.brief,candidate.implementation.at("files"));
        result["independent"]=outcome;
    }else if(present(dir/"independent.sqlite")||present(dir/"independent.json"))result["verificationPending"]=true;
    return result;
}
} // namespace proof
