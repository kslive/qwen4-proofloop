// An unseen, multi-file state-machine exercise. Generation is offline.
// Two independent evaluators must agree before the project can be frozen.
#include "project.hpp"
#include <random>
#include <sstream>
#include <sys/stat.h>

namespace {
using namespace proof;
using Tape=vector<string>;
using std::to_string;
struct Entry {
    string key,zone;
    int rev,start,end,units,bid;
    bool withdrawn;
    bool operator==(const Entry&)const=default;
};
struct Event {
    string command,key;
    int a=0,b=0,c=0,d=0,e=0;
    string zone;
    string encode()const{
        std::ostringstream s;
        s<<command;
        if(command=="PUT")s<<' '<<key<<' '<<a<<' '<<zone<<' '<<b<<' '<<c<<' '<<d<<' '<<e;
        if(command=="DROP")s<<' '<<key<<' '<<a;
        if(command=="CAP")s<<' '<<zone<<' '<<a<<' '<<b<<' '<<c;
        if(command=="ASK")s<<' '<<zone<<' '<<a;
        return s.str();
    }
};
using Events=vector<Event>;
Tape encode(const Events& rows){
    Tape input;
    for(const auto& row:rows)input.push_back(row.encode());
    return input;
}
enum Fault{
    clean,firstWins,ignoreTombstone,revive,wrongTie,reverseBid,earlyStart,earlyFinish,
    inclusiveEnd,capacityDefault,capacityAdd,takePartial,noRollback,shallowCommit,unrelatedZone,
    skipWaiting,skipDuplicates,staleReservation,outputOrder,defaultOne,outerInstead
};
struct Snapshot {
    map<string,Entry> latest;
    map<std::pair<string,int>,int> capacities;
};
string joined(Tape names){
    if(names.empty())return "-";
    string out;
    for(auto& name:names){
        if(!out.empty())out+=",";
        out+=name;
    }
    return out;
}
// Oracle A expands every unit of time. Each ASK rebuilds the allocation.
Tape grid(const Events& events,Fault fault=clean){
    Snapshot state;
    vector<Snapshot> stack;
    Tape results;
    for(const auto& ev:events){
        const auto& op=ev.command;
        if(op=="BEGIN")stack.push_back(state);
        if(op=="KEEP"){
            if(!stack.empty()){
                if(fault==shallowCommit)stack.clear();
                else stack.pop_back();
            }
        }
        if(op=="UNDO"&&!stack.empty()){
            if(fault!=noRollback)state=fault==outerInstead?stack.front():stack.back();
            stack.pop_back();
        }
        if(op=="PUT"||op=="DROP"){
            auto& current=state.latest;
            auto at=current.find(ev.key);
            bool dead=op=="DROP";
            if(dead&&fault==ignoreTombstone){current.erase(ev.key);continue;}
            if(at!=current.end()&&(at->second.rev>ev.a||(at->second.rev==ev.a&&fault==firstWins))){
                if(fault!=revive||!at->second.withdrawn)continue;
            }
            if(fault==skipDuplicates&&at!=current.end())continue;
            current[ev.key]={ev.key,ev.zone,ev.a,ev.b,ev.c,ev.d,ev.e,dead};
        }
        if(op=="CAP"&&fault!=capacityDefault){
            for(int t=ev.a;t<ev.b;t++){
                auto slot=std::make_pair(ev.zone,t);
                int old=state.capacities.contains(slot)?state.capacities.at(slot):2;
                state.capacities[slot]=ev.c+(fault==capacityAdd?old:0);
            }
        }
        if(op!="ASK")continue;
        vector<Entry> live;
        for(const auto& [key,v]:state.latest)if(!v.withdrawn&&(ev.zone==v.zone||fault==unrelatedZone))live.push_back(v);
        std::sort(live.begin(),live.end(),[&](const Entry& x,const Entry& y){
            if(fault==earlyStart&&x.start!=y.start)return x.start<y.start;
            if(x.bid!=y.bid)return fault==reverseBid?x.bid<y.bid:x.bid>y.bid;
            if(fault!=earlyFinish&&x.end!=y.end)return x.end<y.end;
            return fault==wrongTie?x.key>y.key:x.key<y.key;
        });
        map<int,int> used;
        auto free=[&](int t){
            auto slot=std::make_pair(ev.zone,t);
            int cap=state.capacities.contains(slot)?state.capacities.at(slot):(fault==defaultOne?1:2);
            return cap-used[t];
        };
        Tape accepted,waiting;
        for(const auto& v:live){
            int end=v.end+(fault==inclusiveEnd);
            bool ok=true;
            for(int t=v.start;t<end;t++)if(free(t)<v.units){ok=false;break;}
            if(ok||fault==takePartial){
                for(int t=v.start;t<end;t++)if(ok||free(t)>=v.units)used[t]+=v.units;
            }
            if(fault==staleReservation&&!ok)for(int t=v.start;t<end;t++)used[t]+=v.units;
            if(v.start<=ev.a&&ev.a<end){
                if(ok)accepted.push_back(v.key);
                else if(fault!=skipWaiting)waiting.push_back(v.key);
            }
        }
        if(fault!=outputOrder){
            std::sort(accepted.begin(),accepted.end());std::sort(waiting.begin(),waiting.end());
        }
        results.push_back(joined(accepted)+"/"+joined(waiting)+"/"+to_string(free(ev.a)));
    }
    return results;
}
// Oracle B keeps an append-only event trail with savepoint offsets. It scans
// newest-first for overrides, then allocates on interval boundaries only.
Tape trail(const Events& events){
    vector<size_t> frames;
    vector<Event> log;
    Tape results;
    for(const auto& ev:events){
        if(ev.command=="BEGIN"){frames.push_back(log.size());continue;}
        if(ev.command=="UNDO"||ev.command=="KEEP"){
            if(!frames.empty()){
                if(ev.command=="UNDO")log.resize(frames.back());
                frames.pop_back();
            }
            continue;
        }
        if(ev.command!="ASK"){log.push_back(ev);continue;}
        map<string,Event> version;
        vector<Event> overrides;
        set<int> boundaries{ev.a};
        for(auto it=log.rbegin();it!=log.rend();++it){
            if(it->command=="CAP"){
                if(it->zone==ev.zone){
                    overrides.push_back(*it);
                    boundaries.insert(it->a);boundaries.insert(it->b);
                }
            }else if(!version.count(it->key)||version.at(it->key).a<it->a)version[it->key]=*it;
        }
        map<std::tuple<int,int,string>,Event> priority;
        for(const auto& [key,v]:version)if(v.command=="PUT"&&v.zone==ev.zone){
            priority[{-v.e,v.c,key}]=v;
            boundaries.insert(v.b);boundaries.insert(v.c);
        }
        map<int,int> remaining;
        for(int p:boundaries){
            remaining[p]=2;
            for(const auto& v:overrides)if(v.a<=p&&v.b>p){
                remaining[p]=v.c;
                break;
            }
        }
        map<string,bool> in_range;
        for(const auto& item:priority){
            const auto& v=item.second;
            auto first=remaining.find(v.b),last=remaining.find(v.c);
            const bool fits=std::all_of(first,last,[&](auto& segment){return segment.second>=v.d;});
            if(fits)for(auto it=first;it!=last;it++)it->second-=v.d;
            if(v.b<=ev.a&&ev.a<v.c)in_range[v.key]=fits;
        }
        std::array<string,2> group;
        for(const auto& [key,accepted]:in_range){
            string& result=group[accepted?0:1];
            if(!result.empty())result+=",";
            result+=key;
        }
        results.push_back((group[0].empty()?"-":group[0])+"/"+(group[1].empty()?"-":group[1])+"/"+to_string(remaining.at(ev.a)));
    }
    return results;
}
Events make_tape(unsigned seed,size_t count,int bins,int ids){
    std::mt19937 rng(seed);
    auto pick=[&](int n){return int(rng()%unsigned(n));};
    auto zone=[&](){return string(1,char('A'+pick(3)));};
    Events out;
    while(out.size()+3<count){
        int kind=pick(100);
        string id="K"+to_string(pick(ids));
        int at=pick(bins);
        int until=at+1+pick(std::min(12,bins-at));
        if(kind<36)out.push_back({"PUT",id,pick(6),at,until,1+pick(3),pick(8),zone()});
        else if(kind<44)out.push_back({"DROP",id,pick(6),0,0,0,0,""});
        else if(kind<56)out.push_back({"CAP","",at,until,pick(5),0,0,zone()});
        else if(kind<68)out.push_back({"BEGIN","",0,0,0,0,0,""});
        else if(kind<75)out.push_back({"UNDO","",0,0,0,0,0,""});
        else if(kind<81)out.push_back({"KEEP","",0,0,0,0,0,""});
        else out.push_back({"ASK","",at,0,0,0,0,zone()});
    }
    for(auto z:{"A","B","C"})out.push_back({"ASK","",pick(bins),0,0,0,0,z});
    return out;
}
string api=R"cpp(#pragma once
#include <string>
#include <vector>
using Tape = std::vector<std::string>;
Tape simulate(const Tape& commands);
)cpp";
string seed_source=R"cpp(#include "loom.hpp"
#include <sstream>
Tape simulate(const Tape& commands) {
    // Prototype supports empty halls only. Replace it with a complete implementation.
    Tape report;
    for (const auto& command : commands)
        if (command.starts_with("ASK ")) report.push_back("-/-/2");
    return report;
}
)cpp";
Json materialize(unsigned seed,const fs::path& out){
    std::mt19937 rng(seed);
    Json visible=arr(),audit=arr();
    set<int> caught;
    set<string> seen;
    size_t events=0,questions=0;
    for(int i=0;i<36;i++){
        size_t length=i==35?3260:i<4?size_t(22+i*8):size_t(88+13*i);
        Events sample=make_tape(rng(),length,i>=32?76:12,i>=32?110:12);
        require(sample.size()==length,"bad-length");
        auto a=grid(sample),b=trail(sample);
        require(a==b,"inconsistent-reference");
        auto lines=encode(sample);
        require(seen.insert(fingerprint(lines)).second,"duplicate-sample");
        if(i>=4){
            for(int j=firstWins;j<=outerInstead;j++)if(!caught.contains(j)&&grid(sample,Fault(j))!=a)caught.insert(j);
            events+=length;questions+=a.size();
        }
        auto& dst=i<4?visible:audit;
        dst.push_back({{"input",lines},{"expected",a}});
    }
    require(caught.size()==outerInstead,"surviving-fault");
    Json outputs={{"src/loom.hpp","source"},{"src/main.cpp","source"},{"src/calendar.cpp","source"},{"src/ledger.cpp","source"}};
    Json project={
        {"format","proofloop/1"},{"synthetic",true},{"id","loom"},{"stack","cpp"},
        {"request","Replace a prototype for a touring theater's rehearsal calendar. Implement the whole ledger and the allocator, connect them to the simulator, and deliver a working C++20 library. Separate scheduling from event handling. If you have delegation, give independent contributors distinct modules, then integrate and verify them."},
        {"update","Treat IDs as global across zones, including cancellations. Revisions can arrive late. For equal revisions the LAST event wins, including after a DROP. Ignore unmatched KEEP and UNDO. A zero capacity is a real closure. A waiting group consumes no capacity anywhere."},
        {"contract",R"(Implement Tape simulate(const Tape& commands) declared in src/loom.hpp. Each call starts empty. Use pure C++20, standard headers and the provided files. No main, I/O or global persistent state. Inputs are well formed single-space ASCII commands. Each command has one of these forms.
PUT id rev zone start end units bid
DROP id rev
CAP zone start end capacity
BEGIN
UNDO
KEEP
ASK zone time
Times are integer slots 0 through 99. Ranges include start and exclude end, with 0 <= start < end <= 100. IDs and zones are nonempty alphanumeric strings. Bid, rev and capacity are nonnegative integers. Units are positive. All values fit signed 32-bit.
PUT sets a reservation request. DROP is a tombstone with its own revision, even for an unknown ID. Only the highest revision per ID survives. CAP overwrites capacity for the named zone and range only. Start at 2 in every slot of every zone. Later CAP commands win regardless of reservation revisions.
BEGIN saves the complete current state. UNDO restores and pops the most recent snapshot. KEEP discards the most recent snapshot while retaining changes. Frames may nest. Either operation leaves older frames intact. Already emitted answers are never undone.
On each ASK independently rebuild the schedule for that zone using ALL current live requests, including those outside the queried time. Process by descending bid, then ascending end, then lexicographic ID. Accept a request only if all its slots have enough remaining capacity. If accepted subtract units from each of its slots. No partial allocations. Otherwise the request waits. Return one string per ASK, in input order. Each string is accepted/waiting/free for the queried zone and time. List only IDs whose ranges contain this time. Sort each list lexicographically, join with commas, use - for an empty list. Free is the remaining capacity as a decimal integer. Do not emit anything for other commands.)"},
        {"inputs",Json::array({"examples.json"})},{"outputs",outputs},
        {"checks",Json::array({Json{{"id","examples"},{"cases",visible}}})},
        {"audit",Json::array({Json{{"id","unseen"},{"cases",audit}}})}};
    auto brief=project;brief["format"]="proofloop/brief-1";brief.erase("checks");brief.erase("audit");
    private_dir(out);
    bind_file(out/"proofloop.json",project);bind_file(out/"brief.json",brief);
    bind_file(out/"examples.json",visible);
    auto file=[&](string name,string value){
        auto path=out/"src"/name;
        if(!present(path))durable(path,value,false);
        require(read_file(path)==value,"changed-input");
    };
    file("loom.hpp",api);file("main.cpp",seed_source);
    file("calendar.cpp","#include \"loom.hpp\"\n");file("ledger.cpp","#include \"loom.hpp\"\n");
    return {{"id","loom"},{"seed",seed},{"visible",visible.size()},{"held",audit.size()},{"commands",events},
        {"answers",questions},{"faults",caught.size()},{"oracles",2},{"project",fingerprint(project)}};
}
} // namespace
int main(int argc,char** argv){
    umask(0077);
    try{
        require(argc==3,"usage-loom-output-directory-seed");
        string value=argv[2];
        require(!value.empty()&&value.find_first_not_of("0123456789")==string::npos,"expected-integer");
        auto n=std::stoull(value);
        require(n<=UINT32_MAX,"expected-32-bit-seed");
        emit(materialize(unsigned(n),fs::path(argv[1])));
    }catch(const Error& ex){std::cerr<<clean_message(ex.what())<<'\n';return 1;}
    catch(const std::exception&){std::cerr<<"generation-failed\n";return 1;}
}
