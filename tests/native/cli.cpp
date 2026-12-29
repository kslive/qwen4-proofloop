#include "loopback.hpp"
#include <future>
#include <sstream>
#include <spawn.h>
#include <sys/wait.h>

using namespace proof;
namespace {
int spawn_paused(vector<string> args,std::promise<pid_t>& promise){
    std::vector<char*> argv;
    for(auto& a:args)argv.push_back(a.data());
    argv.push_back(nullptr);
    string path="PATH=/usr/bin:/bin";
    char* envp[]={path.data(),nullptr};
    posix_spawn_file_actions_t actions;
    require(posix_spawn_file_actions_init(&actions)==0,"test-spawn");
    for(int fd:{0,1,2})require(posix_spawn_file_actions_addopen(&actions,fd,"/dev/null",fd==0?O_RDONLY:O_WRONLY,0)==0,"test-redirect");
    pid_t pid=-1;
    auto err=posix_spawn(&pid,argv[0],&actions,nullptr,argv.data(),envp);
    posix_spawn_file_actions_destroy(&actions);
    require(!err&&pid>0,"test-start");
    promise.set_value(pid);
    int status=0;
    pid_t got;
    do got=::waitpid(pid,&status,0);while(got<0&&errno==EINTR);
    require(got==pid&&WIFEXITED(status),"test-wait");
    return WEXITSTATUS(status);
}
void exercise(test::Suite& s){
    using namespace test;
    auto program=s.env.bin/"proofloop";
    struct Return {fs::path prev=fs::current_path();~Return(){fs::current_path(prev);}} back;
    fs::create_directory(s.dir/"examples");
    fs::copy_file(s.env.root/"examples"/"postcards.json",s.dir/"examples"/"postcards.json");
    fs::current_path(s.dir);
    auto cli=[&](vector<string> args,int code=0){
        auto r=execute(program,args,"",20000);
        require(r.status==code,"cli-"+args.at(0)+"-"+std::to_string(r.status)+"-"+clean_message(r.err));
        std::istringstream input(r.out);string line;Json events=arr();
        while(std::getline(input,line))if(!line.empty())events.push_back(parse(line));
        return events;
    };
    auto manifest=parse(R"({"changes":[{"path":"manifest.json","content":{"East":[34,10],"South":[25]}}],"run":true})");
    auto wrong=manifest;wrong["changes"][0]["content"]["East"]=Json::array({10,34});
    auto spawn=parse(R"({"delegate":[{"goal":"Organize the items.","write":["manifest.json"]},{"goal":"Review exclusions.","write":[]}]})");
    Json worker=manifest;worker.erase("run");worker["done"]="Arrange in input order";
    auto deployment=sha("standard-model");
    for(const string name:{"pair","solo","sequential","concurrent","drain","assure","sampled","deeper"}){
        std::promise<pid_t> child;
        auto future=child.get_future();
        const bool pair=name=="pair",team=name=="concurrent"||name=="sequential";
        vector<Json> tape={test::read,test::plan};
        if(pair)tape.push_back(test::done);
        if(team)tape.insert(tape.end(),{spawn,"worker","worker"});
        else tape.push_back(manifest);
        tape.insert(tape.end(),{test::pass,test::done});
        if(pair)tape.insert(tape.end(),{test::read,wrong,test::done});
        if(name=="assure")tape.push_back(parse(R"({"decision":"ready","items":[{"ids":["R1","C1","F1","U1"],"path":"manifest.json","quote":"East","why":"Two nonempty destinations with the eligible order IDs in the source order."}]})"));
        std::atomic_int calls=0,probes=0;
        Server server([&](const string& path,const Json& q)->Reply{
            if(path=="/v1/models")return {identity};
            if(path=="/tokenize")return {R"({"tokens":[1,2,3]})"};
            if(path=="/props"){
                probes++;
                if(name=="concurrent")return {R"({"total_slots":3})"};
                return {"",404};
            }
            require(path=="/v1/chat/completions"&&q.at("messages").size()==2,"cli-endpoint");
            bool recipe=name=="sampled"||name=="sequential";
            require(text(q,"reasoning_effort")==string(name=="deeper"?"xhigh":"high"),"selected-effort");
            require(recipe?num(q,"top_k")==20&&q.at("temperature")==Json(1.0):
                num(q,"temperature")==0&&!has(q,"top_k"),"selected-recipe");
            const auto i=calls++;
            if(name=="drain"&&!i){
                auto pid=future.get();
                require(pid>0&&::kill(pid,SIGUSR1)==0,"test-drain");
            }
            require(size_t(i)<tape.size(),"extra-inference");
            auto value=tape[i];
            if(value=="worker")value=text(q.at("messages")[1],"content").find("Organize the items.")!=string::npos?
                worker:Json{{"done","Exclude canceled and delivered orders."}};
            return {answer(value)};
        });
        auto port=server.route;
        vector<string> args=pair?vector<string>{"run","postcards",name,"full",port,deployment}:
                                 vector<string>{"solve","postcards",name,port,deployment};
        if(team)args.push_back("--team");
        if(name=="assure")args.push_back("--assure");
        if(name=="sampled"||name=="sequential")args.push_back("--sampling=qwen");
        if(name=="deeper")args.push_back("--effort=xhigh");
        auto root=s.dir/"runs"/name/"postcards";
        auto status=[&](){return cli({"status","postcards",name});};
        if(name=="drain"){
            auto command=args;command.insert(command.begin(),program.string());
            s.check(spawn_paused(command,child)==75,"soft-exit");
            s.check(calls==1&&num(status().back(),"calls")==1&&present(root/"solo"/"turn-1.json"),"saved-turn");
        }
        if(pair){
            auto full=cli(args);
            s.check(text(full.back(),"stage")=="frozen"&&calls==6,"arm-ready");
            auto snapshot=status();
            s.check(snapshot.dump().find("manifest.json")==string::npos&&snapshot.dump().find("orders.json")==string::npos,"no-content");
            cli({"score","postcards",name},2);
            s.check(!present(root/"full"/"verdict.json"),"withheld-until-both");
            cli(args);
            args[3]="control";args[5]=sha("different");
            cli(args,2);
            s.check(calls==6,"no-duplicate");
            args[5]=deployment;
            cli(args);
            auto scores=cli({"score","postcards",name});
            s.check(scores.size()==2&&!flag(scores[0],"accepted")&&flag(scores[1],"accepted"),"independent-scoring");
        }else{
            cli({"solve","postcards",name,port+","+port,deployment,"--team"},2);
            auto result=cli(args).back();
            s.check(flag(result,"accepted")&&num(result,"allCalls")==calls&&num(result,"allTokens")==13*calls,"accepted-"+name);
            if(name=="sampled"||name=="sequential"||name=="deeper"){
                auto stable=calls.load();
                auto altered=args;altered.pop_back();
                cli(altered,2);
                altered=args;altered.push_back(args.back());cli(altered,2);
                altered=args;altered.push_back("--effort=unsupported");cli(altered,2);
                s.check(calls==stable,"sampling-is-part-of-run-identity");
                const auto work=read_json(root/(team?"team":"solo")/"state.json");
                s.check(flag(work,"qwenSampling")==(name!="deeper")&&
                    text(work,"effort")==string(name=="deeper"?"xhigh":"high"),"settings-on-disk");
            }
            if(name=="assure"){
                s.check(flag(result,"assurance")&&num(result["evidence"],"covered")==4,"all-requirements");
                auto unsafe=args;unsafe.pop_back();cli(unsafe,2);
            }
            s.check(num(result,"workers")==int(team)*2&&probes==int(team),"shared-client-"+name);
            s.check(present(root/(team?"team":"solo")/"delivery"/"manifest.json"),"exported-"+name);
            auto state=status().back();
            s.check(num(state,"closedWorkers")==2*int(team)&&num(state,"allCalls")==calls,"status-"+name);
            cli({"score","postcards",name},2);
            cli({"run","postcards",name,"control",port,deployment},2);
        }
        server.finish();
        s.check(size_t(calls)==tape.size(),"exact-reply-count-"+name);
    }
    const auto test_project=test::example(s.env);
    const auto& b=test_project.brief;
    private_dir("bundle");
    durable("bundle/trees",text(b.inputs,"trees"),false);
    auto manifest_doc=Json{{"format","proofloop/1"},{"synthetic",true},{"id","trees"},
        {"request",b.request},{"contract",b.contract},{"outputs",b.outputs},{"inputs",Json::array({"trees"})},
        {"checks",test_project.visible},{"audit",test_project.hidden}};
    bind_file("bundle/proofloop.json",manifest_doc);
    auto cover=parse(R"({"decision":"ready","items":[
        {"ids":["R1","C1","F1"],"path":"one.txt","quote":"Cedar","why":"Correct first title."},
        {"ids":["F2"],"path":"two.txt","quote":"Pine","why":"Correct second title."}]})");
    for(bool team:{false,true}){
        vector<Json> tape={test::plan,test::solve,test::pass,cover,test::plan,test::solve,test::pass};
        std::atomic_int calls=0;
        Server server([&](const string& path,const Json& q)->Reply{
            if(path=="/v1/models")return {identity};
            if(path=="/props")return {R"({"total_slots":4})"};
            if(path=="/tokenize")return {R"({"tokens":[1,2,3]})"};
            require(path=="/v1/chat/completions"&&q.dump().find("protected-first")==string::npos,"no-audit-leak");
            return {answer(tape.at(calls++))};
        });
        string name=team?"team-study":"solo-study";
        vector<string> args={"study","bundle",name,"assured",server.route,deployment};
        if(team)args.push_back("--team");
        cli(args);
        auto dir=s.dir/"runs"/name/"trees";
        auto status=cli({"progress","bundle",name});
        s.check(status.size()==2&&calls==4&&text(status[0],"stage")=="unstarted"&&text(status[1],"stage")=="frozen","assured-first");
        cli({"evaluate","bundle",name},2);
        s.check(!present(dir/"assured"/"verdict.json"),"no-early-score");
        args[3]="standard";
        auto drift=args;
        if(team)drift.pop_back();else drift.push_back("--team");
        cli(drift,2);
        cli(args);cli(args);
        server.finish();
        auto evaluated=cli({"evaluate","bundle",name});
        s.check(calls==7&&evaluated.size()==2&&flag(evaluated[0],"accepted")&&flag(evaluated[1],"accepted")&&
            !flag(evaluated[0],"assurance")&&flag(evaluated[1],"assurance"),"matched-project");
        s.check(!present(dir/"assured"/"delivery")&&!present(dir/"standard"/"delivery"),"measurement-only");
    }
    {
        const vector<string> settings={"high-greedy","high-sampled","xhigh-greedy","xhigh-sampled"};
        const vector<Json> sequence={test::plan,test::solve,test::pass,cover};
        std::atomic_int calls=0;
        Server server([&](const string& path,const Json& q)->Reply{
            if(path=="/v1/models")return {identity};
            if(path=="/tokenize")return {R"({"tokens":[1,2,3]})"};
            require(path=="/v1/chat/completions"&&q.dump().find("protected-first")==string::npos,"no-audit-leak");
            const auto n=size_t(calls++);
            const auto& setting=settings.at(n/sequence.size());
            require(text(q,"reasoning_effort")==string(setting.starts_with("xhigh-")?"xhigh":"high"),"selected-grid-effort");
            require(setting.ends_with("-sampled")?num(q,"top_k")==20&&q.at("temperature")==Json(1.0):
                    num(q,"temperature")==0&&!has(q,"top_k"),"selected-grid-recipe");
            return {answer(sequence.at(n%sequence.size()))};
        });
        auto dir=s.dir/"runs"/"settings"/"trees";
        vector<string> args={"generation-study","bundle","settings","unknown",server.route,deployment};
        cli(args,2);
        args[3]=settings.front();
        auto extra=args;extra.push_back("--sampling=qwen");cli(extra,2);
        extra.back()="--team";cli(extra,2);
        extra.back()="--effort=xhigh";cli(extra,2);
        for(const auto& setting:settings){
            args[3]=setting;
            auto run=cli(args);
            s.check(text(run.back(),"stage")=="frozen"&&text(run.back(),"variant")==setting,"grid-wrote-arm");
            auto t=read_json(dir/setting/"state.json");
            s.check(flag(t,"qwenSampling")==setting.ends_with("-sampled")&&
                    text(t,"effort")==string(setting.starts_with("xhigh-")?"xhigh":"high"),"grid-identity");
            if(setting!=settings.back())cli({"generation-score","bundle","settings"},2);
            s.check(!present(dir/settings.front()/"verdict.json"),"no-early-scoring");
        }
        cli({"relation-score","bundle","settings"},2);
        auto state=cli({"progress","bundle","settings"});
        s.check(state.size()==4,"all-grid-arms-visible");
        cli(args);  // Reopen the last frozen state without another inference.
        server.finish();
        auto results=cli({"generation-score","bundle","settings"});
        s.check(results.size()==4&&calls==16,"grid-inference-count");
        for(size_t i=0;i<results.size();++i)
            s.check(text(results.at(i),"variant")==settings[i]&&flag(results.at(i),"accepted")&&
                flag(results.at(i),"assurance")&&!present(dir/settings[i]/"delivery"),"grid-no-delivery");
    }
    {
        vector<Json> tape={test::plan,test::solve,test::pass,cover,test::plan,test::solve,test::pass,cover};
        std::atomic_int calls=0;
        Server server([&](const string& path,const Json& q)->Reply{
            if(path=="/v1/models")return {identity};
            if(path=="/tokenize")return {R"({"tokens":[1,2,3]})"};
            require(path=="/v1/chat/completions"&&q.dump().find("protected-first")==string::npos,"no-audit-leak");
            auto n=calls++;
            if(n==2||n==6){
                bool offered=q.dump().find("one read-only observation")!=string::npos;
                require(offered==(n==6&&(s.env.calculator||s.env.compute)),"separate-review-capability");
            }
            return {answer(tape.at(n))};
        });
        vector<string> args={"review-study","bundle","reviewers","reason",server.route,deployment};
        cli(args);
        auto dir=s.dir/"runs"/"reviewers"/"trees";
        auto progress=cli({"progress","bundle","reviewers"});
        s.check(progress.size()==2&&calls==4&&text(progress[0],"stage")=="frozen"&&
            text(progress[1],"stage")=="unstarted","sealed-reason-first");
        cli({"review-score","bundle","reviewers"},2);
        cli({"evaluate","bundle","reviewers"},2);
        s.check(!present(dir/"reason"/"verdict.json"),"no-single-arm-release");
        args[3]="verify";cli(args);cli(args);server.finish();
        auto scored=cli({"review-score","bundle","reviewers"});
        s.check(calls==8&&scored.size()==2&&flag(scored[0],"accepted")&&flag(scored[1],"accepted")&&
            flag(scored[0],"assurance")&&flag(scored[1],"assurance"),"same-assurance");
        s.check(!flag(read_json(dir/"reason"/"state.json"),"reviewTools")&&
            flag(read_json(dir/"verify"/"state.json"),"reviewTools"),"pinned-capability");
        s.check(!present(dir/"verify"/"delivery")&&!present(dir/"reason"/"delivery"),"no-export-on-review-pair");
    }
    if(s.env.calculator){
        auto pairs=parse(R"json({"pairs":[{
            "left":"SELECT lower(content) FROM files WHERE path='one.txt'",
            "right":"SELECT substr(content,1,5) FROM files WHERE path='trees'",
            "view":"whole","expect":"same","why":"First name in input order.",
            "citation":{"source":"request","quote":"in that order"}}]})json");
        vector<Json> tape={test::plan,test::solve,pairs,test::pass,cover,
            test::plan,test::solve,test::pass,cover,test::plan,test::solve,pairs,test::pass,cover};
        std::atomic_int calls=0;
        Server server([&](const string& path,const Json& q)->Reply{
            if(path=="/v1/models")return {identity};
            if(path=="/props")return {R"({"total_slots":2})"};
            if(path=="/tokenize")return {R"({"tokens":[1,2,3]})"};
            require(path=="/v1/chat/completions"&&q.dump().find("protected-first")==string::npos,"no-audit-leak");
            auto n=calls++;
            if(n==2||n==11)require(q.dump().find("Cedar")==string::npos,"no-output-leak");
            return {answer(tape.at(n))};
        });
        vector<string> args={"relation-study","bundle","paired-tests","relations",server.route,deployment};
        cli(args);
        auto dir=s.dir/"runs"/"paired-tests"/"trees";
        auto progress=cli({"progress","bundle","paired-tests"});
        s.check(progress.size()==2&&calls==5&&text(progress[0],"stage")=="unstarted"&&
            text(progress[1],"stage")=="frozen","test-first");
        cli({"relation-score","bundle","paired-tests"},2);
        cli({"review-score","bundle","paired-tests"},2);
        s.check(!present(dir/"relations"/"verdict.json"),"no-early-score");
        args[3]="assured";cli(args);cli(args);
        auto scored=cli({"relation-score","bundle","paired-tests"});
        s.check(calls==9&&scored.size()==2&&flag(scored[0],"accepted")&&flag(scored[1],"accepted")&&
            !has(scored[0],"comparisons")&&num(scored[1].at("comparisons"),"checked")==1,"comparison-pair");
        for(string name:{"assured","relations"}){
            auto state=read_json(dir/name/"state.json");
            s.check(flag(state,"reviewTools")&&flag(state,"assurance")&&
                flag(state,"relations")==(name=="relations")&&!present(dir/name/"delivery"),"same-baseline-capabilities");
        }
        auto solo=cli({"work","bundle","pairing-team",server.route,deployment,"--team","--jobs=1","--relations"});
        s.check(calls==14&&flag(solo.back(),"accepted")&&num(solo.back()["comparisons"],"checked")==1,"optional-delegation");
        cli({"work","bundle","pairing-team",server.route,deployment,"--team","--jobs=1","--assure"},2);
        server.finish();
    }
    private_dir("probes");
    durable("probes/trees",text(b.inputs,"trees"),false);
    auto probed=manifest_doc;
    probed["probes"]=Json::array({Json{{"from","trees"},{"path","two.txt"}}});
    bind_file("probes/proofloop.json",probed);
    auto expected=parse(R"({"predictions":[{"value":"Pine"}],"evidence":"second tree capitalized"})");
    vector<Json> sequence={test::plan,test::solve,test::pass,test::plan,test::solve,expected,test::pass};
    std::atomic_int pcalls=0;
    Server challenger([&](const string& path,const Json& q)->Reply{
        if(path=="/v1/models")return {identity};
        if(path=="/tokenize")return {R"({"tokens":[1,2,3]})"};
        require(path=="/v1/chat/completions"&&q.dump().find("protected-first")==string::npos,"no-assessor-leak");
        const auto i=pcalls++;
        if(i==5)require(q.dump().find("Pine")==string::npos&&q.dump().find("filled")==string::npos,"no-answer-leak");
        return {answer(sequence.at(i))};
    });
    cli({"profile-work","bundle","void","review",challenger.route,deployment},2);
    vector<string> args={"profile-work","probes","pair-new","review",challenger.route,deployment};
    cli(args);
    cli({"compare-work","probes","pair-new"},2);
    auto dir=s.dir/"runs"/"pair-new"/"trees";
    s.check(!present(dir/"review"/"verdict.json")&&pcalls==3,"sealed-review");
    args[3]="forecast";
    cli(args);cli(args);
    challenger.finish();
    auto results=cli({"compare-work","probes","pair-new"});
    s.check(pcalls==7&&results.size()==2&&flag(results.at(0),"accepted")&&flag(results.at(1),"accepted")&&
        text(results.at(0),"forecast").empty()&&text(results.at(1),"forecast")=="agree","two-public-probes");
    s.check(!present(dir/"forecast"/"delivery")&&!present(dir/"review"/"delivery"),"no-publishing");
    cli({"evaluate","probes","pair-new"},2);
    cli({"compare-work","bundle","pair-new"},2);
}
}
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        exercise(s);
        std::cout<<s.passed<<" CLI checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
