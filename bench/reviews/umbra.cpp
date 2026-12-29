#include "suite.hpp"
#include <array>
namespace reviews {
namespace {
constexpr int zones=6,channels=7,horizon=4096;
struct Record {int z,c,begin,end;};
struct Window {
    int z,begin,end,area,peak;
    bool operator==(const Window&)const=default;
    int length()const{return end-begin;}
    auto key()const{return std::tuple(-length(),-area,begin,z);}
};
using Intervals=vector<Window>;
Intervals scan(const vector<Record>& input,bool sweep,int defect=0){
    Intervals windows;
    for(int z=0;z<zones;++z){
        std::array<int,channels+1> active{};
        map<int,vector<std::pair<int,int>>> boundaries;
        for(auto& r:input)if(r.z==z){
            auto a=std::max(0,r.begin),b=std::min(horizon,r.end+(defect==1));
            if(a>=b)continue;
            boundaries[a].push_back({r.c,1});
            boundaries[b].push_back({r.c,-1});
        }
        optional<Window> open;
        auto finish=[&](){
            if(open&&open->length()>=(defect==4?1:7))windows.push_back(*open);
            open.reset();
        };
        for(int t=0;t<horizon;){
            int end=t+1;
            if(sweep){
                if(boundaries.contains(t))for(auto [c,d]:boundaries.at(t))active[c]+=d;
                auto it=boundaries.upper_bound(t);
                end=it==boundaries.end()?horizon:std::min(horizon,it->first);
            }else{
                active.fill(0);
                for(const auto& r:input)if(r.z==z&&r.begin<=t&&t<r.end)++active[r.c];
            }
            int count=0;
            for(int j=0;j<channels;++j)count+=defect==2?active[j]:int(active[j]>0);
            if((active[channels]==0||defect==3)&&count>=2+z%3){
                if(!open)open=Window{z,t,t,0,0};
                open->area+=(end-t)*count;open->peak=std::max(count,open->peak);open->end=end;
            }else finish();
            t=end;
        }
        finish();
    }
    return windows;
}
Json render(const Intervals& windows){
    require(!windows.empty(),"no-qualified-window");
    auto best=std::min_element(windows.begin(),windows.end(),[](auto& a,auto& b){return a.key()<b.key();});
    Json summary=arr();
    std::ostringstream text;
    text<<"zone,begin,end,area,peak\n";
    for(int z=0;z<zones;z++){
        int n=0,ticks=0,area=0,peak=0;
        for(auto& w:windows)if(w.z==z){
            ++n;ticks+=w.length();area+=w.area;peak=std::max(peak,w.peak);
            text<<z<<","<<w.begin<<","<<w.end<<","<<w.area<<","<<w.peak<<"\n";
        }
        summary.push_back(Json::array({z,n,ticks,area,peak}));
    }
    auto& w=*best;
    return {{"windows.csv",text.str()},{"summary.json",summary.dump()},
            {"highlight.txt",to_string(w.z)+" "+to_string(w.begin)+" "+to_string(w.end)+" "+to_string(w.area)+"\n"}};
}
}
Case umbra(unsigned seed){
    Case t;t.id="umbra";
    t.request="Reconstruct all qualifying observation windows from the six-zone telemetry archive. Produce a complete ledger, per-zone totals and the one window for a follow-up visit.";
    t.update="Keep only maximal windows at least 7 ticks long. Apply this cutoff before computing any outputs. Break a tie in duration using the larger area, then earlier begin, then lower zone number.";
    t.contract=R"(Each row of events.json is [zone,channel,begin,end]. All numbers are decimal integers. Zones 0 through 5 share one horizon of integer ticks 0 through 4095. Records cover begin <= tick < end. Clip to the horizon. Input order is irrelevant.
Channels 0 through 6 are independent detectors. At each tick count each active channel only once per zone even during overlapping or duplicate records. Any active channel 7 record excludes that tick in that zone. A tick qualifies when it is not excluded and the active detector count is at least 2 + (zone modulo 3).
A window is a maximal uninterrupted run of qualifying ticks for one zone. Changes in which detectors are active do not split the window. Its end is exclusive. Its area is the sum of active detector counts at its ticks. Its peak is the maximum such count.
windows.csv has header zone,begin,end,area,peak and one record per window sorted by numeric zone then begin. Use decimal integers without padding, commas without spaces and LF after every line.
summary.json is an array of six arrays in zone order. Each is [zone,windowCount,totalDuration,totalArea,maxPeak]. Use zeros after zone if no windows remain.
highlight.txt is the longest retained window across all zones as four decimal integers zone begin end area separated by one space and followed by a single LF. At least one window survives.)";
    Draw r(seed^0xb682173u);
    vector<Record> records;
    for(int z=0;z<zones;z++){
        for(int i=0;i<190;++i){
            auto begin=r.below(horizon+100)-52;
            records.push_back({z,r.below(channels),begin,begin+1+r.below(162)});
            if(i%11==0)records.push_back(records.back());
        }
        for(int i=0;i<19;++i){
            auto begin=r.below(horizon);records.push_back({z,channels,begin,begin+1+r.below(93)});
        }
    }
    r.mix(records);
    Json data=arr();
    for(auto& v:records)data.push_back(Json::array({v.z,v.c,v.begin,v.end}));
    t.input("events.json",data);
    auto events=scan(records,true);
    require(events==scan(records,false)&&events.size()>30,"telemetry-oracles");
    auto truth=render(events);
    t.outputs={{"windows.csv","text"},{"summary.json","json"},{"highlight.txt","text"}};
    t.open=Json::array({test("columns","SELECT substr("+from("windows.csv")+",1,25)='zone,begin,end,area,peak'||char(10)"),
        test("six-totals","SELECT json_array_length("+from("summary.json")+")=6"),
        test("highlight","SELECT length("+from("highlight.txt")+")>6 AND substr("+from("highlight.txt")+",-1)=char(10)")});
    t.audit=Json::array({equal_to("windows","windows.csv",truth.at("windows.csv")),
        equal_to("totals","summary.json",parse(text(truth,"summary.json"))),equal_to("longest","highlight.txt",truth.at("highlight.txt"))});
    t.solutions={truth};
    int defect=1;
    for(const string name:{"inclusive-end","duplicate-detectors","ignore-masks","omit-short-window-filter"}){
        auto faulty=render(scan(records,true,defect++));
        if(faulty!=truth)t.mutate(name,faulty);
    }
    auto altered=truth;altered["windows.csv"]=text(altered,"windows.csv")+"\n";
    t.mutate("trailing-record",altered);
    altered=truth;altered["highlight.txt"]="0 0 1 1\n";t.mutate("incorrect-highlight",altered);
    auto total=parse(text(truth,"summary.json"));total.at(3).at(3)=total.at(3).at(3).get<int>()+1;
    altered=truth;altered["summary.json"]=total.dump();t.mutate("inconsistent-sum",altered);
    t.scale={{"records",records.size()},{"zoneTicks",zones*horizon},{"windows",events.size()}};
    return t;
}
} // namespace reviews
