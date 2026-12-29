#include "engine.hpp"
#include <sstream>
namespace proof {
namespace {
string index_of(const Json& archived){
    std::ostringstream result;
    string prefix;
    i64 first=-1,last=-1;
    auto commit=[&](){
        if(first<0)return;
        result<<prefix<<"L"<<first;
        if(last>first)result<<"..L"<<last;
        prefix=", ";first=-1;
    };
    for(const auto& item:archived){
        const auto& id=str(item);
        if(id.size()>1&&id[0]=='L'&&id.find_first_not_of("0123456789",1)==string::npos){
            i64 n=std::stoll(id.substr(1));
            if(n!=last+1)commit();
            if(first<0)first=n;
            last=n;
        }else{commit();result<<prefix<<id;prefix=", ";}
    }
    commit();return result.str();
}
i64 cost(Json& t,const Inference& client,const string& body,bool measured){
    if(!measured||body.empty())return i64(body.size())+4;
    if(!has(t,"cache"))t["cache"]={{"items",obj()},{"hits",0},{"misses",0},{"evictions",0}};
    auto& cache=t["cache"];
    const auto key=sha(body);
    if(has(cache["items"],key)){
        cache["hits"]=num(cache,"hits")+1;
        return num(cache["items"],key)+4;
    }
    const auto tokens=client.count(body);
    require(tokens>0&&tokens<=i64(body.size())*8+32,"unreliable-token-count");
    cache["misses"]=num(cache,"misses")+1;
    if(cache["items"].size()>=8192){
        cache["items"].erase(cache["items"].begin());cache["evictions"]=num(cache,"evictions")+1;
    }
    cache["items"][key]=tokens;
    return tokens+4;
}
}
Question pack(const Environment& env,const Inference& client,Json& t,const string& system,const string& role,
              const string& base,const vector<Part>& parts,const string& tail,bool force){
    constexpr i64 reserve=window/10;
    string pinned=system+"\n"+base+"\n"+tail;
    i64 upper=static_cast<i64>(pinned.size())+516;
    for(const auto& part:parts)upper+=i64(part.body.size())+4;
    const bool encoded=client.count&&upper>window-reserve;
    const auto fixed=cost(t,client,pinned,encoded)+512;
    Json sections=arr(),identity=arr();
    for(const auto& p:parts){
        i64 n=cost(t,client,p.body,encoded);
        sections.push_back({{"id",p.key},{"priority",p.priority},{"cost",n}});
        identity.push_back(Json::array({p.key,sha(p.body)}));
    }
    auto bundle=env.tool("proofpack",{},Json{{"parts",sections},{"pinned",fixed},{"force",force},{"window",window},{"reserve",reserve}});
    set<string> live=bundle.at("live").get<set<string>>();
    string user=base;
    for(const auto& part:parts)if(live.count(part.key))user+="\n"+part.body;
    if(!bundle.at("archived").empty())user+="\nArchived items. Recall events with history or reopen files by name. "+index_of(bundle.at("archived"));
    if(!tail.empty())user+="\n"+tail;
    const auto final=cost(t,client,system+"\n"+user,encoded);
    require(final<=window-reserve,"context-needs-narrower-pages");
    bundle["live"]=live.size();bundle["method"]=encoded?"backend-tokenizer":"utf8-byte-bound";
    bundle["final"]=final;bundle["window"]=window;bundle["force"]=force;
    bundle["pinnedHash"]=sha(pinned);bundle["promptHash"]=sha(user);
    bundle["indexHash"]=fingerprint(identity);
    return {Json{{"role",role},{"system",system},{"user",user}},bundle};
}
Json stats(const Json& t){
    auto r=pick(t,{"arm","calls","tokens","edits","hash","testRuns","waiting","submitted","frozen","stop","updated","planOK","stalled","compactions","formatErrors","abandoned","spent"});
    Json passed=arr(),pending=arr();
    const auto& tests=field(t,"tests");
    bool valid=text(tests,"hash")==text(t,"hash")&&text(tests,"spec")==text(t,"spec")&&flag(tests,"sealed");
    for(const auto& key:field(t,"required")){
        bool ok=false;
        if(valid)for(const auto& q:field(tests,"checks")){
            if(flag(q,"ok")&&text(q,"id")==str(key)&&text(q,"hash")==text(t,"hash")&&text(q,"spec")==text(t,"spec"))ok=true;
        }
        (ok?passed:pending).push_back(key);
    }
    r["verified"]=valid&&pending.empty()&&!passed.empty();r["passed"]=passed;r["pending"]=pending;
    const auto& review=field(t,"review");
    if(text(review,"hash")==text(t,"hash")&&text(review,"spec")==text(t,"spec"))r["reviewed"]=text(review,"verdict");
    if(has(t,"cache"))r["cache"]=pick(t["cache"],{"hits","misses","evictions"});
    r["forecast"]=text(field(t,"forecast"),"outcome");r["revisions"]=field(t,"revisions").size();
    if(flag(t,"assurance")){
        r["evidence"]=pick(field(t,"coverage"),{"covered","required","decision"});
        r["certified"]=has(t,"coverage");
    }
    r["recoveries"]=field(t,"recoveries").size();
    r["inquiries"]=field(t,"inquiries").size();
    if(flag(t,"relations"))r["comparisons"]=relation_counts(t);
    r["dataFrames"]=frame_count(t);r["searches"]=field(t,"searches").size();
    size_t probes=0;
    for(const auto& item:field(t,"searches"))probes+=field(field(item,"isolation"),"attempts").size();
    if(const auto& active=field(field(t,"repairSearch"),"isolation");active.is_object()){
        auto tried=field(active,"attempts").size();
        probes+=tried;
        r["isolating"]={{"tried",tried},{"total",num(active,"total")},{"complete",flag(active,"complete")}};
    }
    r["sourceProbes"]=probes;
    if(has(t,"handoff"))r["strategy"]=text(t.at("handoff"),"goal");
    r["drafts"]=field(t,"drafts").size();r["adoptions"]=field(t,"adoptions").size();
    if(has(t,"candidate")){
        const auto& c=t.at("candidate");
        if(text(c,"base")==text(t,"hash")&&text(c,"spec")==text(t,"spec")&&
            flag(c,"updated")==flag(t,"updated")&&string_key(text(c,"id"))){
            Json summary=pick(field(c,"open"),{"passed","count","pass"});
            const auto& page=field(t,"trialView");
            if(text(page,"id")==text(c,"id"))summary["view"]=pick(page,{"start","end","total"});
            r["pendingTrial"]=std::move(summary);
        }
    }
    r["restores"]=field(t,"restores").size();r["delegations"]=field(t,"batches").size();
    if(!field(t,"events").empty())r["last"]=text(t.at("events").back(),"kind");
    return r;
}
void record(Json& state,const string& kind,const string& message){
    state["events"].push_back({{"kind",kind},{"call",num(state,"calls")},{"revision",text(state,"hash")},{"time",now()},{"note",message}});
}
string display_excerpt(const string& s,size_t start,size_t limit){
    require(start<=s.size(),"offset-exceeds-length");
    while(start>0&&start<s.size()&&(static_cast<unsigned char>(s[start])&192)==128)--start;
    string part=clip(string_view(s).substr(start),limit);
    const auto end=start+part.size();
    return "UTF-8 offsets "+std::to_string(start)+".."+std::to_string(end)+" of "+std::to_string(s.size())+"\n"+part;
}
} // namespace proof
