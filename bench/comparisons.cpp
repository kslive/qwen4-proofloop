// Keep the local matched studies separate from the independent FP8 benchmark.
#include "report.hpp"
#include <algorithm>
#include <array>
#include <set>

namespace report {
namespace {
string clock_mmss(i64 ms) {
    auto s=(ms+500)/1000;
    return to_string(s/60)+":"+(s%60<10?"0":"")+to_string(s%60);
}
string percentage(i64 n,i64 total){
    require(total>0&&n>=0&&n<=total,"bad-proportion");
    return fixed(100.0*n/total,1)+"%";
}
struct Result {
    i64 tasks,done,checks,first,passed,median;
    explicit Result(const Json& rows)
        :tasks(i64(rows.size())),done(sum(rows,"accepted")),checks(sum(rows,"total")),first(0),passed(sum(rows,"pass")),median(0){
        require(tasks>0,"empty-sample");
        vector<i64> times;
        for(auto& row:rows) {
            first+=integer(row.at("first"),"pass");
            times.push_back(integer(row,"ms"));
        }
        std::sort(times.begin(),times.end());
        median=(times.at((tasks-1)/2)+times.at(tasks/2)+1)/2;
    }
    string summary(const string& family,const string& name)const{
        return table({family,name,ratio(done,tasks),ratio(first,checks),ratio(passed,checks),clock_mmss(median)});
    }
};
string race(const Result& a,const Result& b){
    Plate p(662,"12 matched coding projects. Both modes delivered nine projects. Proofloop passed 44 additional final checks.",paper,ink);
    p.cap(52,54,"01   /   MATCHED CODE TASKS",blue,"start",20);
    p.chevrons(1088,56,3,red);
    p.label(51,123,54,"More checks passed. Same delivery rate.",ink,900);
    p.box(52,162,28,21,blue);
    p.label(94,182,27,"Control",ink);
    p.box(272,162,28,21,red);
    p.label(314,182,27,"Proofloop",ink);
    p.cap(1148,181,"FIRST ATTEMPT   /   12 PROJECTS",blue,"end",18);
    p.line(52,211,1148,211,ink,2);
    auto row=[&](int y,const string& title,i64 x,i64 z,i64 total){
        p.label(52,y+10,30,title,ink);
        for(int i=0;i<2;++i){
            auto n=i?z:x;
            int k=y+i*39-33;
            p.box(370,k,526,27,"#ddcebc");
            p.box(370,k,int(526*n/total),27,i?red:blue);
            if(total==12)for(int j=1;j<12;++j)p.box(369+526*j/12,k,3,27,paper);
            p.label(1148,k+24,29,fraction(n,total),ink,700,"end",true);
        }
    };
    row(276,"First edit checks",a.first,b.first,a.checks);
    row(378,"Final checks",a.passed,b.passed,a.checks);
    row(480,"Projects delivered",a.done,b.done,a.tasks);
    p.box(0,550,1200,112,ink);
    p.cap(52,598,"MEDIAN ACTIVE TIME",ice,"start",20);
    p.label(52,631,22,"Minutes and seconds",paper,400);
    p.label(470,622,45,clock_mmss(a.median),paper,900,"end");
    p.label(491,620,26,"control",ice,500);
    p.label(820,622,45,clock_mmss(b.median),paper,900,"end");
    p.label(840,620,26,"Proofloop",ice,500);
    p.label(1148,622,45,fixed(double(b.median)/a.median)+"×",paper,900,"end");
    return p.finish();
}
struct Cell {
    string id;
    i64 n=0,wins=0,all=0,time=0;
    Cell()=default;
    Cell(const Json& x,i64 tasks):id(text(x,"harness")),n(integer(x,"scored")),wins(integer(x,"passed")),time(integer(x,"agentMs")){
        require(word(id)&&n==tasks*3&&time>0,"invalid-board-cell");
        auto& counts=x.at("successesPerTask");
        require(counts.is_array()&&counts.size()==4,"wrong-histogram");
        i64 total=0,passed=0;
        for(int i=0;i<4;i++){
            require(counts.at(i).is_number_integer(),"bad-histogram-count");
            auto num=counts.at(i).get<i64>();
            require(num>=0&&num<=tasks,"bad-histogram-count");
            total+=num;passed+=i*num;
        }
        require(total==tasks&&passed==wins,"score-histogram-disagreement");
        all=counts.at(3).get<i64>();
    }
    string rate()const{return percentage(wins,n);}
    string minutes()const{return fixed(double(time)/(60000*n),1);}
    string always()const{return percentage(all,n/3);}
};
struct Board {
    using Pair=std::array<Cell,2>;
    std::map<string,Pair> rows;
    i64 scored=0,excluded=0;
    explicit Board(const Json& raw){
        require(integer(raw,"format")==1&&text(raw,"model")=="Qwen/Qwen4-35B-A3B-FP8"&&
            text(raw,"effort")=="high"&&text(raw,"release")=="0.1.25"&&
            text(raw,"snapshot")=="20261229T073602Z","wrong-release");
        for(const auto& x:raw.at("cells")){
            auto b=text(x,"benchmark");
            require(b=="deep-swe"||b=="terminal-bench-2.1","unknown-suite");
            int j=b=="deep-swe"?0:1;
            Cell entry(x,j?87:108);
            auto& target=rows[entry.id][j];
            require(target.n==0,"duplicate-board-entry");
            target=entry;
            excluded+=integer(x,"excluded");
            scored+=entry.n;
        }
        require(rows.size()==29&&!rows.contains("proofloop")&&scored==16965&&excluded==96,"unexpected-fp8-sample");
        for(const auto& [key,v]:rows)require(v[0].n&&v[1].n,"incomplete-benchmark-pair");
    }
    string chart()const{
        Plate p(742,"Independent Harness Hub results for Qwen4 FP8 high. Seven of 29 harnesses. Proofloop was not evaluated.",ink,paper);
        p.cap(52,54,"03   /   EXTERNAL BENCHMARKS",ice,"start",20);
        p.cap(1148,54,"QWEN4   /   FP8   /   HIGH",ice,"end",20);
        p.label(51,126,56,"Same model, different leaders",paper,900);
        p.label(52,173,27,"Seven of 29 harnesses. Proofloop has no score on this board.",ice,400);
        p.box(52,213,27,23,red);
        p.label(93,235,28,"DeepSWE 1.1",paper);
        p.box(380,213,27,23,ice);
        p.label(421,235,28,"Terminal-Bench 2.1",paper);
        p.cap(1148,233,"PASS RATE    /    0–100%",ice,"end",18);
        p.line(52,266,1148,266,"#566785");
        const vector<std::pair<string,string>> sample={{"claude-code","Claude Code"},{"codex","Codex"},{"deepseek-harness","DeepSeek Harness"},
            {"mini-swe-agent","mini-swe-agent"},{"oh-my-pi","oh-my-pi"},{"openhands-sdk","OpenHands SDK"},{"qwen-code","Qwen Code"}};
        int y=305;
        for(auto& [key,title]:sample){
            auto& v=rows.at(key);
            p.label(52,y+10,27,title,paper);
            for(int j=0;j<2;j++){
                auto color=j?ice:red;
                int cy=y-19+23*j;
                p.box(349,cy,515,15,"#34405d");
                p.box(349,cy,int(515*v[j].wins/v[j].n),15,color);
                p.label(1004+144*j,y+10,30,v[j].rate(),j?ice:"#ff926e",700,"end",true);
            }
            y+=55;
        }
        p.box(0,685,1200,57,paper);
        p.cap(52,720,"HARNESS HUB    /    29 DEC 2026    /    THREE ATTEMPTS PER TASK",ink,"start",19);
        return p.finish();
    }
    string details()const{
        string s="## Public harness results\n\n"
            "**Proofloop has no entry in this release.** Harness Hub measured Qwen4 35B A3B FP8 at high reasoning effort on hosted endpoints. "
            "Our fixed study used local Q4 weights and different tasks. An improvement over the local control cannot establish a lead over these systems.\n\n"
            "![Seven harnesses on two public benchmarks](../art/harnesses.svg)\n\n"
            "Each harness faced 108 DeepSWE 1.1 tasks and 87 Terminal-Bench 2.1 tasks with three scored attempts per task. "
            "The table covers all "+number(rows.size())+" harnesses and "+number(scored)+" scored attempts. The source excluded "+number(excluded)+" infrastructure failures. "
            "Pass is the share of successful attempts. All three is the share of tasks solved on every attempt. Minutes are mean agent times per attempt on the benchmark infrastructure.\n\n"
            "| Harness ID | DeepSWE pass | All three | Min | TB 2.1 pass | All three | Min |\n|---|---:|---:|---:|---:|---:|---:|\n";
        for(const auto& [name,v]:rows)s+=table({name,v[0].rate(),v[0].always(),v[0].minutes(),v[1].rate(),v[1].always(),v[1].minutes()});
        s+="\n**What changes with the workload?** For Qwen4 in Claude Code versus mini-swe-agent, the DeepSWE gap was "+
            fixed(100.0*(rows.at("claude-code")[0].wins-rows.at("mini-swe-agent")[0].wins)/324)+
            " percentage points. On Terminal-Bench 2.1 the gap was "+
            fixed(100.0*(rows.at("claude-code")[1].wins-rows.at("mini-swe-agent")[1].wins)/261)+
            " points. Small differences in observed scores can arise from sampling. The table gives no evidence that one controller always wins.\n\n"
            "## How to compare Proofloop fairly\n\n"
            "Use the same pinned model, serving settings, tasks, clean workspaces and independent grader. Match time limits, retry policy and tool permissions. "
            "Randomize launch order and report every scheduled attempt, including timeouts and missing submissions. "
            "Publish paired wins and losses by task, repeated success, wall time and token cost. A comparison with Opus would also change the model.\n\n"
            "[Release and counting rules](../docs/research.md#harness-hub-snapshot) · [Aggregated counts](harnesses.json) · [Report source](comparisons.cpp)";
        return s;
    }
};
} // namespace
void Report::comparisons(const Json& baseline,const Json& trials){
    // Retain every historical chart while keeping the front page concise.
    for(size_t pos=0;(pos=front.find("](",pos))!=string::npos;pos+=5)front.insert(pos+2,"../");
    save("bench/STUDIES.md","# Earlier studies\n\n[Home](../README.md) · [Autonomy](AUTONOMY.md) · [Comparisons](COMPARISONS.md)\n\n"
         "These reports describe earlier builds. The original paired study enrolled 20 projects and scored 12. "
         "The remaining eight have no score under that protocol.\n\n"+front);
    front.clear();
    Json attempts=arr();
    for(auto& g:baseline.at("series"))if(text(g,"label").starts_with("main-"))
        for(auto& r:g.at("rows"))attempts.push_back(r);
    const auto left=select_rows(attempts,"arm","control"),right=select_rows(attempts,"arm","full");
    Result a(left),b(right);
    require(a.tasks==b.tasks&&a.tasks==12&&a.done==9&&b.done==9&&a.checks==352&&b.checks==352
        &&a.first==211&&b.first==303&&a.passed==284&&b.passed==328,"fixed-pairs-changed");
    require(num(one(right,"id","panorama"),"pass")-num(one(left,"id","panorama"),"pass")==36
        &&num(one(right,"id","harbor"),"pass")-num(one(left,"id","harbor"),"pass")==8,"wrong-check-gains");
    save("art/matched.svg",race(a,b));
    int firstBetter=0,firstWorse=0,finalBetter=0,finalWorse=0,faster=0,slower=0,gained=0,lost=0;
    i64 overrun=0;
    double low=100,high=-100;
    for(const auto& x:left){
        auto key=text(x,"id");
        auto& y=one(right,"id",key);
        auto init=num(y.at("first"),"pass")-num(x.at("first"),"pass");
        auto last=num(y,"pass")-num(x,"pass");
        firstBetter+=init>0; firstWorse+=init<0;
        finalBetter+=last>0; finalWorse+=last<0;
        faster+=num(y,"ms")<num(x,"ms");
        slower+=num(y,"ms")>num(x,"ms");
        gained+=flag(y,"accepted")&&!flag(x,"accepted");
        lost+=!flag(y,"accepted")&&flag(x,"accepted");
        double points=100.0*(b.passed-a.passed-last)/(a.checks-num(x,"total"));
        low=std::min(low,points); high=std::max(high,points);
        if(key=="atlas"||key=="lantern")overrun+=num(y,"ms")-num(x,"ms");
    }
    const auto extra=sum(right,"ms")-sum(left,"ms");
    require(firstBetter==5&&firstWorse==1&&finalBetter==2&&finalWorse==0&&faster==3&&
            extra>0&&overrun>0&&overrun<extra&&slower==9&&gained==1&&lost==1,"wrong-project-contrast");
    string doc="# What does the harness change?\n\n"
        "[Home](../README.md) · [Local protocol](../docs/method.md) · [Autonomy](AUTONOMY.md) · [Public results](#public-harness-results)\n\n"
        "## Matched local projects\n\n"
        "The same local Qwen4 35B A3B model ran in two modes. Both could read files, edit and test across turns. "
        "Proofloop added a plan, automatic checks, a separate review and repair after an early submission. "
        "This study predates the native port. The 12 scored projects span four stacks. Eight reserved projects have no score in this study.\n\n"
        "![First and final checks, delivery and active time for both modes](../art/matched.svg)\n\n"
        "| Stack | Mode | Delivered | First edit checks | Final checks | Median active time |\n|---|---|---:|---:|---:|---:|\n";
    for(auto& [key,title]:vector<std::pair<string,string>>{{"swift","Swift"},{"kt","Kotlin"},{"rn","React Native"},{"js","JavaScript"}}){
        Result x(select_rows(left,"stack",key)),y(select_rows(right,"stack",key));
        require(x.tasks==3&&y.tasks==3&&x.checks==y.checks,"bad-stack-pairs");
        doc+=x.summary(title,"Control")+y.summary(title,"Proofloop");
    }
    doc+=a.summary("All","Control")+b.summary("All","Proofloop")+
        "\nTime is minutes and seconds per project, including failed attempts. It covers recorded model calls and local checks. "
        "The independent audit ran later. Checking each revision retrospectively kept hidden results away from the solver.\n\n"
        "### How many projects improved?\n\n"
        "Count each project once. Better and worse describe Proofloop relative to the control. A tie includes joint failures.\n\n"
        "| Outcome | Better | Tied | Worse |\n|---|---:|---:|---:|\n"+
        table({"First edit checks",number(firstBetter),number(a.tasks-firstBetter-firstWorse),number(firstWorse)})+
        table({"Final checks",number(finalBetter),number(a.tasks-finalBetter-finalWorse),number(finalWorse)})+
        table({"Full delivery",number(gained),number(a.tasks-gained-lost),number(lost)})+
        table({"Active time",number(faster),number(a.tasks-faster-slower),number(slower)})+
        "\nAcross 12 projects the full loop used an additional "+clock_mmss(extra)+" of active time in minutes and seconds. "
        "Atlas and Lantern accounted for "+percentage(overrun,extra)+" of that difference. Both failed delivery.\n\n"
        "### Where did the gains come from?\n\n"
        "The difference in final checks was **"+number(b.passed-a.passed)+" out of "+number(a.checks)+"**. "
        "Panorama accounted for 36 extra checks and Harbor for eight. All other projects tied on the final check count. "
        "Leaving out one project at a time moves the gap between "+fixed(low,1)+" and "+fixed(high,1)+" percentage points. "
        "That range measures sensitivity to the project mix. Checks within a project are correlated.\n\n"
        "| Project | Control | Proofloop | Why it mattered |\n|---|---|---|---|\n";
    for(auto& [key,reason]:vector<std::pair<string,string>>{
        {"panorama","Only Proofloop delivered this JavaScript project."},
        {"lantern","Only control delivered. Proofloop wrote an incorrect regression expectation."},
        {"harbor","The extra Kotlin cases still left 24 failures."},
        {"atlas","Both passed every functional case. Neither met the full delivery rules."}}){
        auto status=[&](const Json& list){auto& x=one(list,"id",key);
            return ratio(integer(x,"pass"),integer(x,"total"))+(flag(x,"accepted")?" delivered":" rejected");};
        doc+=table({link(key),status(left),status(right),reason});
    }
    doc+="\nBoth delivered the other eight. Proofloop gained one project and lost one. Three projects per stack are too few to establish a language advantage. "
         "A passing project must also meet the submission and regression requirements. "
         "[Every attempt](RESULTS.md) · [Timing](TIMING.md) · [Numeric records](results.json)\n\n";
    const auto source=read_file("bench/harnesses.json");
    require(sha(source)=="d85da0c32388016378a9687bc67cb43ba5118d0b869d82c48a4f93d4e4df52f8","external-release-changed");
    const Board board(Json::parse(source));
    save("art/harnesses.svg",board.chart());
    save("bench/COMPARISONS.md",doc+board.details());

    front+="### Twelve matched coding projects\n\n"
        "**Both modes delivered "+ratio(a.done,a.tasks)+" projects.** Both could edit and test across turns. Proofloop added planning, automatic checks, review and repair.\n\nThe first edit passed "+ratio(b.first,b.checks)+" hidden checks with Proofloop and "+
        ratio(a.first,a.checks)+" with the autonomous control. By the final edit the gap had narrowed to **"+
        percentage(b.passed,b.checks)+" vs "+percentage(a.passed,a.checks)+"**. Proofloop took "+
        fixed(double(b.median)/a.median)+"× as long at the median.\n\n"
        "![Both delivered 9 of 12. Proofloop passed 328 of 352 final checks in a median 7:23. Control passed 284 in 4:00.](art/matched.svg)\n\n"
        "All 44 extra checks came from two projects. Proofloop gained **Panorama** in JavaScript and lost **Lantern** in React Native to a faulty test expectation. "
        "Swift and Kotlin tied on delivery. Proofloop was faster on "+ratio(faster,a.tasks)+" projects. This study predates the C++ port.\n\n"
        "[Breakdown by language](bench/COMPARISONS.md) · [Project outcomes](bench/RESULTS.md) · [Timing](bench/TIMING.md) · [Protocol](docs/method.md)\n\n";
    autonomy(trials);
    front+="### How does it compare with other harnesses?\n\n"
        "**No public head-to-head score yet.** Harness Hub measured "+number(board.rows.size())+" other harnesses using Qwen4 FP8 at high reasoning effort. "
        "Our paired study used Q4_K_XL weights and different tasks. The highest pass rate went to DeepSeek Harness on DeepSWE 1.1 and Codex on Terminal-Bench 2.1.\n\n"
        "![Independent Harness Hub results for seven harnesses on DeepSWE 1.1 and Terminal-Bench 2.1. Proofloop is unscored.](art/harnesses.svg)\n\n"
        "[All "+number(board.rows.size())+" harnesses, time and repeatability](bench/COMPARISONS.md#public-harness-results) · "
        "[Source and scoring](docs/research.md#harness-hub-snapshot) · [Fair comparison protocol](bench/COMPARISONS.md#how-to-compare-proofloop-fairly)\n\n";
}
} // namespace report
