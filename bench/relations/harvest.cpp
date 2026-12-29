#include "cases.hpp"
namespace relationships {
namespace {
// Two independent apportionment methods. The first ranks leftover shares.
// The second counts how many exact fractions outrank a given fraction.
struct Ticket {int batch,version,value;vector<std::pair<int,int>> weights;};
using Split=map<int,int>;
Split apportion(const Ticket& row,int fault){
    Split active,result;int denom=0;
    for(auto [id,n]:row.weights){
        if(fault==1)active[id]=n;else active[id]+=n;
    }
    for(auto [id,n]:active)denom+=n;
    if(!denom)return {};
    int left=std::abs(row.value);
    vector<std::pair<int,int>> extra;
    for(auto [id,n]:active){
        int num=n*std::abs(row.value);
        int whole=num/denom;
        left-=whole;
        result[id]=whole;
        extra.emplace_back(-(num%denom),fault==2?-id:id);
    }
    std::sort(extra.begin(),extra.end());
    if(fault!=3)for(int j=0;j<left;++j)++result[std::abs(extra.at(j).second)];
    for(auto& [id,amt]:result)if(row.value<0&&fault!=4)amt=-amt;
    return result;
}
Split recount(const Ticket& row){
    int total=0;
    for(auto e:row.weights)total+=e.second;
    if(total==0)return {};
    auto weight=[&](int owner){
        int sum=0;
        for(auto e:row.weights)if(e.first==owner)sum+=e.second;
        return sum;
    };
    set<int> owners;
    for(auto e:row.weights)owners.insert(e.first);
    auto mul=[&](int owner){return weight(owner)*std::abs(row.value);};
    int left=std::abs(row.value);
    for(auto k:owners)left-=mul(k)/total;
    Split result;
    for(int k:owners){
        int rank=0;
        for(int other:owners){
            int d=(mul(other)%total)-(mul(k)%total);
            rank+=int(d>0||(d==0&&other<k));
        }
        result[k]=(mul(k)/total+int(rank<left))*(row.value<0?-1:1);
    }
    return result;
}
Json report(const vector<Ticket>& data,int fault=0){
    map<int,Ticket> chosen;
    for(const auto& e:data)if(fault==5||!chosen.count(e.batch)||chosen.at(e.batch).version<e.version)chosen[e.batch]=e;
    string ledger="batch,owner,units\n";
    map<int,std::array<int,3>> balance;
    Json voids=arr();
    for(auto& [id,rec]:chosen){
        auto split=apportion(rec,fault);
        if(!fault){
            auto win=std::max_element(data.begin(),data.end(),[&](const auto& a,const auto& b){
                return (a.batch==id?a.version:-1)<(b.batch==id?b.version:-1);
            });
            require(win!=data.end()&&win->version==rec.version&&split==recount(*win),"split-oracle-disagrees");
        }
        if(split.empty()){voids.push_back(id);continue;}
        int total=0;
        for(auto [owner,units]:split){
            if(fault==6&&!units)continue;
            total+=units;
            auto& account=balance[owner];
            ++account[0];account[1]+=units;account[2]+=std::abs(units);
            ledger+=to_string(id)+","+to_string(owner)+","+to_string(units)+"\n";
        }
        require(fault||total==rec.value,"units-lost");
    }
    Json owners=arr();
    for(auto& [id,s]:balance)owners.push_back(Json::array({id,s[0],s[1],s[2]}));
    return Json{{"ledger.csv",ledger},{"accounts.json",owners.dump()},{"void.json",voids.dump()}};
}
}
Case harvest(unsigned seed){
    Case t;t.id="harvest";
    t.request="Reconcile the shared storage credits after a delayed import of corrections. Produce a final allocation ledger plus an owner statement and a list of cancelled batches. Retain the sign of a debit.";
    t.update="The latest version replaces the entire previous batch, even when it contains no shares. Duplicate owner entries in a version must be combined before rounding. Keep zero allocations for every participating owner.";
    t.contract=R"(Read tickets.json. Each record is [batch,version,units,shares]. Batch IDs, versions, owner IDs and weights are positive integers. Units are signed integers, including zero. The order of records is arbitrary. Each batch has one winning version with the greatest version number. Only this record counts. Its shares are [owner,weight] pairs. An empty share list cancels the batch entirely.
For each surviving batch allocate the absolute number of units in proportion to each owner's combined weight. Give everyone the integer part of their exact share, then one extra unit each to the largest fractional remainders until none remain. Break remainder ties by smaller numeric owner ID. Apply the original sign to each allocated integer at the end. Use exact integer arithmetic throughout.
Write ledger.csv with header batch,owner,units and a line per final batch and owner in ascending numeric batch then owner order. Use base ten, no padding, no spaces, LF after every line including the last. Write accounts.json as an array of [owner,batchCount,netUnits,grossUnits] rows, ascending by numeric owner ID. Include every owner appearing in at least one final ledger line. Count distinct surviving batches even when the owner receives zero. Net is the signed sum, gross the sum of absolute allocations. Write void.json as the sorted numeric array of cancelled batch IDs.)";
    Draw r(seed^0xce5102abu);
    vector<Ticket> data={{1,1,1,{{30,1},{5,1},{5,1},{30,1}}},{2,2,-13,{{43,2},{1,1}}},
        {2,1,100,{{1,1}}},{3,1,25,{{13,4}}},{3,2,0,{}},{4,1,0,{{8,1},{30,1}}}};
    for(int b=5;b<=391;++b){
        int revisions=1+r.below(5);
        for(int j=1;j<=revisions;++j){
            Ticket v{b,2*j+1,r.below(21001)-10500,{}};
            int n=(r.below(16)==1)?0:2+r.below(9);
            for(int k=0;k<n;++k){
                int owner=k==2&&b%3==0?v.weights[0].first:r.below(52)+1;
                v.weights.emplace_back(owner,1+r.below(23));
            }
            data.push_back(v);
        }
    }
    r.mix(data);
    Json records=arr();
    for(auto& row:data)records.push_back(Json::array({row.batch,row.version,row.value,row.weights}));
    t.input("tickets.json",records);
    t.outputs={{"ledger.csv","text"},{"accounts.json","json"},{"void.json","json"}};
    t.open=Json::array({test("csv","SELECT instr("+from("ledger.csv")+",'batch,owner,units'||char(10))=1"),
        test("accounts","SELECT json_array_length("+from("accounts.json")+")>0"),
        test("cancellations","SELECT json_type("+from("void.json")+")='array'")});
    auto truth=report(data);
    t.solutions={truth};
    t.audit=Json::array({equal_to("ledger","ledger.csv",truth.at("ledger.csv")),
        equal_to("totals","accounts.json",parse(text(truth,"accounts.json"))),
        equal_to("cancelled","void.json",parse(text(truth,"void.json")))});
    int f=0;
    for(const string label:{"overwrite-duplicate","reverse-tie","drop-remainder","no-debit","last-import-wins","suppress-zero"})
        t.mutate(label,report(data,++f));
    auto owner=parse(text(truth,"accounts.json"));owner[0][3]=owner[0][3].get<int>()+1;
    auto bad=truth;bad["accounts.json"]=owner.dump();t.mutate("inconsistent-owner",bad);
    auto ledger=text(truth,"ledger.csv");
    t.scale={{"versions",records.size()},{"batches",391},{"ledgerRows",std::count(ledger.begin(),ledger.end(),'\n')-1},
             {"cancelled",parse(text(truth,"void.json")).size()}};
    return t;
}
}
