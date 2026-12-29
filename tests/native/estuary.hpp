// Frozen scheduling corpus, rebuilt without the application under test.
// A single deterministic draw supplies component and full integration cases.
#pragma once
#include "project.hpp"
#include <tuple>
namespace schedule {
using namespace proof;
Json draw(std::uint32_t seed,int n,bool wide){
    auto roll=[&](int limit){seed=seed*1664525u+1013904223u;return int((seed>>8u)%unsigned(limit));};
    const std::array<string,6> names={"B","K10","K2","A","T5","D"};
    Json events=arr(),jobs=arr();
    for(int i=0;i<n;++i){
        int l=roll(191)-60;
        events.push_back({names[roll(5)],l,l+roll(52)-3,roll(5)>1});
        int t=roll(197)-57;
        string key="E"+std::to_string(roll(std::max(5,int(n*.68))));
        jobs.push_back({key,roll(6),names[roll(6)],t,t+roll(59),roll(18)-1,roll(7)-2,roll(6)==0});
    }
    if(wide){
        events.push_back({"K2",-1000000000,1000000000,true});
        events.push_back({"K2",-20,29,false});
        events.push_back({"B",-10,52,false});
    }
    return {{"events",events},{"revisions",jobs}};
}
using Span=std::tuple<string,int,int>;
using Ranges=vector<Span>;
Ranges windows(const Json& rows){
    map<string,set<int>> bounds;
    for(const auto& r:rows)if(r[1]<r[2]){
        auto& edges=bounds[str(r[0])];edges.insert(r[1].get<int>());edges.insert(r[2].get<int>());
    }
    Ranges result;
    for(auto& [key,edges]:bounds){
        for(auto it=std::next(edges.begin());it!=edges.end();++it){
            int a=*std::prev(it),b=*it;
            auto last=std::find_if(rows.rbegin(),rows.rend(),[&](const auto& r){return r[0]==key&&r[1]<=a&&r[2]>=b;});
            if(last==rows.rend()||(*last)[3]!=true)continue;
            if(!result.empty()&&std::get<0>(result.back())==key&&std::get<2>(result.back())==a)std::get<2>(result.back())=b;
            else result.emplace_back(key,a,b);
        }
    }
    return result;
}
Json queue(const Json& rows){
    map<string,Json> best;
    for(const auto& r:rows){
        auto& old=best[str(r[0])];
        if(old.is_null()||old[1]<=r[1])old=r;
    }
    Json jobs=arr();
    for(const auto& [id,row]:best)
        if(row[7]==false&&row[5]>0&&row[4].get<int>()-row[3].get<int>()>=row[5].get<int>())jobs.push_back(row);
    std::sort(jobs.begin(),jobs.end(),[](const auto& a,const auto& b){
        return a[6]!=b[6]?a[6]>b[6]:a[4]!=b[4]?a[4]<b[4]:a[0]<b[0];});
    return jobs;
}
Json reference(const Json& input){
    auto free=windows(input.at("events"));
    Json orders=queue(input.at("revisions")),visits=arr(),waiting=arr();
    for(const auto& v:orders){
        int earliest=v[3],deadline=v[4],duration=v[5];
        bool planned=false;
        for(size_t i=0;i<free.size();++i){
            auto [key,l,r]=free[i];
            int a=std::max(l,earliest),b=a+duration;
            if(key!=str(v[2])||b>deadline||b>r)continue;
            visits.push_back({v[0],key,a,b});
            free.erase(free.begin()+i);
            if(b<r)free.insert(free.begin()+i,Span{key,b,r});
            if(l<a)free.insert(free.begin()+i,Span{key,l,a});
            planned=true;break;
        }
        if(!planned)waiting.push_back(v[0]);
    }
    return {{"visits",visits},{"waiting",waiting},{"free",free}};
}
Json rebuild(const Json& original,unsigned seed){
    auto manifest=original;
    manifest["seed"]=seed;
    auto& hidden=manifest["hidden"];
    for(int i=0;i<24;i++){
        auto input=draw(seed+unsigned(i)*0x9e3779b9u,i==23?1250:10+i*3,i%8==0);
        auto index=i+6;
        hidden.at(0)["cases"].at(index)={{"input",input["events"]},{"expected",windows(input["events"])}};
        hidden.at(1)["cases"].at(index)={{"input",input["revisions"]},{"expected",queue(input["revisions"])}};
        hidden.at(2)["cases"].at(index)={{"input",input},{"expected",reference(input)}};
    }
    return manifest;
}
} // namespace schedule
