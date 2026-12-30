#include "report.hpp"
#include <algorithm>
#include <set>
#include <array>

namespace report {
namespace {
struct TrialGroup {
    string key, title;
    vector<string> settings;
    int count;
};
const vector<TrialGroup> cohorts{
    {"short","Short projects",{"legacy","solo","team"},6},
    {"large","Large projects",{"legacy","solo","team"},2},
    {"drafts","Authored checks",{"project","brief"},6},
    {"transfer","Repeatability",{"standard","assured"},12},
    {"relations","Paired observations",{"assured","relations"},4},
    {"reviews","Review tools",{"reason","verify"},4},
    {"guidance","SQL feedback",{"c16","c17"},4},
    {"generation","Generation",{"high-greedy","high-sampled","xhigh-greedy","xhigh-sampled"},4}
};
string duration(i64 ms){
    auto sec=(ms+500)/1000,h=sec/3600,m=sec/60%60,s=sec%60;
    auto two=[](auto n){return (n<10?"0":"")+to_string(n);};
    return h?to_string(h)+"h "+two(m)+"m "+two(s)+"s":to_string(m)+"m "+two(s)+"s";
}
i64 midpoint(const Json& rows,string_view key){
    vector<i64> values;
    for(const auto& r:rows)values.push_back(integer(r,key));
    std::sort(values.begin(),values.end());
    require(!values.empty(),"empty-time-sample");
    return (values[values.size()/2]+values[(values.size()-1)/2]+1)/2;
}
string id(const Json& r){return text(r,"task")+"/"+text(r,"round");}
void validate_row(const Json& r,bool drafts){
    auto ok=boolean(r,"complete"),claimed=boolean(r,"claimed");
    auto k=integer(r,"cases"),p=integer(r,"passed");
    require(k>0&&p<=k&&(!ok||(claimed&&p==k)),"invalid-outcome");
    auto calls=integer(r,"calls");
    require(calls>0&&integer(r,"missingCounts")<=calls&&integer(r,"refused")<=calls,"invalid-meter");
    require(integer(r,"modelMs")<=integer(r,"activeMs")&&integer(r,"activeMs")<=integer(r,"elapsedMs"),"invalid-time");
    require(integer(r,"delegates")==0,"unexpected-delegation");
    if(drafts){
        require(ok==(claimed&&k==p),"wrong-candidate-outcome");
        require(integer(r,"assessmentMs")<=integer(r,"activeMs")&&integer(r,"authorshipCalls")<=calls,"invalid-authoring-cost");
        require(boolean(r,"hasWork")||(!claimed&&p==0&&integer(r,"authored")==0),"missing-implementation");
    }else{
        auto local=boolean(r,"openPassed"),review=boolean(r,"reviewPassed");
        require(!ok||(local&&review&&!boolean(r,"stalled")),"incomplete-accepted-run");
    }
    if(r.contains("requested")){
        i64 n=0;
        for(auto& [key,v]:r.at("requested").items()){
            require(key=="off"||key=="high"||key=="xhigh"||key=="low","unknown-effort");
            auto value=integer(r.at("requested"),key);
            require(value<=calls,"invalid-effort-total");
            n+=value;
        }
        require(n==calls,"missing-request");
    }
}
void verify_order(const TrialGroup& group,const Json& subset,const Json& design){
    require(integer(design,"parallelism")==1,"wrong-parallelism");
    size_t cursor=0;
    for(auto& rd:design.at("rounds")){
        string round=rd.get<string>();
        for(auto& task:design.at("projects")){
            auto order=task.at("order").get<vector<string>>();
            if(round=="repeat"&&boolean(design,"reverseForRepeat"))std::reverse(order.begin(),order.end());
            auto expected=group.settings;
            auto actual=order;
            std::sort(expected.begin(),expected.end());
            std::sort(actual.begin(),actual.end());
            require(actual==expected,"incorrect-arm-order");
            for(auto& arm:order){
                const auto& r=subset.at(cursor++);
                require(text(r,"task")==text(task,"task")&&text(r,"round")==round&&text(r,"setting")==arm,"out-of-order-run");
                require(text(r,"build")==(group.key=="guidance"?arm:design.at("builds").at(0).get<string>()),"wrong-build");
            }
        }
    }
    require(cursor==subset.size(),"missing-design-row");
}
struct Checks {
    i64 shared=0,existing=0,extra=0,escaped=0,alternatives=0,admitted=0;
    void read(const Json& data,const Json& rows){
        std::set<string> tasks;
        for(auto& task:data){
            const auto code=text(task,"task");
            require(tasks.insert(code).second,"duplicate-control");
            auto n=integer(task,"mutants"),v=integer(task,"valid");
            require(n>0&&v>0&&n<=1000,"invalid-control-count");
            auto detect=[&](const string& mode){
                vector<int> flags(size_t(n),0);
                auto& entry=task.at("arms").at(mode);
                const auto group=select_rows(rows,"setting",mode);
                const auto& attempt=one(group,"task",code);
                require(entry.is_null()!=boolean(attempt,"hasWork"),"inconsistent-suite");
                if(entry.is_null())return flags;
                auto width=integer(attempt,"authored");
                require(width>0&&width<5000,"invalid-rule-count");
                vector<int> valid(size_t(width),1);
                const auto& good=entry.at("positive");
                const auto& bad=entry.at("negative");
                require(good.size()==size_t(v)&&bad.size()==size_t(n),"wrong-control-shape");
                for(auto& alternative:good){
                    require(alternative.size()==valid.size(),"missing-positive-check");
                    bool pass=true;
                    for(size_t j=0;j<valid.size();++j){
                        auto x=alternative.at(j).get<int>();
                        require(x==0||x==1,"invalid-positive");
                        valid[j]&=x;
                        pass=pass&&x;
                    }
                    if(mode=="brief"){++alternatives;admitted+=pass;}
                }
                for(size_t j=0;j<flags.size();++j){
                    require(bad.at(j).size()==valid.size(),"missing-negative-check");
                    for(size_t q=0;q<valid.size();++q){
                        auto x=bad.at(j).at(q).get<int>();
                        require(x==0||x==1,"invalid-negative");
                        if(valid[q]&&!x)flags[j]=1;
                    }
                }
                return flags;
            };
            auto a=detect("project"),b=detect("brief");
            for(size_t j=0;j<a.size();++j){
                if(a[j]&&b[j])++shared;
                else if(a[j])++existing;
                else if(b[j])++extra;
                else ++escaped;
            }
        }
        require(tasks.size()==6&&shared+existing+extra+escaped==27,"missing-control-projects");
    }
};
struct Gates {
    vector<string> names{"open","review","claim","freeze"};
    vector<string> labels{"Open tests","Review","First claim","Final files"};
    vector<int> pass{0,0,0,0};
    vector<i64> cost{0,0,0,0};
    Json timeline;
    string table_body;
    i64 count=0;
    void read(const Json& data,const Json& rows){
        auto& versions=data.at("versions");
        auto& milestones=data.at("milestones");
        require(versions.size()==rows.size()&&milestones.size()==rows.size()&&rows.size()==8,"wrong-review-sample");
        std::map<string,std::pair<i64,bool>> seen;
        size_t i=0;
        for(auto& row:rows){
            auto& history=versions.at(i);
            auto& mark=milestones.at(i++);
            for(auto& key:{"arm","task"}){
                auto k=string(key)=="arm"?"setting":"task";
                require(text(row,k)==text(history,key)&&text(history,key)==text(mark,key),"wrong-review-task");
            }
            auto& edits=history.at("edits");
            require(edits.size()==size_t(integer(row,"edits"))&&!edits.empty(),"missing-edit");
            require(history.at("inquiries").size()==size_t(integer(row,"queries")),"missing-review-check");
            require(boolean(row,"used")==!history.at("inquiries").empty()&&(!flag(row,"used")||boolean(row,"eligible")),"wrong-tool-use");
            i64 prior=0;
            string sequence;
            for(auto& edit:edits){
                auto n=integer(edit,"independentPassed");
                require(n<=integer(row,"cases")&&integer(edit,"call")>prior&&integer(edit,"call")<=integer(row,"calls"),"invalid-edit-score");
                prior=integer(edit,"call");
                auto identity=text(row,"task")+"-"+to_string(integer(edit,"revision"));
                auto score=std::make_pair(n,boolean(edit,"open"));
                require(seen.emplace(identity,score).first->second==score,"inconsistent-audit");
                if(!sequence.empty())sequence+=" → ";
                sequence+=ratio(n,num(row,"cases"));
                ++count;
            }
            if(text(row,"task")=="carousel"&&text(row,"setting")=="verify"){
                timeline=edits;
                require(timeline.size()==5&&num(edits.front(),"revision")==num(edits.back(),"revision")&&sum(edits,"open")==5,"unexpected-carousel-history");
            }
            require(integer(edits.back(),"independentPassed")==integer(row,"passed"),"final-audit-changed");
            table_body+=table({titlecase(text(row,"task")),text(row,"setting"),number(integer(row,"queries")),sequence,number(integer(row,"calls")),duration(integer(row,"activeMs"))});
            i64 last=0;
            for(size_t j=0;j<names.size();++j){
                auto& signal=mark.at("first").at(names[j]);
                auto index=integer(signal,"edit");
                require(index>=1&&index<=i64(edits.size()),"missing-observed-edit");
                auto& used=edits.at(size_t(index-1));
                auto ms=integer(signal,"activeMs");
                require(ms>=last&&ms>=integer(used,"activeMs")&&ms<=integer(row,"activeMs"),"out-of-order-gate");
                require(integer(signal,"call")>=integer(used,"call")&&integer(signal,"call")<=integer(row,"calls"),"out-of-order-call");
                if(j==3)require(ms==integer(row,"activeMs")&&index==i64(edits.size()),"wrong-freeze");
                else {
                    bool found=false;
                    for(const auto& step:mark.at("changes")){
                        bool applicable=j==0?boolean(step,"open"):j==1?(boolean(step,"open")&&boolean(step,"approved")):boolean(step,"claim");
                        if(!applicable)continue;
                        for(auto key:{"call","edit","activeMs"})require(integer(step,key)==integer(signal,key),"not-first-gate");
                        found=true;
                        break;
                    }
                    require(found,"missing-review-signal");
                }
                last=ms;
                pass[j]+=integer(used,"independentPassed")==num(row,"cases");
                cost[j]+=ms;
            }
        }
        require(count==16&&pass==vector<int>{6,7,7,8}&&timeline.size()==5,"incorrect-gate-summary");
    }
    string chart()const{
        Plate p(790,"Eight C8 attempts. Six first green versions, seven first approved versions and all eight final versions passed every independent case.",ink,paper);
        p.box(0,0,1200,152,paper);
        p.cap(52,47,"02   /   AUTONOMY     +     REVIEW STUDY",blue);
        p.label(51,112,54,"When is the work ready?",ink,900);
        p.box(910,0,290,152,blue);
        p.box(1080,0,120,152,"url(#dots)");
        p.label(948,72,48,"8",paper,900);
        p.cap(950,112,"ATTEMPTS",paper);
        p.chevrons(1093,93,3,red);
        p.cap(52,201,"FIRST VISIBLE SIGNAL",ice);
        p.cap(405,201,"VERSIONS PASSING ALL INDEPENDENT CASES",ice);
        for(size_t j=0;j<names.size();++j){
            int y=247+int(j)*61;
            p.label(52,y+13,29,labels[j],paper,700);
            for(int k=0;k<8;++k)p.box(405+72*k,y-14,58,31,k<pass[j]?ice:"#3c4a71");
            p.label(1146,y+14,31,fraction(pass[j],8),paper,700,"end");
        }
        p.line(52,482,1147,482,"#465376",2);
        p.cap(52,526,"CAROUSEL   /   FIVE EDITS",ice);
        p.cap(1146,526,"OPEN TESTS PASSED ON EVERY EDIT",paper,"end");
        for(size_t i=0;i<timeline.size();++i){
            auto& e=timeline.at(i);
            auto n=integer(e,"independentPassed");
            int x=52+226*int(i);
            p.box(x,558,186,95,n==3?blue:red);
            p.label(x+93,619,41,fraction(n,3),n==3?paper:ink,900,"middle");
            p.cap(x+93,687,"CALL "+number(integer(e,"call")),ice,"middle");
            if(i<4)p.chevrons(x+200,616,1,paper);
        }
        p.box(0,722,1200,68,paper);
        p.label(52,766,24,"The first and last edits were identical. The reviewer first approved edit two.",ink,600);
        return p.finish();
    }
};
} // namespace
void Report::autonomy(const Json& data){
    auto& groups=data.at("groups");
    const auto& all=data.at("runs");
    require(integer(data,"format")==1&&groups.is_array()&&(groups.size()==6||groups.size()==8),"unexpected-cohorts");
    require(all.size()==(groups.size()==6?76:100),"unexpected-autonomy-sample");
    string scores=table({"Group","Setting","Complete","Cases only","Cases passed","Active median","Elapsed median"})+
        "|---|---|---:|---:|---:|---:|---:|\n";
    string costs=table({"Group","Setting","Total active","Model time","Calls","Output tokens","Missing counts","Lost requests","Rejected actions"})+
        "|---|---|---:|---:|---:|---:|---:|---:|---:|\n";
    string pairs=table({"Group","Comparison","Gains","Losses","Both","Neither","Faster on common successes"})+
        "|---|---|---:|---:|---:|---:|---:|\n";
    for(size_t i=0;i<groups.size();++i){
        auto& study=cohorts.at(i);
        require(groups.at(i)==study.key,"cohort-order");
        auto subset=select_rows(all,"group",study.key);
        require(subset.size()==size_t(study.count)*study.settings.size(),"incomplete-cohort");
        if(i>=3)verify_order(study,subset,data.at("calibration").at(study.key));
        std::map<string,i64> sample;
        std::map<string,Json> sets;
        for(auto& setting:study.settings){
            auto& rows=sets[setting];
            rows=select_rows(subset,"setting",setting);
            require(rows.size()==size_t(study.count),"missing-paired-arm");
            std::map<string,i64> projects;
            i64 only=0;
            for(auto& r:rows){
                validate_row(r,study.key=="drafts");
                require(projects.emplace(id(r),integer(r,"cases")).second,"repeated-attempt");
                only+=!flag(r,"complete")&&num(r,"passed")==num(r,"cases");
            }
            if(sample.empty())sample=projects;
            require(projects==sample,"unmatched-projects");
            scores+=table({study.title,setting,ratio(sum(rows,"complete"),rows.size()),number(only),ratio(sum(rows,"passed"),sum(rows,"cases")),
                           duration(midpoint(rows,"activeMs")),duration(midpoint(rows,"elapsedMs"))});
            costs+=table({study.title,setting,duration(sum(rows,"activeMs")),duration(sum(rows,"modelMs")),number(sum(rows,"calls")),
                          number(sum(rows,"reportedOutput")),number(sum(rows,"missingCounts")),number(sum(rows,"lost")),number(sum(rows,"refused"))});
        }
        for(size_t a=0;a<study.settings.size();++a)for(size_t b=a+1;b<study.settings.size();++b){
            if(study.key=="generation"&&((a==0&&b==3)||(a==1&&b==2)))continue;
            const auto& left=sets.at(study.settings[a]);
            const auto& right=sets.at(study.settings[b]);
            int gain=0,loss=0,both=0,neither=0,faster=0;
            for(auto& x:left)for(auto& y:right)if(id(x)==id(y)){
                bool l=flag(x,"complete"),r=flag(y,"complete");
                if(l&&r){++both;faster+=num(y,"activeMs")<num(x,"activeMs");}
                else if(r)++gain;
                else if(l)++loss;
                else ++neither;
            }
            require(gain+loss+both+neither==study.count&&gain+both==sum(right,"complete")&&loss+both==sum(left,"complete"),"wrong-pair-count");
            pairs+=table({study.title,study.settings[a]+" → "+study.settings[b],number(gain),number(loss),number(both),number(neither),both?ratio(faster,both):"—"});
        }
    }
    const auto reviews=select_rows(all,"group","reviews");
    const auto transfer=select_rows(all,"group","transfer");
    const auto drafts=select_rows(all,"group","drafts");
    auto control=select_rows(transfer,"setting","standard"),assured=select_rows(transfer,"setting","assured");
    require(sum(control,"complete")==11&&sum(assured,"complete")==12&&sum(control,"cases")==132&&
            sum(control,"passed")==132&&sum(assured,"passed")==132,"repeatability-control");
    const auto brief=select_rows(drafts,"setting","brief"),project=select_rows(drafts,"setting","project");
    Checks defects;
    defects.read(data.at("testControls"),drafts);
    require(sum(brief,"complete")==4&&sum(project,"complete")==6&&defects.shared==5&&defects.extra==12&&defects.existing==3&&
            defects.escaped==7&&defects.admitted==5&&defects.alternatives==5,"unexpected-check-controls");
    Gates observed;
    observed.read(data,reviews);
    require(sum(reviews,"used")==2&&sum(reviews,"queries")==3&&sum(reviews,"eligible")==4&&sum(reviews,"complete")==8,"wrong-review-control");
    save("art/autonomy.svg",observed.chart());
    const auto size=number(i64(all.size()));
    const auto count=number(i64(groups.size()));
    string intro="**"+size+" attempts in "+count+" separate studies.** We tested the same local Qwen4 35B A3B on synthetic coding and data tasks. "
        "These results apply to the research builds tested. The controller shipped here differs from some of those builds.\n\n";
    string doc="# Can the agent finish without help?\n\n[Home](../README.md) · [Attempt data](autonomy.json) · [Report source](autonomy.cpp) · [Original protocol](../docs/method.md)\n\n"+intro+
        "Start with a small implementation and a reproducible check. Preserve the last working files before acting on criticism. "
        "A useful review gives a new example that separates a proposed repair from the saved version. Recheck the exact files before delivery.\n\n"
        "## What would an early stop have delivered?\n\n"
        "![Independent results at four visible milestones, and all five changes to Carousel](../art/autonomy.svg)\n\n"
        "The C8 trial paired four projects. Both modes required review and coverage evidence. The verify reviewer could additionally run examples or read-only queries. "
        "It exercised that permission three times on two projects. Both modes delivered all four projects and passed 53/53 independent cases. "
        "The two arms first produced identical files on each project. We evaluated all 16 saved edits after the attempts finished.\n\n"
        "| First visible milestone | Versions passing every case | Cumulative active time across eight attempts |\n|---|---:|---:|\n";
    for(size_t i=0;i<observed.names.size();++i)doc+=table({observed.labels[i],ratio(observed.pass[i],8),duration(observed.cost[i])});
    doc+="\nOn Carousel all five edits in verify passed local checks. The first review approval and submission referred to edit two. "
         "It passed only one of three independent cases. The final files matched edit one. "
         "On Shuttle both modes first passed open tests at 5/22. Both reached 22/22 after another repair. "
         "Earlier scores were unavailable during inference. Changing the stopping policy would need a separate trial.\n\n"
         "| Project | Setting | Reviewer tool calls | Independent cases at each edit | Calls | Active time |\n|---|---|---:|---|---:|---:|\n"+observed.table_body+
         "\n## What to compare\n\n"
         "- **Short and large projects.** Legacy is the earlier controller. Solo and team enable guidance and calculation tools. Team allowed delegation. No run here used a delegate. Only the team-enabled Meridian attempt passed the independent audit. This data task cannot establish an effect on coding.\n"
         "- **Authored checks.** Project supplied open tests. Brief required the model to write checks before implementation. The endpoint is an offered candidate passing every independent case. Model-written tests alone cannot authorize delivery.\n"
         "- **Repeatability, C3.** Six projects, two clean rounds and reversed order in round two. Standard completed 11/12, assured 12/12. Both passed 132/132 cases. One Cirrus repeat stopped in review. Assured adds recovery and explicit coverage checks.\n"
         "- **Paired observations, C11.** Compare an assured baseline with a requirement to predict related outputs. Both settings have review tools.\n"
         "- **Review tools, C8.** Compare reason and verify with the same project files and acceptance rules.\n";
    if(groups.size()==8)doc+="- **SQL feedback, C16 and C17.** Both settings use the same tool policy. C17 adds a masked excerpt and a location for eligible rejected queries. All four projects count even when the feedback is unused.\n"
        "- **Generation, C15.** Compare two effort levels and two sampling recipes on the same four projects. These are client requests. The logs do not establish which options the inference server implemented.\n";
    doc+="\n## Completion by setting\n\n"
         "Compare within a group. Tasks, controllers and acceptance rules differ between groups, and projects can recur. "
         "Complete means an accepted delivery except in Authored checks. Cases only counts attempts that passed every case without completing. "
         "The next column counts individual cases. A small project and a large one each count once per scheduled attempt.\n\n"+scores+
         "\n## Changes on matched attempts\n\nEach arrow leads from the reference to the alternative. The last column counts how often the alternative took less active time among common successes. "
         "All stops and missing submissions count as unsuccessful. Repeated attempts on a project are dependent.\n\n"+pairs+
         "\n## How much work was recorded?\n\nActive time includes saved model calls and harness checks. Elapsed time in the first table spans the first recorded state through frozen files, including interruptions. "
         "Neither includes waiting before the first state or independent grading after freeze. Missing counts refer to saved calls without output counts. "
         "Lost requests never produced a durable response, so the active budget omits an unknown cost. Rejected actions include malformed or unsupported operations.\n\n"+costs+
         "\n## Does writing tests help?\n\nThe project setting offered six correct candidates. Brief offered four. Two projects stopped before implementation. "
         "Writing the tests took "+duration(sum(brief,"assessmentMs"))+" across "+number(sum(brief,"authorshipCalls"))+" calls, or "+
         fixed(100.0*double(sum(brief,"assessmentMs"))/double(sum(brief,"activeMs")),1)+"% of active time in brief. "
         "Every supplied correct variant for a completed authored suite passed (5/5). Three others had no authored suite available.\n\n"
         "We tested the same 27 seeded defects in both modes. A detection requires a rule passing every known correct alternative on that project. "
         "Both suites caught "+number(defects.shared)+", supplied tests alone caught "+number(defects.existing)+", authored tests alone caught "+number(defects.extra)+
         " and both missed "+number(defects.escaped)+". Missing suites contribute zero detections. Coverage over planted defects is distinct from task completion.\n\n"
         "## Reproducibility\n\nBuild the native report target and run the check from the repository root.\n\n"
         "\x60\x60\x60sh\ncmake --build build --target measurements\nbuild/measurements --check\n\x60\x60\x60\n\n"
         "The report validates matched arms, time counters, paired changes, edit milestones and control outcomes from aggregate records. "
         "Raw model responses, private task inputs and live inference services are excluded. There is no matched Opus run on these tasks.";
    save("bench/AUTONOMY.md",doc);
    front+="### How often can Qwen4 finish on its own?\n\n"+intro+
         "Each arrow compares two settings on the same tasks. Some projects recur, and each study has its own acceptance rules.\n\n"
         "| Workload | Result | What changed |\n|---|---|---|\n";
    auto arm=[&](const string& g,const string& name){
        return select_rows(select_rows(all,"group",g),"setting",name);
    };
    auto tally=[](const Json& runs){return ratio(sum(runs,"complete"),i64(runs.size()));};
    auto vs=[&](string g,string left,string right){
        return tally(arm(g,left))+" → "+tally(arm(g,right));
    };
    front+=table({"Short tasks",vs("short","legacy","solo"),"From the earlier controller to solo mode, median time rose from "+
                  number((midpoint(arm("short","legacy"),"activeMs")+500)/1000)+"s"+" to "+number((midpoint(arm("short","solo"),"activeMs")+500)/1000)+"s"+"."});
    front+=table({"Large data tasks",vs("large","solo","team"),"Solo missed Meridian. Team mode finished it in "+
                  duration(integer(one(arm("large","team"),"task","meridian"),"activeMs"))+". It used SQL and no delegates."});
    front+=table({"Six projects, two rounds",vs("transfer","standard","assured"),"Extra recovery and coverage checks raised median time from "+
                  duration(midpoint(control,"activeMs"))+" to "+duration(midpoint(assured,"activeMs"))+"."});
    front+=table({"Test design",vs("drafts","project","brief"),"Switching from supplied tests to model-written tests yielded two fewer correct candidates."});
    front+=table({"Related inputs",vs("relations","assured","relations"),"Requiring paired predictions cost two deliveries."});
    front+=table({"Review",vs("reviews","reason","verify"),"Giving the reviewer tools left delivery unchanged."});
    if(groups.size()==8){
        front+=table({"SQL feedback",vs("guidance","c16","c17"),"Compare the original and revised feedback on rejected queries."});
        front+=table({"Generation settings","4 × 4","Four projects with two reasoning levels and two sampling policies. [Results by setting](bench/AUTONOMY.md#completion-by-setting)"});
    }
    front+="\n**A passing test can hide a regression.** In eight attempts, six versions passed all independent checks when local tests first turned green. "
         "At first review approval, seven passed. At delivery, all eight passed. On Carousel, the reviewer approved a change that broke two of three cases.\n\n"
         "![Six of eight first green versions and all eight final versions passed independent checks. Carousel fell from three passes to one and then zero before recovering.](art/autonomy.svg)\n\n"
         "[Matched outcomes and costs](bench/AUTONOMY.md#completion-by-setting) · [Every saved edit in the review study](bench/AUTONOMY.md#what-would-an-early-stop-have-delivered) · [Attempt data](bench/autonomy.json)\n\n";
}
} // namespace report
