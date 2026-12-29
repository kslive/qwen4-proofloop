#include "set.hpp"
namespace transfer {
namespace {
constexpr int N=12,inf=1000000;
struct Link {int src,dst,cost;};
using Roads=map<int,Link>;
using Blocked=set<int>;
using Route=vector<int>;
string print(int cost,i64 ways,const Route& route){
    if(ways==0)return "-";
    string s=to_string(cost)+"|"+to_string(ways)+"|";
    for(size_t i=0;i<route.size();++i)s+=(i?",":"")+to_string(route[i]);
    return s;
}
string search(const Roads& roads,const Blocked& closed,int src,int dst){
    if(closed.count(src)||closed.count(dst))return "-";
    std::array<int,N> d;d.fill(inf);d[src]=0;
    std::array<i64,N> ways{};ways[src]=1;
    std::array<Route,N> paths{};paths[src]={src};
    std::array<bool,N> visited{};
    for(int k=0;k<N;k++){
        int v=-1;
        for(int i=0;i<N;i++)if(!visited[i]&&d[i]<inf&&(v==-1||d[i]<d[v]))v=i;
        if(v<0)break;
        visited[v]=true;
        for(const auto& [id,e]:roads){
            if(e.src!=v||closed.count(e.dst))continue;
            const int w=e.dst;
            auto next=paths[v];next.push_back(w);
            if(d[v]+e.cost<d[w]){
                d[w]=d[v]+e.cost;ways[w]=ways[v];paths[w]=next;
            }else if(d[v]+e.cost==d[w]){
                paths[w]=std::min(paths[w],next);ways[w]+=ways[v];
            }
        }
    }
    return print(d[dst],ways[dst],paths[dst]);
}
const string api=R"src(#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
struct Road {int from,to,cost;};
using Lines=std::vector<std::string>;
using Registry=std::map<int,Road>;
std::string best(const Registry&,const std::set<int>&,int,int);
Lines simulate(const Lines&);
)src";
const string events=R"src(#include "routes.hpp"
#include <sstream>
using namespace std;
Lines simulate(const Lines& commands){
    Registry r;
    set<int> closed;
    Lines answers;
    for(const auto& line:commands){
        istringstream in(line);
        string op;int x,y,z,t;in>>op>>x;
        if(op=="LINK"){in>>y>>z>>t;r[x]={y,z,t};}
        if(op=="CUT")r.erase(x);
        if(op=="BLOCK")closed.insert(x);
        if(op=="RESTORE")closed.erase(x);
        if(op=="QUOTE"){in>>y;answers.push_back(best(r,closed,x,y));}
    }
    return answers;
}
)src";
const string prototype=R"src(#include "routes.hpp"
using namespace std;
string best(const Registry& r,const set<int>&,int a,int b){
    for(auto& [key,v]:r)
        if(v.from==a&&v.to==b)return to_string(v.cost)+"|1|"+to_string(a)+","+to_string(b);
    return "-";
}
)src";
// Alternative solver for the executable positive control. Distances by
// repeated relaxation on reversed edges. Counts by strictly decreasing cost.
const string answer=R"src(#include "routes.hpp"
#include <algorithm>
#include <numeric>
using namespace std;
string best(const Registry& r,const set<int>& blocked,int a,int b){
    constexpr int n=12,unreachable=999999;
    if(blocked.count(a)||blocked.count(b))return "-";
    vector<int> d(n,unreachable);d[b]=0;
    for(int i=0;i<n;++i)for(auto& [key,e]:r){
        if(blocked.count(e.to)||blocked.count(e.from))continue;
        d[e.from]=min(d[e.from],d[e.to]+e.cost);
    }
    if(d[a]==unreachable)return "-";
    vector<int> by(n);iota(by.begin(),by.end(),0);
    sort(by.begin(),by.end(),[&](int i,int j){return d[i]<d[j];});
    vector<long long> ways(n);ways[b]=1;
    vector<int> hop(n,n);
    for(int v:by)for(auto& [key,e]:r){
        if(e.from!=v||d[v]!=e.cost+d[e.to])continue;
        ways[v]+=ways[e.to];
        hop[v]=min(hop[v],e.to);
    }
    string out=to_string(d[a])+"|"+to_string(ways[a])+"|"+to_string(a);
    while(a!=b){a=hop.at(a);out+=","+to_string(a);}
    return out;
}
)src";
}
Exercise trestle(unsigned seed){
    Draw rng(seed);Exercise x;
    x.code=true;x.id="trestle";
    x.request="Repair the route quotation library. The prototype only checks direct services and its registry ignores some updates. Keep the two public functions compatible with routes.hpp. Deliver a working C++20 implementation.";
    x.update="Count parallel links as distinct journeys, even between the same two stations at the same price. Compare station numbers as integers when breaking ties. A blocked endpoint is unavailable, including for a zero-length journey.";
    x.contract=R"(Implement Lines simulate(const Lines&) and the helper declared in src/routes.hpp using these three files and standard C++20. No entry point, I/O or persistent state. Each call starts with an empty registry and every station available. All inputs are well formed single-space ASCII commands.
Stations are integers 0 through 11. LINK id from to cost replaces the entire directed link with that integer ID. IDs are 1 through 96, costs 1 through 200. Loops are allowed. CUT id deletes that link if present. BLOCK station closes it to travel, RESTORE station lifts the closure. Both are idempotent. Updates to links still take effect during closures.
For each QUOTE from to emit one string. Find a cheapest route following current directions without using any closed station. If impossible emit a single hyphen. Otherwise emit cost|count|stationList using decimal integers, where count is the number of minimum-cost journeys (fits signed 64-bit) and stationList is the lexicographically smallest station sequence among them, including both endpoints and joined with commas. A station reaches itself at cost 0 by one empty journey. Only QUOTE produces output. Retain the order of the requests.)";
    x.outputs={{"src/routes.hpp","source"},{"src/registry.cpp","source"},{"src/solver.cpp","source"}};
    x.initial={{"src/routes.hpp",api},{"src/registry.cpp",replace_once(events,"r[x]={y,z,t}","r.emplace(x,Road{y,z,t})")},{"src/solver.cpp",prototype}};
    Json valid={{"src/routes.hpp",api},{"src/registry.cpp",events},{"src/solver.cpp",answer}};
    x.solutions={valid};
    x.defect("src/registry.cpp",text(x.initial,"src/registry.cpp"));
    x.defect("src/solver.cpp",replace_once(answer,"ways[v]+=ways[e.to]","ways[v]=ways[e.to]"));
    x.defect("src/solver.cpp",replace_once(answer,"blocked.count(a)||blocked.count(b)","a!=b&&(blocked.count(a)||blocked.count(b))"));
    x.defect("src/solver.cpp",replace_once(answer,"min(hop[v],e.to)","hop[v]==n?e.to:max(hop[v],e.to)"));
    x.defect("src/registry.cpp",replace_once(events,"closed.erase(x)","closed.clear()"));
    Json visible=arr(),audit=arr();
    int count=0,questions=0;
    for(int round=0;round<27;++round){
        Tape seq;
        if(round==0)seq={"QUOTE 2 2","LINK 1 4 5 6","LINK 2 5 3 2","LINK 3 4 3 17","QUOTE 4 3","QUOTE 3 4"};
        else if(round==1)seq={"LINK 1 1 2 5","LINK 2 2 3 2","BLOCK 2","QUOTE 1 3","RESTORE 2","QUOTE 1 3","CUT 2","QUOTE 1 3"};
        else if(round==2)seq={"LINK 3 4 3 7","LINK 3 4 3 9","QUOTE 4 3","BLOCK 4","QUOTE 4 3"};
        else{
            seq={"LINK 1 0 2 3","LINK 2 0 10 2","LINK 3 10 5 6","LINK 4 2 5 5","LINK 5 2 5 5","QUOTE 0 5","BLOCK 0","QUOTE 0 0",
                 "BLOCK 2","LINK 5 0 5 1","RESTORE 2","QUOTE 0 5","RESTORE 0","QUOTE 0 5","CUT 5"};
            const int length=round==26?1830:285+rng.below(140);
            for(int j=0;j<length;j++){
                int k=rng.below(18),a=rng.below(N),b=rng.below(N);
                const string id=to_string(1+rng.below(72));
                if(k<8)seq.push_back("LINK "+id+" "+to_string(a)+" "+to_string(b)+" "+to_string(1+rng.below(17)));
                else if(k<10)seq.push_back("CUT "+id);
                else if(k==10)seq.push_back("BLOCK "+to_string(a));
                else if(k<13)seq.push_back("RESTORE "+to_string(a));
                else seq.push_back("QUOTE "+to_string(a)+" "+to_string(b));
            }
        }
        Tape expected;Roads roads;Blocked block;
        for(const string& line:seq){
            std::istringstream read(line);string op;int i;read>>op>>i;
            if(op=="LINK"){auto& v=roads[i];read>>v.src>>v.dst>>v.cost;}
            if(op=="CUT")roads.erase(i);
            if(op=="BLOCK")block.insert(i);
            if(op=="RESTORE")block.erase(i);
            if(op=="QUOTE"){int j;read>>j;expected.push_back(search(roads,block,i,j));}
        }
        (round<3?visible:audit).push_back({{"input",seq},{"expected",expected}});
        if(round>=3){count+=int(seq.size());questions+=int(expected.size());}
    }
    x.input("examples.json",visible);
    x.open=Json::array({Json{{"id","sample-routes"},{"cases",visible}}});
    x.audit=Json::array({Json{{"id","fresh-journeys"},{"cases",audit}}});
    x.scale={{"commands",count},{"quotes",questions},{"sequences",audit.size()}};
    return x;
}
} // namespace transfer
