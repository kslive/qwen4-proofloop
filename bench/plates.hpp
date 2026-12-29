#pragma once
#include "base.hpp"
#include <cmath>
#include <iomanip>
#include <sstream>
namespace report {
using namespace proof;
using std::to_string;
const string ink="#10172e",blue="#064cb9",ice="#9ecbff",paper="#ffeed5",red="#fc481b";
inline string number(i64 n){
    auto s=to_string(n);
    for(int i=int(s.size())-3;i>0;i-=3)s.insert(size_t(i),",");
    return s;
}
inline string fixed(double x,int places=2){
    std::ostringstream stream;
    stream<<std::fixed<<std::setprecision(places)<<x;return stream.str();
}
inline string xml(const string& label){
    string out;
    for(auto c:label){
        if(c=='&')out+="&amp;";
        else if(c=='<')out+="&lt;";
        else if(c=='>')out+="&gt;";
        else if(c=='"')out+="&quot;";
        else out+=c;
    }
    return out;
}
struct Plate {
    int height;
    string svg,mark;
    void box(int x,int y,int w,int h,string fill){
        if(w<=0||h<=0)return;
        svg+="<rect x=\""+to_string(x)+"\" y=\""+to_string(y)+"\" width=\""+to_string(w)+"\" height=\""+to_string(h)+"\" fill=\""+fill+"\"/>\n";
    }
    void circle(int x,int y,int r,const string& fill){
        svg+="<circle cx=\""+to_string(x)+"\" cy=\""+to_string(y)+"\" r=\""+to_string(r)+"\" fill=\""+fill+"\"/>\n";
    }
    void line(int x,int y,int x2,int y2,const string& stroke,int size=2){
        svg+="<path d=\"M"+to_string(x)+" "+to_string(y)+"L"+to_string(x2)+" "+to_string(y2)+"\" fill=\"none\" stroke=\""+stroke+"\" stroke-width=\""+to_string(size)+"\"/>\n";
    }
    void label(int x,int y,int size,string value,string color,int weight=700,string anchor="start",bool tag=false){
        svg+="<text x=\""+to_string(x)+"\" y=\""+to_string(y)+"\" font-size=\""+to_string(size)+
              "\" font-family=\""+(tag?"'SFMono-Regular',Consolas,'Liberation Mono',monospace":"Arial,'Liberation Sans',sans-serif")+
              "\" font-weight=\""+to_string(weight)+"\" text-anchor=\""+anchor+"\" fill=\""+color+"\""+
              (tag?" letter-spacing=\"1\"":size>=40?" letter-spacing=\"-1.6\"":"")+">"+xml(value)+"</text>\n";
    }
    void cap(int x,int y,string value,string color,string anchor="start",int size=17){
        label(x,y,size,std::move(value),std::move(color),700,anchor,true);
    }
    void check(int x,int y,bool pass,string bg=blue){
        circle(x,y,18,pass?bg:red);
        if(pass){
            line(x-9,y-1,x-3,y+6,paper,4);line(x-4,y+6,x+9,y-7,paper,4);
        }else{
            line(x-6,y-6,x+6,y+6,ink,4);line(x-6,y+6,x+6,y-6,ink,4);
        }
    }
    void chevrons(int x,int y,int n,string color){
        for(int i=0;i<n;++i)line(x+i*21,y,x+12+i*21,y-20,color,5);
    }
    Plate(int h,string title,string bg=ink,string accent=paper):height(h),mark(accent){
        auto v=to_string(h);
        svg="<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1200\" height=\""+v+"\" viewBox=\"0 0 1200 "+v+
            "\" role=\"img\" aria-labelledby=\"heading\">\n<title id=\"heading\">"+xml(title)+"</title>\n";
        svg+="<defs><pattern id=\"dots\" width=\"7\" height=\"7\" patternUnits=\"userSpaceOnUse\">"
             "<circle cx=\"2\" cy=\"2\" r=\"1.1\" fill=\""+accent+"\" opacity=\".23\"/></pattern></defs>\n";
        box(0,0,1200,h,bg);
    }
    string finish(){
        for(int x:{24,1176})for(int y:{24,height-24}){
            line(x-8,y,x+8,y,mark,1);
            line(x,y-8,x,y+8,mark,1);
        }
        return svg+"</svg>\n";
    }
};

inline string task_plate(const Json& rows,i64 planned){
    const vector<std::pair<string,string>> stacks={{"swift","Swift"},{"kt","Kotlin"},{"rn","React Native"},{"js","JavaScript"},{"artifact","Structured data"}};
    const int total=int(rows.size())/2;
    require(total>0&&total<=planned,"empty-matched-sample");
    Plate p(770,"Tasks accepted by stack and individual hidden checks on "+to_string(total)+" matched pairs");
    p.box(858,0,342,584,blue);p.box(858,0,342,584,"url(#dots)");
    p.cap(52,54,"01   /   PAIRED TRIALS",ice);
    p.label(51,119,53,"Tasks accepted",paper,900);
    p.label(52,157,22,"Every required check must pass on the final files.",ice,400);
    p.cap(52,215,"FAMILY",ice);
    p.cap(470,215,"CONTROL",ice,"end");
    p.cap(645,215,"PROOFLOOP",paper,"end");
    p.cap(795,215,"PAIRS",ice,"end");
    p.line(52,231,796,231,"#5e6e8d",1);
    int y=270,control=0,full=0,seen=0;
    for(const auto& [id,title]:stacks){
        int n=0,c=0,f=0;
        for(auto& row:rows)if(text(row,"stack")==id){
            bool assisted=text(row,"arm")=="full";
            if(assisted){n++;f+=flag(row,"accepted");}
            else c+=flag(row,"accepted");
        }
        control+=c;full+=f;seen+=n;
        p.label(52,y,25,title,paper);
        p.label(468,y,26,n?to_string(c):"—",ice,700,"end");
        p.label(644,y,27,n?to_string(f):"—",paper,800,"end");
        p.label(794,y,25,n?to_string(n):"—",ice,400,"end");
        p.line(52,y+18,796,y+18,"#3b4966",1);
        y+=58;
    }
    require(seen==total,"unclassified-submissions");
    p.cap(902,57,"MATCHED TASKS",paper);
    p.label(898,149,91,to_string(total),paper,900);
    p.label(903,185,24,"of "+to_string(planned)+" planned",paper,400);
    p.line(902,212,1148,212,paper,1);
    for(auto [top,ok,caption]:{std::tuple{255,full,"PROOFLOOP"},std::tuple{395,control,"CONTROL"}}){
        p.cap(904,top,caption,paper);
        p.label(901,top+58,53,to_string(ok)+" / "+to_string(total),paper,900);
        p.box(904,top+78,238,9,ink);
        p.box(904,top+78,238*ok/total,9,red);
    }
    p.chevrons(906,547,11,paper);
    int base_ok=0,base_n=0,agent_ok=0,agent_n=0;
    for(const auto& row:rows){
        bool full=text(row,"arm")=="full";
        (full?agent_ok:base_ok)+=int(num(row,"pass"));
        (full?agent_n:base_n)+=int(num(row,"total"));
    }
    require(agent_n>0&&agent_n==base_n&&agent_ok<=agent_n&&base_ok<=base_n,"unmatched-hidden-count");
    p.box(0,584,1200,186,paper);
    p.cap(52,626,"FUNCTIONAL CHECKS    /    SAME PROJECTS",blue);
    for(const auto& [y,label,hits,color]:{std::tuple{674,"Control",base_ok,ink},std::tuple{729,"Proofloop",agent_ok,blue}}){
        p.label(51,y,26,label,ink);
        p.box(225,y-19,415,19,"#ded2ba");
        p.box(225,y-19,415*hits/agent_n,19,color);
        p.label(798,y,27,number(hits)+"/"+number(agent_n),color,800,"end");
    }
    p.line(858,615,858,739,"#bcae96",2);
    p.cap(906,634,"NET CHECKS",blue);
    auto delta=agent_ok-base_ok;
    p.label(902,723,74,(delta>0?"+":string())+to_string(delta),ink,900);
    return p.finish();
}
inline string field_plate(const Json& run,const string& headline){
    const auto& cases=run.at("cases");const auto& rows=run.at("rows");
    const int n=int(cases.size());
    require(n>0&&n<=6,"field-plate-size");
    Plate p(546,"Outcomes by task and execution mode. "+headline,paper,ink);
    p.cap(51,55,"02   /   FIELD NOTES",blue);
    p.label(50,119,48,headline,ink,900);
    p.box(932,0,268,146,red);p.box(932,0,268,146,"url(#dots)");
    p.label(1066,82,57,to_string(n*3),ink,900,"middle");
    p.cap(1066,114,"ATTEMPTS",ink,"middle");
    p.cap(53,195,"MODE",blue);
    const int start=316,span=495;
    for(int i=0;i<n;++i){
        auto id=text(cases[i],"id");
        auto caption=n>3?to_string(i+1):id;
        p.cap(start+(2*i+1)*span/(2*n),195,caption,blue,"middle");
    }
    p.cap(959,195,"PASSED",blue,"end");
    p.cap(1144,195,"CALLS",blue,"end");
    p.line(52,211,1147,211,ink,2);
    int y=253;
    for(auto [mode,title]:{std::pair{"legacy","Earlier solo"},std::pair{"solo","Revised solo"},std::pair{"team","Optional team"}}){
        p.label(53,y+8,26,title,ink);
        int wins=0;i64 calls=0;
        for(int i=0;i<n;++i){
            for(const auto& row:rows){
                if(row.at("id")!=cases[i].at("id")||text(row,"mode")!=mode)continue;
                bool ok=flag(row,"accepted");wins+=ok;calls+=num(row,"calls");
                p.check(start+(2*i+1)*span/(2*n),y,ok);
            }
        }
        p.label(959,y+9,29,to_string(wins)+" / "+to_string(n),ink,800,"end");
        p.label(1144,y+9,29,number(calls),ink,800,"end");
        p.line(52,y+40,1147,y+40,"#ae9a86",1);
        y+=81;
    }
    p.label(52,497,22,"Each column is one task. Calls include every worker on the same local model.",ink,400);
    p.chevrons(971,507,8,blue);
    return p.finish();
}
} // namespace report

namespace report {
inline string titlecase(string name){
    if(!name.empty()&&name[0]>='a'&&name[0]<='z')name[0]=char(name[0]-'a'+'A');return name;
}
inline string run_plate(const Json& rows){
    int n=int(rows.size()),h=276+n*66,accepted=0,passed=0;
    for(const auto& row:rows){accepted+=flag(row,"accepted");passed+=num(row,"held")==num(row,"total");}
    Plate p(h,"C++ pilot submissions. Each attempt stays visible.",paper,ink);
    p.box(0,0,1200,155,blue);
    p.box(865,0,335,155,"url(#dots)");
    p.cap(52,47,"03   /   NATIVE PILOTS",paper);
    p.label(51,111,57,"From checks to delivery",paper,900);
    p.box(876,0,324,155,ink);
    p.label(911,90,62,to_string(accepted)+" / "+to_string(n),paper,900);
    p.cap(914,125,"ACCEPTED ATTEMPTS",ice);
    p.chevrons(1092,85,3,red);
    for(auto& [x,caption]:std::vector<std::pair<int,string>>{{52,"BUILD"},{171,"TASK"},{388,"MODE"},{619,"WORKERS"},{772,"CALLS"},{947,"HIDDEN"},{1137,"DELIVERY"}})
        p.cap(x,196,caption,blue,x<500?"start":"end");
    int y=238;
    for(const auto& r:rows){
        p.line(52,y-26,1147,y-26,"#bca890",1);
        p.box(52,y-11,64,36,ink);
        p.cap(84,y+13,titlecase(text(r,"revision")),paper,"middle",20);
        p.label(171,y+16,27,titlecase(text(r,"task")),ink);
        p.label(388,y+16,24,text(r,"mode")=="team"?"Team":"Solo",ink,400);
        p.label(619,y+16,26,number(num(r,"workers")),ink,700,"end");
        p.label(772,y+16,26,number(num(r,"calls")),ink,700,"end");
        p.label(947,y+16,26,number(num(r,"held"))+" / "+number(num(r,"total")),num(r,"held")==num(r,"total")?blue:ink,700,"end");
        p.check(1093,y+6,flag(r,"accepted"));
        y+=66;
    }
    p.box(0,h-59,1200,59,ink);
    p.label(52,h-23,21,to_string(passed)+" of "+to_string(n)+" passed all hidden cases. A delivery also needs a valid submission and review.",paper,400);
    return p.finish();
}
struct ByteSample{
    string arch;
    i64 bytes;
    double standard,portable,assembly;
    bool enabled;
};
inline string byte_plate(const vector<ByteSample>& samples){
    int n=0;double max=1;
    for(const auto& s:samples)if(s.arch=="arm64"){max=std::max(max,s.standard/s.assembly);++n;}
    int h=300+60*n;
    Plate p(h,"ARM64 first-difference kernel relative to standard C++",ink,paper);
    p.box(0,0,1200,158,blue);p.box(880,0,320,158,"url(#dots)");
    p.cap(52,46,"04   /   BYTE COMPARISON",paper);
    p.label(50,108,52,"Finding the first difference",paper,900);
    p.cap(1145,50,"ARM64",paper,"end",21);
    p.cap(1145,105,"4 RUNS",paper,"end",21);
    p.cap(52,208,"BYTES",ice);
    p.cap(376,208,"C++ NS",ice,"end");
    p.cap(545,208,"ASM NS",ice,"end");
    p.cap(853,208,"RELATIVE SPEED",ice,"middle");
    p.cap(1145,208,"RATIO",ice,"end");
    int y=257;
    for(const auto& r:samples)if(r.arch=="arm64"){
        double k=r.standard/r.assembly;
        int w=int(std::round(395*k/max)),baseline=int(std::round(395/max));
        p.line(52,y-29,1147,y-29,"#3d4c63",1);
        p.label(52,y+9,24,number(r.bytes),paper);
        p.label(376,y+9,24,fixed(r.standard),ice,700,"end");
        p.label(545,y+9,24,fixed(r.assembly),paper,700,"end");
        p.box(608,y-9,395,18,"#34476b");
        p.box(608,y-9,w,18,r.enabled?red:ice);
        p.line(608+baseline,y-17,608+baseline,y+17,paper,3);
        p.label(1146,y+9,26,fixed(k)+"×",r.enabled?red:paper,700,"end");
        y+=60;
    }
    p.box(52,h-51,18,18,red);
    p.label(84,h-35,20,"Assembly selected",paper,400);
    p.line(323,h-54,323,h-30,paper,3);
    p.label(341,h-35,20,"C++ baseline",paper,400);
    p.cap(1147,h-35,"NO MODEL INFERENCE",ice,"end",16);
    return p.finish();
}
} // namespace report
