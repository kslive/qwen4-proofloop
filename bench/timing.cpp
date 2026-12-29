#include "report.hpp"
#include <algorithm>
namespace report {
namespace {
string clock_text(i64 ms){
    auto seconds=(ms+500)/1000;
    return std::to_string(seconds/60)+":"+(seconds%60<10?"0":"")+std::to_string(seconds%60);
}
i64 median(const Json& rows){
    require(!rows.empty(),"empty-timing-group");
    vector<i64> values;
    for(const auto& item:rows)values.push_back(integer(item,"ms"));
    std::sort(values.begin(),values.end());
    return (values[values.size()/2]+values[(values.size()-1)/2]+1)/2;
}
string duration_row(string label,const Json& rows){
    Json delivered=arr();
    i64 low=INT64_MAX,high=0;
    for(auto& row:rows){
        auto time=integer(row,"ms");
        require(time>0&&integer(row,"modelMs")<=time,"invalid-timing");
        if(boolean(row,"accepted"))delivered.push_back(row);
        low=std::min(low,time);high=std::max(high,time);
    }
    return table({label,ratio(delivered.size(),rows.size()),clock_text(low),clock_text(median(rows)),
        clock_text(high),delivered.empty()?"—":clock_text(median(delivered))});
}
string plot(const Json& control,Json full){
    std::sort(full.begin(),full.end(),[](auto& a,auto& b){
        return std::make_pair(num(a,"ms"),text(a,"id"))<std::make_pair(num(b,"ms"),text(b,"id"));
    });
    const int h=307+45*int(full.size());
    i64 peak=0;for(auto& list:{control,full})for(auto& row:list)peak=std::max(peak,num(row,"ms"));
    auto step=std::max<i64>(1,(peak+1199999)/1200000)*5;
    auto span=step*4*60000;
    Plate p(h,"Active time per project for the control and the full loop. Squares mark unsuccessful attempts.",ink,paper);
    p.box(0,0,1200,148,paper);
    p.cap(52,47,"08   /   ACTIVE TIME     +     FIRST ATTEMPTS",blue);
    p.label(51,110,56,"Time per project",ink,900);
    p.box(734,0,466,148,blue);
    p.cap(776,46,"CONTROL",ice);
    p.cap(989,46,"FULL LOOP",ice);
    p.label(776,110,52,clock_text(median(control)),paper,900);
    p.label(989,110,52,clock_text(median(full)),paper,900);
    p.cap(52,198,"TASK",ice);
    p.cap(322,198,"CONTROL",ice,"end");
    p.cap(462,198,"FULL",paper,"end");
    for(int tick=0;tick<=4;++tick){
        const int x=524+150*tick;
        p.cap(x,198,number(step*tick)+(tick==4?" MIN":""),ice,"middle");
        p.line(x,216,x,h-79,"#374466",1);
    }
    int y=239;
    for(auto& row:full){
        auto name=text(row,"id");
        auto& base=one(control,"id",name);
        auto draw=[&](const Json& r,int column,int offset,string color){
            const auto time=integer(r,"ms");
            int end=524+int(600.0*double(time)/double(span)+0.5);
            p.label(column,y+8,23,clock_text(time),color,700,"end");
            p.line(524,y+offset,end,y+offset,color,4);
            if(boolean(r,"accepted"))p.circle(end,y+offset,6,color);
            else p.box(end-6,y+offset-6,12,12,red);
        };
        p.label(52,y+8,23,titlecase(name),paper,700);
        draw(base,322,-7,ice);draw(row,462,7,paper);
        p.line(52,y+22,1148,y+22,"#2a3654",1);
        y+=45;
    }
    p.box(0,h-67,1200,67,blue);
    p.circle(59,h-34,7,paper);p.cap(78,h-28,"ACCEPTED",paper);
    p.box(252,h-41,14,14,red);p.cap(280,h-28,"INCOMPLETE",paper);
    p.cap(1148,h-28,"MEDIANS ABOVE   /   MINUTES AND SECONDS",paper,"end");
    return p.finish();
}
}
void Report::timing(const Json& first){
    auto control=select_rows(first,"arm","control"),full=select_rows(first,"arm","full");
    require(control.size()==full.size()&&!full.empty(),"unmatched-timing-records");
    auto intervals=read_json("bench/elapsed.json");
    auto cohorts=read_json("bench/field.json");
    string groups=duration_row("Matched · Control",control)+duration_row("Matched · Full",full);
    string details;
    size_t joined=0;
    for(const auto& run:cohorts.at("runs")){
        const auto label=text(run,"label");
        auto times=select_rows(intervals,"label",label);
        for(string mode:{"legacy","solo","team"}){
            Json sample=arr();
            auto rows=select_rows(times,"mode",mode);
            for(const auto& record:select_rows(run.at("rows"),"mode",mode)){
                auto id=text(record,"id");
                auto time=one(rows,"task",id);
                require(integer(time,"calls")<=integer(record,"calls")&&integer(time,"tokens")<=integer(record,"tokens"),
                    "time-counters-disagree");
                if(!num(record,"agents"))require(num(time,"calls")==num(record,"calls")&&
                    num(time,"tokens")==num(record,"tokens"),"unexpected-non-coordinator-time");
                time["accepted"]=boolean(record,"accepted");
                sample.push_back(time);++joined;
                details+=table({titlecase(label),titlecase(id),titlecase(mode),clock_text(num(time,"ms")),
                    verdict(flag(time,"accepted"))});
            }
            groups+=duration_row(titlecase(label)+" · "+titlecase(mode),sample);
        }
    }
    require(joined==intervals.size(),"unmatched-field-timing");
    save("art/timing.svg",plot(control,full));
    string doc=R"md(# Active time

[Home](../README.md) · [Paired study](RESULTS.md) · [Field tests](FIELD.md) · [Paired counters](results.json) · [Field counters](elapsed.json)

## Original attempts

Each row shows the first attempt for the same project in two modes. A square marks a failed delivery even if the program passed all functional checks. The chart excludes repeats and later diagnostic runs.

![Control and full-loop time per project with each outcome](../art/timing.svg)

## Time and completion

| Group | Delivered | Fastest | Median | Slowest | Median of deliveries |
|:--|--:|--:|--:|--:|--:|
)md"+groups;
    doc+="\nTimes are minutes and seconds, rounded after calculating the median. The final column excludes failures. "
        "The other time columns include every recorded attempt. A short attempt may have stopped before delivery.\n\n"
        "The counter adds recorded model time and visible check time in the controller. It excludes queueing, pauses between sessions, "
        "loading the model, work lost before a response was saved, the hidden audit and separate worker time. "
        "Use it to understand recorded work. Actual elapsed time can differ.\n\n"
        "## Field attempts\n\n| Group | Task | Mode | Active time | Delivery |\n|:--|:--|:--|--:|:--|\n"+details;
    save("bench/TIMING.md",doc);
    front+="**Active time per project** · "+clock_text(median(control))+" control and "+clock_text(median(full))+
        " full loop (median minutes and seconds). [Times and outcomes](bench/TIMING.md)\n\n";
}
} // namespace report
