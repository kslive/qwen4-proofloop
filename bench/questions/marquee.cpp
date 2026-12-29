#include "tasks.hpp"
namespace questions {
namespace {
struct Slot {
    int edition,start,duration;
    string room;
    bool cancelled;
    Json as_json()const{
        return {{"revision",edition},{"room",room},{"start",start},{"duration",duration},{"cancelled",cancelled}};
    }
};
using Events=map<string,vector<Slot>>;
Json classify(const Events& events,bool direct,int fault=0){
    map<string,Slot> current;
    for(const auto& [id,lines]:events){
        if(direct){
            for(const auto& record:lines){
                if(!current.count(id)||(fault==1||record.edition>current[id].edition||
                    (record.edition==current[id].edition&&fault!=2)))current[id]=record;
            }
        }else{
            auto order=lines;
            std::stable_sort(order.begin(),order.end(),[](auto& a,auto& b){return a.edition<b.edition;});
            current[id]=order.back();
        }
    }
    Json status=obj();
    map<string,vector<string>> live;
    for(const auto& [id,a]:current){
        if(a.cancelled)status[id]="cancelled";
        else if(a.start<480||a.start+a.duration>1320||(fault==3&&a.start+a.duration==1320))status[id]="outside";
        else{status[id]="ready";live[a.room].push_back(id);}
    }
    for(const auto& [room,ids]:live){
        if(direct){
            for(const auto& x:ids)for(const auto& y:ids){
                if(x==y)continue;
                auto a=current.at(x),b=current.at(y);
                int start=std::max(a.start,b.start);
                int end=std::min(a.start+a.duration,b.start+b.duration);
                if(start<end||(fault==4&&start==end))status[x]="overlap";
            }
        }else{
            map<int,vector<string>> minutes;
            for(const auto& id:ids){
                auto a=current.at(id);
                for(int m=0;m<a.duration;++m)minutes[m+a.start].push_back(id);
            }
            for(const auto& [_,names]:minutes)if(names.size()>1)for(const auto& k:names)status[k]="overlap";
        }
    }
    vector<std::tuple<int,string,string>> keep;
    for(const auto& [id,v]:status.items())if(v=="ready"){
        auto e=current.at(id);
        keep.emplace_back(e.start,e.room,id);
    }
    std::sort(keep.begin(),keep.end());
    string board;
    for(const auto& [start,room,id]:keep)board+=to_string(start)+" "+room+" "+id+"\n";
    return {{"status",status},{"board",board}};
}
}
Task marquee(unsigned seed){
    Task t;Draw rng(seed);
    t.id="marquee";
    t.request="Prepare the final theatre programme for the volunteer ushers. Reconcile all revisions in shows.json and produce the disposition of every show plus a clean running order. Do not lose cancellations.";
    t.update="Two corrections from the editor. For equal revisions use the last occurrence in that show's array. Every member of a collision must be excluded, including the first one.";
    t.contract="Use the greatest integer revision in each array. Entries replace all earlier fields. For each show assign one status in priority order. A cancellation is cancelled. A noncancelled show that does not fit entirely in [480,1320) is outside. Among the remaining shows an intersection of positive length with another show in the same room means overlap. Mark all such shows simultaneously. Otherwise use ready. Starts and durations are integer minutes. Finishing exactly when another show starts is fine. Write status.json as an object keyed by every show ID with a status string as its value. Write board.txt with only ready shows, sorted by start as a number, then room and ID as ASCII, all ascending. Each line contains the unpadded start, room and ID separated by single spaces, with LF after every line. No header.";
    Events data;int records=0;
    for(int i=0;i<118;i++){
        auto& revisions=data["S"+pad(i,3)];
        for(int j=0;j<4+rng.below(3);++j){
            revisions.push_back({rng.below(11),420+rng.below(940),12+rng.below(99),
                "Hall"+to_string(1+rng.below(9)),rng.below(9)==0});
        }
    }
    data["S000"]={{11,1040,80,"Side",false},{11,1180,70,"Side",false},{9,1290,25,"North",true}};
    data["S001"]={{1,420,130,"North",false},{2,1250,70,"Side",false}};
    data["S002"]={{9,1320,44,"Side",true},{7,1220,20,"Side",false}};
    data["S003"]={{8,910,60,"Gallery",false}};
    data["S004"]={{14,951,40,"Gallery",false},{14,950,44,"Gallery",false}};
    data["S005"]={{5,990,120,"Gallery",false}};
    data["S006"]={{8,470,40,"Gallery",false}};
    data["S007"]={{3,480,250,"Gallery",false}};
    data["S008"]={{9,1000,10,"Annex",true},{9,1000,10,"Annex",false}};
    Json groups=obj();
    for(const auto& [id,items]:data){
        groups[id]=arr();
        for(const auto& a:items){groups[id].push_back(a.as_json());++records;}
    }
    t.input("shows.json",groups);
    t.outputs={{"status.json","json"},{"board.txt","text"}};
    const auto truth=classify(data,true);
    require(same(truth,classify(data,false)),"independent-occupancy-mismatch");
    t.open=Json::array({
        test("complete","SELECT json_type("+from("status.json")+")='object' AND (SELECT count(*) FROM json_each("+from("status.json")+"))=118"),
        test("line-end","SELECT substr("+from("board.txt")+",-1)=char(10)")});
    t.audit=Json::array({transfer::equal_to("every-status","status.json",truth["status"]),
        transfer::equal_to("publication","board.txt",truth["board"])});
    auto as_files=[](const Json& x){return Json{{"status.json",x.at("status").dump()},{"board.txt",x.at("board")}};};
    t.solutions.push_back(as_files(truth));
    for(const string k:{"S000","S001","S004","S007","S008"}){
        t.ask({{"from","shows.json"},{"select","/"+k},{"path","status.json"},{"at","/"+k}},truth["status"][k]);
    }
    set<string> known{fingerprint(t.solutions.front())};
    for(int fault=1;fault<=4;fault++){
        auto z=as_files(classify(data,true,fault));
        if(known.insert(fingerprint(z)).second)t.defects.push_back(z);
    }
    auto mistake=truth.at("status");
    mistake["S003"]="ready";t.document("status.json",mistake);
    t.defect("board.txt","start room id\n"+text(truth,"board"));
    t.scale={{"shows",data.size()},{"edits",records},{"rooms",12}};
    return t;
}
} // namespace questions
