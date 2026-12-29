#include "engine.hpp"
#include <charconv>
#include <csignal>
#include <cstdlib>
#include <sys/stat.h>
#include <unistd.h>
using namespace proof;

namespace {
std::atomic_bool drain{false};
constexpr string_view help=R"(Proofloop · synthetic local trials
  proofloop demo | list
  proofloop inspect <directory>
  proofloop work <directory> <trial> <port|socket> <deployment-sha256> [--team [--jobs=N]]
  proofloop progress <directory> <trial>
  proofloop brief <directory> <trial> <port|socket> <deployment-sha256> [--team [--jobs=N]]
  proofloop brief-status <directory> <trial>
  proofloop verify-brief <directory> <trial> <independent-project>
  proofloop solve <sample> <trial> <port|socket> <deployment-sha256> [--team [--jobs=N]]
  proofloop status <sample> <trial>
  proofloop run <sample> <trial> <control|full> <port|socket> <deployment-sha256>
  proofloop score <sample> <trial>
  proofloop profile <sample> <trial> <review|forecast> <port|socket> <deployment-sha256>
  proofloop compare <sample> <trial>
  proofloop profile-work <directory> <trial> <review|forecast> <port|socket> <deployment-sha256>
  proofloop compare-work <directory> <trial>
  proofloop study <directory> <trial> <standard|assured> <port|socket> <deployment-sha256> [--team]
  proofloop evaluate <directory> <trial>
  proofloop review-study <directory> <trial> <reason|verify> <port|socket> <deployment-sha256>
  proofloop review-score <directory> <trial>
  proofloop relation-study <directory> <trial> <assured|relations> <port|socket> <deployment-sha256>
  proofloop relation-score <directory> <trial>
  proofloop generation-study <directory> <trial> <high-greedy|high-sampled|xhigh-greedy|xhigh-sampled> <port|socket> <deployment-sha256>
  proofloop generation-score <directory> <trial>

Run from the repository root. Every live trial uses a single local qwen4-local endpoint.
Append --assure to work, solve or brief for an independent evidence check on every output.
Use --relations for independent related inputs on work or solve.
For standalone runs append --effort=off|low|high|xhigh and/or --sampling=greedy|qwen last.
A standalone run can delegate when explicitly enabled. Scores of paired arms stay sealed until both freeze.
)";
fs::path location(const char* executable){
    fs::path name(executable);
    if(name.has_parent_path())return fs::canonical(name).parent_path();
    const auto* path=std::getenv("PATH");
    require(path,"missing-search-path");
    string all(path);
    for(size_t i=0;i<all.size();){
        auto end=all.find(':',i);
        if(end!=i){
            auto candidate=fs::path(all.substr(i,end-i))/name;
            if(access(candidate.c_str(),X_OK)==0&&fs::is_regular_file(candidate))return fs::canonical(candidate).parent_path();
        }
        if(end==string::npos)break;
        i=end+1;
    }
    throw Error("cannot-locate-tools");
}
size_t jobs(const string& option){
    require(option.starts_with("--jobs="),"expected-jobs");
    unsigned n=0;
    auto last=option.data()+option.size();
    auto result=std::from_chars(option.data()+7,last,n);
    require(result.ec==std::errc()&&result.ptr==last&&n>0,"invalid-concurrency");
    return n;
}
Json status(const Environment& env,const fs::path& dir,const string& name){
    Json report={{"mode",name}};
    if(!present(dir/"progress.sqlite")){report["stage"]="unstarted";return report;}
    Journal journal(env,dir);
    const auto& t=journal.previous;
    if(t.is_null()){report["stage"]="initializing";return report;}
    report.update(stats(t));report["sequence"]=journal.seq;
    report["stage"]=flag(t,"frozen")?"frozen":flag(t,"waiting")?"awaiting-reply":"working";
    i64 tokens=num(t,"tokens"),calls=num(t,"calls"),workers=0;
    for(const auto& batch:t.at("batches"))for(const auto& r:batch.at("reports")){
        ++workers;calls+=num(r,"calls");tokens+=num(r,"tokens");
    }
    if(has(t,"batch")){
        const auto& batch=t.at("batch");
        const auto& ticket=text(batch,"ticket");
        require(string_key(ticket),"invalid-ticket");
        report["activeBatch"]=arr();
        for(size_t i=0;i<batch.at("jobs").size();i++){
            auto path=dir/"delegates"/ticket/std::to_string(i);
            Json child={{"index",i},{"stage","queued"}};
            if(present(path/"progress.sqlite")){
                auto task=Journal(env,path).previous;
                child["stage"]=flag(task,"frozen")?"submitted":flag(task,"waiting")?"awaiting-reply":"working";
                child.update(pick(task,{"calls","tokens","edits","submitted"}));
                calls+=num(task,"calls");tokens+=num(task,"tokens");
            }
            report["activeBatch"].push_back(child);
        }
    }
    report["closedWorkers"]=workers;report["allCalls"]=calls;report["allTokens"]=tokens;
    return report;
}
Json digest(const Json& verdict){
    auto r=pick(verdict,{"project","allCalls","allTokens","arm","model","stop","forecast","local","review","formatErrors","compactions","assurance","evidence","recoveries","dataFrames","searches","inquiries","sourceProbes","comparisons"});
    r["decision"]=text(verdict.at("gate"),"action");r["reason"]=text(verdict.at("gate"),"reason");
    r["accepted"]=r["decision"]=="accept";r["workers"]=num(field(verdict,"workers"),"workers");
    const auto& audit=verdict.at("hidden");
    r["held"]=Json::array({num(audit,"passed"),num(audit,"count")});
    if(has(audit,"witness"))r["witness"]=text(audit,"witness");
    return r;
}
int run(const Environment& env,vector<string> a){
    auto cmd=a.at(0);
    optional<string> effort,sampling;
    while(a.size()>1){
        const auto& option=a.back();
        if(option.starts_with("--sampling=")){
            require(!sampling,"duplicate-sampling-option");
            sampling=option.substr(11);
            require(*sampling=="qwen"||*sampling=="greedy","expected-qwen-or-greedy-sampling");
        }else if(option.starts_with("--effort=")){
            require(!effort,"duplicate-effort-option");
            effort=option.substr(9);
            require(*effort=="xhigh"||*effort=="high"||*effort=="low"||*effort=="off","unknown-effort");
        }else break;
        require(cmd=="solve"||cmd=="work"||cmd=="brief","generation-options-standalone-only");
        a.pop_back();
    }
    const bool relate=a.size()>1&&a.back()=="--relations";
    require(!relate||cmd=="solve"||cmd=="work","relations-require-a-project-or-catalog-entry");
    const bool evidence=relate||(a.size()>1&&a.back()=="--assure");
    if(evidence){
        require(cmd=="solve"||cmd=="work"||cmd=="brief","assurance-requires-a-standalone-trial");
        a.pop_back();
    }
    if(cmd=="demo"&&a.size()==1){emit(demo(env));return 0;}
    if(cmd=="list"&&a.size()==1){
        for(const auto& name:catalog(env))emit(example(env,name).inspect());
        return 0;
    }
    if(cmd=="inspect"&&a.size()==2){
        auto r=load_project(env,a[1]).inspect();r["calculator"]=env.calculator;
        r["compute"]=env.compute;r["computeJson"]=env.compute_json;emit(r);return 0;
    }
    const bool study=cmd=="study"||cmd=="evaluate";
    const bool tools=cmd=="review-study"||cmd=="review-score";
    const bool comparisons=cmd=="relation-study"||cmd=="relation-score";
    const bool generation=cmd=="generation-study"||cmd=="generation-score";
    const bool paired=cmd=="generation-study"||cmd=="relation-study"||cmd=="run"||cmd=="profile"||cmd=="profile-work"||cmd=="study"||cmd=="review-study";
    const bool score=cmd=="generation-score"||cmd=="relation-score"||cmd=="score"||cmd=="compare"||cmd=="compare-work"||cmd=="evaluate"||cmd=="review-score";
    const bool solve=cmd=="solve"||cmd=="work"||cmd=="brief";
    const bool check=cmd=="status"||cmd=="progress"||cmd=="brief-status";
    const bool confirm=cmd=="verify-brief";
    const bool brief=cmd=="brief"||cmd=="brief-status"||confirm;
    const bool external=cmd=="profile-work"||cmd=="compare-work";
    const bool project=brief||cmd=="work"||cmd=="progress"||study||external||tools||comparisons||generation;
    require((solve&&a.size()>=5&&a.size()<=7)||(paired&&(a.size()==6||(study&&a.size()==7)))||((score||check)&&a.size()==3)||
            (confirm&&a.size()==4),"invalid-arguments");
    auto p=project?load_project(env,a[1],brief):example(env,a[1]);
    const bool variant=cmd=="profile"||cmd=="compare"||external;
    require(!variant||p.forecastable(),"prediction-inputs-required");
    require(!(relate||comparisons)||p.code()||env.calculator,"comparisons-require-read-only-observations");
    const auto root=env.run(a[2],p.brief.id);
    const auto header=root/"pin.json";
    const string source=brief?"brief":project?"project":"catalog";
    Json identity={{"project",p.brief.id},{"source",source},{"origin",p.origin},{"spec",p.spec},{"build",env.build}};
    vector<string> arms=variant?vector<string>{"review","forecast"}:vector<string>{"control","full"};
    if(study)arms={"standard","assured"};
    if(tools)arms={"reason","verify"};
    if(comparisons)arms={"assured","relations"};
    const vector<string> settings={"high-greedy","high-sampled","xhigh-greedy","xhigh-sampled"};
    if(generation)arms=settings;
    const string comparison=generation?"generation-grid":comparisons?"relation-pair":tools?"review-pair":study?"assurance-pair":variant?"prediction-pair":"baseline-pair";
    if(solve||paired){
#ifndef __APPLE__
        require(!p.code(),"source-target-requires-macos-sandbox");
#endif
        const auto& route=a[paired?4:3];const auto& deployment=a[paired?5:4];
        require(string_key(deployment)&&!route.empty()&&route.find(',')==string::npos,"require-one-route-and-deployment-digest");
        const bool team=(solve&&a.size()>5)||(study&&a.size()>6);
        require(!team||a[paired?6:5]=="--team","team-opt-in-required");
        const auto limit=team?(study?size_t(1):a.size()>6?jobs(a[6]):size_t(INT32_MAX)):size_t(1);
        require(!paired||std::find(arms.begin(),arms.end(),a[3])!=arms.end(),"incorrect-mode");
        identity["deployment"]=deployment;identity["mode"]=paired?comparison:(team?"team":"solo");
        identity["team"]=team;
        identity["parallelism"]=limit;identity["assurance"]=evidence||generation;
        if(relate)identity["relations"]=true;
        if(effort&&*effort!="high")identity["effort"]=*effort;
        if(sampling&&*sampling=="qwen")identity["sampling"]="qwen";
        bind_file(header,identity);
    }else{
        require(present(header),"trial-not-started");
        auto previous=read_json(header);
        for(const auto& [key,v]:identity.items()){
            if(key=="build"&&check&&!brief)continue;
            require(field(previous,key)==v,"incompatible-project-or-build");
        }
        identity=previous;
    }
    auto mode=text(identity,"mode");
    require(mode=="solo"||mode=="team"||mode=="baseline-pair"||mode=="prediction-pair"||mode=="assurance-pair"||mode=="review-pair"||mode=="relation-pair"||mode=="generation-grid","bad-trial-mode");
    const bool pair=mode.ends_with("-pair")||mode=="generation-grid";
    if(mode=="generation-grid")
        require(flag(identity,"assurance")&&!flag(identity,"team")&&!has(identity,"effort")&&
                !has(identity,"sampling")&&!flag(identity,"relations"),"generation-settings-are-fixed");
    if((brief||solve)&&pair)throw Error("standalone-trial-required");
    Options opts;
    if(has(identity,"effort"))opts.effort=text(identity,"effort");
    if(has(identity,"sampling")){
        require(text(identity,"sampling")=="qwen","unexpected-sampling-policy");
        opts.qwen_sampling=true;
    }
    opts.pin=fingerprint(identity);
    opts.team=flag(identity,"team");opts.assure=flag(identity,"assurance");
    opts.relations=flag(identity,"relations");
    opts.parallelism=size_t(num(identity,"parallelism",1));
    opts.can_start=[](){return !drain.load()&&!interrupted.load();};
    opts.on_event=[](const Json& s){emit(s);};
    auto arm_options=[&](const string& arm){
        auto o=opts;o.arm=arm=="control"?"control":"full";o.forecast=arm!="review";o.guided=arm!="control";
        if(study)o.assure=arm=="assured";
        if(comparisons){o.assure=true;o.relations=arm=="relations";}
        if(tools){o.assure=true;o.review_tools=arm=="verify";}
        if(generation){
            require(std::find(settings.begin(),settings.end(),arm)!=settings.end(),"unknown-generation-setting");
            o.effort=arm.starts_with("xhigh-")?"xhigh":"high";
            o.qwen_sampling=arm.ends_with("-sampled");
        }
        return o;
    };
    if(check){
        if(brief)emit(brief_status(env,p,root/mode,opts));
        else if(pair){
            if(mode=="generation-grid")arms=settings;
            if(mode=="prediction-pair")arms={"review","forecast"};
            if(mode=="assurance-pair")arms={"standard","assured"};
            if(mode=="relation-pair")arms={"assured","relations"};
            if(mode=="review-pair")arms={"reason","verify"};
            for(const auto& k:arms)emit(status(env,root/k,k));
        }else emit(status(env,root/mode,mode));
        return 0;
    }
    if(confirm){
        auto operator_project=load_project(env,a[3]);
        auto result=brief_verify(env,p,root/mode,opts,operator_project);
        emit(result);return flag(result,"accepted")?0:3;
    }
    if(score){
        require(mode==comparison,"paired-run-required");
        for(const auto& arm:arms)frozen_files(env,p,root/arm,arm_options(arm));
        for(const auto& arm:arms){
            auto result=digest(grade(env,p,root/arm,arm_options(arm)));
            result["variant"]=arm;emit(result);
        }
        return 0;
    }
    const auto route=a.at(paired?4:3);
    auto client=local_client(env,route,opts.team);
    if(brief){
        auto result=brief_run(env,p,root/mode,opts,client);
        emit(result);
        if(flag(result,"pending"))return 75;
        return num(result,"exported")?0:3;
    }
    const auto& label=paired?a[3]:mode;
    auto o=arm_options(label);
    auto t=play(env,p,root/label,o,client);
    if(!flag(t,"frozen"))return 75;
    if(paired){
        emit({{"stage","frozen"},{"variant",label},{"revision",t.at("hash")}});
        return 0;
    }
    auto result=digest(delivery(env,p,root/label,o));
    emit(result);
    return flag(result,"accepted")?0:3;
}
}
int main(int argc,char** argv){
    umask(0077);
    std::signal(SIGPIPE,SIG_IGN);
    for(auto signal:{SIGTERM,SIGINT})std::signal(signal,[](int){interrupted.store(true);});
    std::signal(SIGUSR1,[](int){drain.store(true);});
    try{
        if(argc<2||string_view(argv[1])=="--help"||string_view(argv[1])=="help"){std::cout<<help;return 0;}
        auto env=Environment::locate(fs::current_path(),location(argv[0]));
        return run(env,vector<string>(argv+1,argv+argc));
    }catch(const Error& e){std::cerr<<clean_message(e.what())<<'\n';return 2;}
     catch(const std::exception&){std::cerr<<"request-failed\n";return 2;}
}
