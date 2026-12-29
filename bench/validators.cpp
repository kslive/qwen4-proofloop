// Offline evaluation for the frozen fixture collection. No model or runtime prompt code.
#include "project.hpp"
#include <charconv>
#include <regex>
#include <sstream>
#include <tuple>

namespace proof {
namespace {
vector<string> split(const string& s,char sep){
    vector<string> fields;
    size_t i=0;
    for(;;){
        auto next=s.find(sep,i);
        fields.emplace_back(s.substr(i,next-i));
        if(next==string::npos)break;
        i=next+1;
    }
    return fields;
}
int integer(const string& s){
    int n=0;
    auto result=std::from_chars(s.data(),s.data()+s.size(),n);
    require(!s.empty()&&result.ec==std::errc{}&&result.ptr==s.data()+s.size(),"expected-integer");
    return n;
}
bool decimal(const string& s){return !s.empty()&&s.find_first_not_of("0123456789")==string::npos&&integer(s)<=1000;}
bool letters(const string& s){return !s.empty()&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")==string::npos;}
bool alpha_num(const string& s){return !s.empty()&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")==string::npos;}
bool code_inputs(const string& name,const Json& sample){
    if(name=="archipelago"){
        if(!sample.is_array())return false;
        map<std::pair<string,i64>,Json> events;
        for(const auto& seq:sample){
            if(!seq.is_array())return false;
            for(const auto& e:seq){
                if(!field(e,"t").is_number_integer()||num(e,"t")<0||num(e,"t")>9007199254740991LL||
                   !std::regex_match(text(e,"id"),std::regex("[a-z][a-z0-9]*"))||!field(e,"remove").is_boolean()||
                   !field(e,"label").is_string()||!field(e,"sender").is_string()||!has(e,"after")||
                   (!e["after"].is_null()&&!e["after"].is_string()))return false;
                auto [it,ok]=events.emplace(std::make_pair(text(e,"sender"),num(e,"t")),e);
                if(!ok&&!same(it->second,e))return false;
            }
        }
    }else if(name=="gallery"){
        const auto& initial=sample.at("init");
        if(!initial.at("rows").is_array()||!initial.at("album").is_string()||
            num(initial,"delay")<=0||num(initial,"delay")>10000||!sample.at("ops").is_array())return false;
        for(const auto& op:sample.at("ops")){
            static const set<string> valid{"tick","props","press","double"};
            if(!op.is_array()||op.empty()||!valid.count(str(op.at(0))))return false;
        }
    }else if(name=="riverbed"||name=="terminus"){
        map<string,string> seen;
        set<string> keys;
        for(const auto& cmd:sample){
            auto a=split(str(cmd),' ');
            if(a.size()<3)return false;
            if(name=="riverbed"){
                if(!letters(a[1])||a.size()<4)return false;
                for(size_t i=2;i<a.size();i++){auto val=integer(a[i]);if(val< -1000||val>1000)return false;}
                if(integer(a[2])<0||integer(a[3])<0)return false;
                if(a[0]=="range"){
                    if(a.size()!=5||integer(a[2])>=integer(a[3])||integer(a[4])<1)return false;
                }else if(a[0]=="put"){
                    if(a.size()!=5)return false;
                    auto key=a[1]+":"+a[2]+":"+a[3];
                    if(seen.count(key)&&seen[key]!=str(cmd))return false;
                    seen[key]=str(cmd);
                }else if(a[0]!="erase"||a.size()!=4)return false;
            }else{
                if(!alpha_num(a[1]))return false;
                if(a[0]=="ask"){
                    if(a.size()!=6||!alpha_num(a[2])||!decimal(a[3])||!decimal(a[4])||!decimal(a[5]))return false;
                    continue;
                }
                if(!decimal(a[2]))return false;
                if(a[0]=="cancel"){if(a.size()!=3)return false;continue;}
                if(a[0]!="trip"||a.size()!=9||!alpha_num(a[3])||!alpha_num(a[4])||!alpha_num(a[8])||
                    !decimal(a[5])||!decimal(a[6])||!decimal(a[7])||integer(a[5])>=integer(a[6]))return false;
                keys.insert(a[1]);
                string key=a[1]+":"+std::to_string(integer(a[2]));
                if(keys.size()>16||(seen.count(key)&&seen[key]!=str(cmd)))return false;
                seen[key]=str(cmd);
            }
        }
    }
    return true;
}
Json decoded(const Json& f){
    Json object=obj();
    for(const auto& [p,x]:f.items())object[p]=p.ends_with(".json")?parse(str(x)):x;
    return object;
}
Json ids(const Json& values){
    require(values.is_array(),"expected-rows");
    Json result=arr();
    for(const auto& row:values)result.push_back(row.at(0));
    return result;
}
Json flat(const Json& values){
    Json result=arr();
    for(const auto& seq:values){
        require(seq.is_array(),"expected-array");
        for(const auto& k:seq)result.push_back(k);
    }
    return result;
}
Json sorted(Json a){
    std::sort(a.begin(),a.end());return a;
}
bool board(const string& name,size_t index,bool final,const Json& docs,const Json& files){
    using std::string;
    const auto& work=docs.at("docs/jobs.json");
    const auto& table=files.at("schedule.json");
    const auto& manifest=files.at("manifest.json");
    auto csv=trim(text(files,"plan.csv"));
    require(table.is_array(),"invalid-schedule");
    if((!final&&index==0)||(final&&name=="jobs")){
        Json expected=arr();for(const auto& job:work)expected.push_back(job.at("id"));
        if(!same(sorted(ids(table)),sorted(expected)))return false;
        if(final)return true;
    }
    auto job=[&](const Json& id)->const Json&{
        for(const auto& w:work)if(w.at("id")==id)return w;
        throw Error("unknown-job");
    };
    auto overlap=[](i64 a,i64 b,i64 c,i64 d){return a<d&&c<b;};
    if(final&&name=="jobs")return false;
    i64 finish=0;
    string expected="id,start,end,room";
    vector<std::tuple<i64,string,i64>> order;
    bool valid=true,precedes=true,rooms=true,teams=true,free=true,unblocked=true;
    for(const auto& r:table){
        require(r.is_array()&&r.size()>=3&&r.at(1).is_number_integer()&&r.at(2).is_number_integer(),"invalid-interval");
        const auto& j=job(r.at(0));
        auto a=r[1].get<i64>(),b=r[2].get<i64>();
        require(a>=-1000000000&&a<=1000000000&&b>=-1000000000&&b<=1000000000,"invalid-time");
        const string& id=str(r[0]);
        valid&=a>=0&&b-a==num(j,"time")&&r.size()==3;
        order.emplace_back(a,id,b);
        finish=std::max(finish,b);
        const auto& team=text(j,"team");const auto& room=text(j,"room");
        free&=(a>=0&&b<=20&&((team=="A"&&(b<=8||a>=9))||team=="B"||(team=="C"&&(b<=7||a>=11))));
        unblocked&=!(room=="studio"&&overlap(a,b,12,13))&&!(room=="bench"&&overlap(a,b,7,9))&&!(room=="shed"&&overlap(a,b,4,6));
        expected+="\n"+id+","+std::to_string(a)+","+std::to_string(b)+","+room;
        for(const auto& other:table){
            const auto& next=job(other.at(0));
            if(r[0]==other[0])continue;
            if(overlap(a,b,other.at(1).get<i64>(),other.at(2).get<i64>())){
                rooms&=room!=text(next,"room");teams&=team!=text(next,"team");
            }
        }
        for(const auto& dep:j.at("needs")){
            auto it=std::find_if(table.begin(),table.end(),[&](const auto& y){return y.at(0)==dep;});
            precedes&=it!=table.end()&&it->at(2)<=a;
        }
    }
    bool by_time=std::is_sorted(order.begin(),order.end());
    std::sort(order.begin(),order.end());
    Json groups={{"A",arr()},{"B",arr()},{"C",arr()}};
    i64 due=0;
    for(const auto& [a,id,b]:order){
        (void)b;
        const auto& entry=job(id);
        groups[text(entry,"team")].push_back(id);due=std::max(due,a+num(entry,"time"));
    }
    bool fields=same(manifest,Json{{"finish",due},{"teams",groups}});
    if(!final){
        if(index==0)return valid;
        if(index==1)return precedes;
        if(index==2)return rooms&&teams;
        if(index==3)return finish<=18;
        return fields&&by_time&&split(csv,'\n').size()==8&&csv.starts_with("id,start,end,room\n");
    }
    map<string,bool> checks{{"intervals",valid},{"topology",precedes},{"spaces",rooms},{"crew",teams},{"work-time",free},
        {"blocked-rooms",unblocked},{"finish",finish<=18},{"rows",by_time},{"index",fields},{"csv",csv==expected}};
    return checks.at(name);
}

bool canopy(const string& key,const Json& files,const Json& gold){
    const auto& p=files.at("profiles.json");const auto& ref=gold.at("profiles.json");
    const auto& r=files.at("batches.json");const auto& b=files.at("backout.json");
    auto names=sorted(keys(ref));
    if(key=="profiles")return p.is_object()&&same(sorted(keys(p)),names);
    if(key=="coverage")return same(sorted(flat(r)),names);
    if(key=="reversible"){auto order=flat(r);std::reverse(order.begin(),order.end());return same(order,ids(b));}
    if(key=="zero")return p.at("m1").at("period")==0;
    if(key=="explicit")return p.at("m2").at("alert")==false&&p.at("m8").at("tiles").is_array()&&p.at("m8").at("tiles").empty();
    if(key=="paused")return !has(p,"m3")&&!contains(flat(r),"m3")&&!contains(ids(b),"m3");
    if(key=="batch")return same(r,gold.at("batches.json"));
    if(key=="rollback")return same(b,gold.at("backout.json"));
    if(key=="same")return same(p,ref);
    for(const auto& [id,expected]:ref.items()){
        const auto& row=p.at(id);
        if(key=="types"){
            if(!row.at("style").is_string()||!row.at("period").is_number_integer()||!row.at("tiles").is_array()||!row.at("alert").is_boolean())return false;
        }else if(key=="fields"){
            if(!same(sorted(keys(row)),sorted(keys(expected))))return false;
        }else{
            string f=key=="alerts"?"alert":key;
            if(!same(row.at(f),expected.at(f)))return false;
        }
    }
    return true;
}
bool portage(const string& key,const Json& files,const Json& gold){
    const auto& a=files.at("inventory.json");const auto& ref=gold.at("inventory.json");
    const auto& hand=files.at("handoff.json");const auto& next=gold.at("handoff.json");
    const auto& counters=files.at("counters.json");
    if(key=="coverage")return same(ids(a),ids(ref));
    if(key=="denominator")return counters.at("requested")==12&&counters.at("eligible")==9;
    if(key=="nonoverlap"){
        set<string> names;for(const auto& id:flat(hand))if(!names.insert(str(id)).second)return false;
        return true;
    }
    if(key=="attempts"){
        if(!a.is_array())return false;
        for(const auto& row:a)if(!row.is_array()||row.size()!=3||!row[1].is_string()||(!row[2].is_null()&&!row[2].is_string()))return false;
        return true;
    }
    auto states=[&](const string& state){
        auto filter=[&](const Json& data){
            require(data.is_array(),"expected-rows");Json result=arr();
            for(const auto& x:data)if(x.at(1)==state)result.push_back(x);
            return result;
        };
        return same(filter(a),filter(ref));
    };
    static const map<string,string> groups{{"approved","ready"},{"uncertain","inspect"},{"old","queue"},{"dead","error"},{"reverted","reverted"}};
    static const map<string,string> queues{{"nonew","apply"},{"skiplist","hold"},{"escalated","investigate"},{"recheck","inspect"}};
    if(groups.count(key))return states(groups.at(key));
    if(queues.count(key))return same(hand.at(queues.at(key)),next.at(queues.at(key)));
    if(key=="skip")return states("unsupported")&&states("excluded")&&states("offline");
    if(key=="handoff")return same(hand,next);
    if(key=="totals")return same(counters,gold.at("counters.json"));
    if(key=="all")return same(a,ref);
    return false;
}
bool mosaic(string name,size_t index,bool final,const Json& files,const Json& gold){
    if(!final)name=vector<string>{"table","active","consistent","exceptions-format"}.at(index);
    const auto& totals=files.at("totals.json");const auto& log=files.at("notes.json");
    if(name=="summary")return same(totals,gold.at("totals.json"));
    if(name=="exceptions")return same(log,gold.at("notes.json"));
    if(name=="exceptions-format")return log.at("ignored").is_array()&&log.at("cancelled").is_array()&&log.at("clipped").is_array();
    if(name.starts_with("value-"))return totals.at("categories").at(name.substr(6))==gold.at("totals.json").at("categories").at(name.substr(6));
    auto rows=split(trim(text(files,"register.csv")),'\n');
    auto expected=split(trim(text(gold,"register.csv")),'\n');
    if(name=="table"){
        if(rows.empty()||rows[0]!="key,category,quantity,amount")return false;
        for(size_t i=1;i<rows.size();i++){
            auto a=split(rows[i],',');
            if(a.size()!=4||std::to_string(integer(a[2]))!=a[2]||std::to_string(integer(a[3]))!=a[3])return false;
        }
        return true;
    }
    if(name=="active"){
        if(rows.size()!=expected.size())return false;
        for(size_t i=1;i<rows.size();i++)if(split(rows[i],',')[0]!=split(expected[i],',')[0])return false;
        return true;
    }
    if(name=="consistent"){
        map<string,i64> groups{{"amber",0},{"blue",0},{"green",0}};
        for(size_t i=1;i<rows.size();i++){
            auto a=split(rows[i],',');
            if(a.size()!=4)return false;
            if(groups.count(a[1]))groups[a[1]]+=integer(a[3]);
        }
        return same(groups,totals.at("categories"))&&groups["amber"]+groups["blue"]+groups["green"]==totals.at("total");
    }
    if(name.starts_with("row-")){
        for(size_t i=1;i<rows.size();i++)if(rows[i].starts_with(name.substr(4)+","))
            return std::find(expected.begin(),expected.end(),rows[i])!=expected.end();
    }
    return false;
}
}
bool valid_sample(const string& id,const Json& x){
    try{return code_inputs(id,x);}catch(const std::exception&){return false;}
}
Json score_documents(const string& id,const Json& docs,const Json& values,const Json& reference,const Json& names,bool final){
    Json result=obj();
    const auto files=decoded(values),gold=decoded(reference),inputs=decoded(docs);
    for(size_t i=0;i<names.size();++i){
        const auto& key=str(names[i]);
        bool ok=false;
        try{
            if(id=="boardwalk")ok=board(key,i,final,inputs,files);
            if(id=="canopy")ok=canopy(key,files,gold);
            if(id=="portage")ok=portage(key,files,gold);
            if(id=="mosaic")ok=mosaic(key,i,final,files,gold);
        }catch(const std::exception&){ok=false;}
        result[key]=ok;
    }
    return result;
}
} // namespace proof
