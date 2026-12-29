#include "set.hpp"
namespace transfer {
namespace {
struct Lot {
    int id,revision,stamp,region,quantity,rate;
    bool revoked;
    string name()const{return "L"+pad(id,4);}
    string group()const{return "R"+pad(region,2);}
    auto priority()const{return std::pair{revision,stamp};}
    Json format()const{return {name(),revision,stamp,group(),quantity,rate,int(revoked)};}
};
using Totals=std::array<i64,4>;
Json ledger(const map<int,Lot>& lots,const map<int,int>& holds,int cut){
    map<string,Totals> counts;Json blocked=arr();i64 due=0,closed=0;
    for(const auto& [id,row]:lots){
        if(row.revoked){closed++;continue;}
        if(holds.count(id)&&holds.at(id)>=cut){blocked.push_back(row.name());continue;}
        auto& a=counts[row.group()];
        ++a[0];a[1]+=row.quantity;a[2]+=row.quantity*row.rate;
        a[3]+=(row.quantity*row.rate*17+50)/100;
        due+=row.quantity*row.rate-(row.quantity*row.rate*17+50)/100;
    }
    Json regions=arr();
    for(const auto& [name,a]:counts)regions.push_back({name,a[0],a[1],a[2],a[3]});
    return {{"regions.json",regions.dump()},{"holds.json",blocked.dump()},
        {"settlement.json",Json{{"pay",due},{"revoked",closed},{"held",blocked.size()},{"active",lots.size()-closed-blocked.size()}}.dump()}};
}
}
Exercise cirrus(unsigned seed){
    Draw rng(seed);
    Exercise x;x.id="cirrus";
    x.request="Reconcile four overlapping museum shop exports for the end of day. Submit the per-region table, suspended lot IDs and a settlement summary together. Some lots move between regions. Source order is unreliable.";
    x.update="Use day 42, including holds that expire today. Revocation overrides a hold. For equal revisions take the larger stamp across all four exports. Round the service fee separately on each active lot before summing.";
    x.contract=R"(Each roll-N.json is a list of [lot,revision,stamp,region,quantity,rate,revoked]. A higher revision replaces the entire previous lot. Exact repeats count once. Revoked is 1 for a cancellation and 0 otherwise. One lot has exactly one final region.
Suspensions in stops.json are [lot,lastDay] pairs. The greatest lastDay for each lot applies. Unknown lots have no effect. Assign each winning lot to exactly one status. A lot neither revoked nor on hold is active.
For each region with active lots write one regions.json row [region,activeLotCount,units,gross,fee], in ascending region order. Gross is quantity times rate in integer cents. Fee is 17 percent of gross rounded to the nearest cent, ties up. Only active lots contribute.
Write holds.json as an ascending JSON array of held lot IDs. For settlement.json write exactly the integer fields active, held, revoked (distinct counts) and pay (sum of active gross minus fees). All three outputs must use the same winning set.)";
    vector<Lot> lines;
    map<int,Lot> selected;
    constexpr int n=1137;
    int stamp=1000;
    for(int i=1;i<=n;++i){
        const int versions=2+rng.below(5);
        for(int rev=1;rev<=versions;++rev){
            Lot a{i,rev,++stamp,rng.below(13),1+rng.below(25),215+rng.below(3876),rng.below(12)==0};
            lines.push_back(a);
            if(rng.below(7)==0)lines.push_back(a);
            if(rng.below(4)==0){
                a.stamp=++stamp;a.quantity+=1;a.revoked=rng.below(9)==0;
                lines.push_back(a);
            }
            selected[i]=a;
        }
    }
    rng.mix(lines);
    std::array<Json,4> rolls{arr(),arr(),arr(),arr()};
    for(size_t i=0;i<lines.size();++i)rolls[i%4].push_back(lines[i].format());
    for(size_t i=0;i<4;i++)x.input("roll-"+to_string(i+1)+".json",rolls[i]);
    Json stops=arr();map<int,int> holds;
    for(int i=0;i<132;++i){
        const int id=1+rng.below(n+13),limit=39+rng.below(6);
        stops.push_back({"L"+pad(id,4),limit});
        holds[id]=std::max(holds[id],limit);
    }
    stops.push_back({"L9999",91});
    stops.push_back({"L9999",3});
    x.input("stops.json",stops);
    auto solution=ledger(selected,holds,42);
    // Independently collapse the materialized rows, in a different order.
    map<string,Json> best;
    map<string,int> days;
    for(auto& row:stops)days[str(row[0])]=std::max(days[str(row[0])],row[1].get<int>());
    for(auto& file:rolls)for(auto& r:file){
        auto& prior=best[str(r[0])];
        if(prior.is_null()||r[1]>prior[1]||(r[1]==prior[1]&&r[2]>prior[2]))prior=r;
    }
    Json table=arr(),list=arr();
    int accepted=0,cancelled=0,gross=0,fees=0;
    for(int z=0;z<13;++z){
        int count=0,units=0,amount=0,cost=0;
        auto name="R"+pad(z,2);
        for(const auto& [key,v]:best)if(v[3]==name){
            if(v[6]==1){++cancelled;continue;}
            if(days[key]>=42){list.push_back(key);continue;}
            const int q=v[4],price=v[5],cents=q*price;
            ++count;units+=q;amount+=cents;
            cost+=17*cents/100+int(17*cents%100>=50);
        }
        if(count)table.push_back({name,count,units,amount,cost});
        accepted+=count;gross+=amount;fees+=cost;
    }
    std::sort(list.begin(),list.end());
    Json summary={{"held",list.size()},{"active",accepted},{"revoked",cancelled},{"pay",gross-fees}};
    require(same(table,parse(text(solution,"regions.json")))&&same(list,parse(text(solution,"holds.json")))&&
        same(summary,parse(text(solution,"settlement.json"))),"cirrus-oracle-disagreement");
    x.outputs={{"regions.json","json"},{"holds.json","json"},{"settlement.json","json"}};
    x.solutions={solution};
    const auto t=from("regions.json"),h=from("holds.json"),s=from("settlement.json");
    x.open={test("group-shape","SELECT json_type("+t+")='array' AND json_array_length("+t+")>0 AND NOT EXISTS (SELECT 1 FROM json_each("+t+") WHERE type<>'array' OR json_array_length(value)<>5)"),
        test("cardinality","SELECT json_extract("+s+",'$.active')+json_extract("+s+",'$.held')+json_extract("+s+",'$.revoked')="+to_string(n)+" AND json_array_length("+h+")=json_extract("+s+",'$.held')"),
        test("pay-crossfoot","SELECT sum(json_extract(value,'$[3]')-json_extract(value,'$[4]'))=json_extract("+s+",'$.pay') AND sum(json_extract(value,'$[1]'))=json_extract("+s+",'$.active') FROM json_each("+t+")")};
    x.audit={equal_to("regional","regions.json",table),equal_to("suspended","holds.json",list),equal_to("settlement","settlement.json",summary)};
    auto bad=table;
    bad[0][2]=bad[0][2].get<int>()+1;x.document("regions.json",bad);
    auto swapped=list;std::reverse(swapped.begin(),swapped.end());x.document("holds.json",swapped);
    x.defects.push_back(ledger(selected,holds,43));
    x.defects.push_back(ledger(selected,{},42));
    auto rounded=table;int pay=0;
    for(auto& r:rounded){
        int g=r[3];r[4]=(g*17+50)/100;pay+=g-r[4].get<int>();
    }
    if(!same(rounded,table)){
        auto faulty=solution;
        summary["pay"]=pay;
        faulty["regions.json"]=rounded.dump();faulty["settlement.json"]=summary.dump();
        x.defects.push_back(faulty);
    }
    auto earliest=selected;
    for(auto& v:lines)if(v.revision==earliest[v.id].revision&&v.stamp<earliest[v.id].stamp)earliest[v.id]=v;
    x.defects.push_back(ledger(earliest,holds,42));
    x.scale={{"lots",n},{"observations",lines.size()},{"suspensions",stops.size()}};
    return x;
}
} // namespace transfer
