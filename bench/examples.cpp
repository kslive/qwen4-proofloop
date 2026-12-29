// Optional sample adapters. None of their predicates or reference values
// are included in the instructions constructed by the runtime.
#include "engine.hpp"
namespace proof {
namespace {
bool safe_number(const Json& value){
    return value.is_number_integer()&&value>=-9007199254740991LL&&value<=9007199254740991LL;
}
bool table(const Json& data,size_t n){
    if(!data.is_array()||data.empty())return false;
    set<string> ids;
    for(const auto& row:data){
        if(!row.is_array()||row.size()!=n||!row[0].is_string()||!ids.insert(str(row[0])).second)return false;
        for(size_t i=1;i<n;i++)if(!safe_number(row[i]))return false;
    }
    return true;
}
Json identifiers(const Json& rows){
    auto result=arr();
    for(const auto& row:rows)result.push_back(row.at(0));
    std::sort(result.begin(),result.end());
    return result;
}
vector<bool> postcards(const Json& files,bool audit){
    auto v=parse(text(files,"manifest.json"));
    auto ids=arr();bool numeric=v.is_object(),shape=numeric;
    if(v.is_object())for(const auto& a:v){
        if(!a.is_array()){shape=false;numeric=false;continue;}
        for(const auto& id:a){ids.push_back(id);numeric&=safe_number(id);}
    }
    if(!audit)return {shape&&exactly(v,{"East","South"}),numeric,ids.size()==3};
    std::sort(ids.begin(),ids.end());
    return {same(v,parse(R"({"East":[34,10],"South":[25]})")),numeric&&ids==Json::array({10,25,34}),exactly(files,{"manifest.json"})};
}
Json folio_reference(const Json& inputs){
    map<string,Json> left,right;
    for(const auto& row:parse(text(inputs,"licenses.json")))left[text(row,"id")]=row;
    for(const auto& row:parse(text(inputs,"recordings.json"))){
        auto key=text(row,"key");
        if(!flag(row,"text")||num(row,"noise")>5)continue;
        if(!right.count(key)||num(row,"noise")<num(right[key],"noise")||
            (num(row,"noise")==num(right[key],"noise")&&num(row,"take")>num(right[key],"take")))right[key]=row;
    }
    Json x=arr(),y=arr(),z=arr();i64 total=0;
    for(const auto& [key,v]:left)if(flag(v,"clear")&&text(v,"language")!="no"){
        x.push_back(Json::array({key,v.at("minutes")}));
        if(right.contains(key)){
            z.push_back(Json::array({key,right[key]["take"],v.at("minutes")}));
            total+=num(v,"minutes");
        }
    }
    for(const auto& [key,v]:right)y.push_back(Json::array({key,v.at("take")}));
    std::sort(z.begin(),z.end(),[](auto& a,auto& b){return a[2]==b[2]?a[0]<b[0]:a[2]<b[2];});
    return Json::array({x,y,Json{{"program",z},{"total",total}}});
}
vector<bool> folio(const Json& files,const Json& inputs,bool audit){
    auto x=parse(text(files,"rights.json")),y=parse(text(files,"sound.json")),z=parse(text(files,"release.json"));
    const auto& program=field(z,"program");
    bool a=table(x,2),b=table(y,2),c=table(program,3)&&safe_number(field(z,"total"))&&exactly(z,{"program","total"});
    if(!audit){
        bool joined=a&&b&&c;
        long double total=0;
        if(c)for(const auto& row:program){
            joined&=contains(x,Json::array({row[0],row[2]}))&&contains(y,Json::array({row[0],row[1]}));
            total+=row[2].get<i64>();
        }
        return {a,b,c,joined,c&&total==num(z,"total")};
    }
    auto r=folio_reference(inputs);
    return {a&&identifiers(x)==identifiers(r[0]),same(x,r[0]),b&&identifiers(y)==identifiers(r[1]),same(y,r[1]),
        c&&identifiers(program)==identifiers(r[2]["program"]),same(program,r[2]["program"]),
        same(field(z,"total"),r[2]["total"]),a&&b&&c&&files.size()==3};
}
Json estuary(const Environment& env,const Json& doc,const string& spec,const Json& files,bool audit){
    Json results=obj(),shape=arr();
    size_t count=0,passed=0;
    string note;
    auto start=Tick::now();
    for(const auto& group:doc.at(audit?"hidden":"visible")){
        auto id=text(group,"id");
        auto source=files;
        if(has(group,"driver"))source.at("src/main.mjs")=group.at("driver");
        Json inputs=arr();
        const auto& tests=group.at("cases");
        for(const auto& item:tests)inputs.push_back(item.at("input"));
        auto run=run_cases(env,"js",source,inputs);
        size_t hits=0;
        string why;
        if(flag(run,"ok")){
            for(size_t i=0;i<tests.size();i++){
                const auto& expected=tests.at(i).at("expected");
                const auto& observed=run.at("outputs").at(i);
                if(same(expected,observed))++hits;
                else if(!audit&&why.empty())why=compare_case(expected,observed).dump()+" input "+clip(inputs.at(i).dump(),600);
            }
        }else if(!audit)why=text(run,"error");
        results[id]=hits==tests.size();passed+=hits;count+=tests.size();
        shape.push_back(Json::array({id,hits,tests.size(),run.at("stage")}));
        if(!audit)note+=id+" "+std::to_string(hits)+"/"+std::to_string(tests.size())+" "+why+"\n";
    }
    auto receipt=open_receipt(spec,files,results,audit);
    receipt["count"]=count;receipt["passed"]=passed;receipt["shape"]=shape;receipt["ms"]=elapsed(start);
    if(!audit)receipt["note"]=note;
    return receipt;
}
}
vector<string> catalog(const Environment& env){
    vector<string> names{"postcards","folio","estuary"};
    for(const auto& it:fs::directory_iterator(env.root/"fixtures")){
        if(it.path().extension()==".json"&&it.is_regular_file()&&!it.is_symlink())names.push_back(it.path().stem().string());
    }
    std::sort(names.begin(),names.end());
    return names;
}
Project example(const Environment& env,const string& name){
    if(name!="postcards"&&name!="folio"&&name!="estuary")return load_fixture(env,name);
    auto doc=read_json(env.root/"examples"/(name+".json"));
    require(text(doc,"format")=="proofloop/example-2"&&flag(doc,"synthetic")&&text(doc,"id")==name,"invalid-sample");
    Project p;
    auto& b=p.brief;
    b.id=name;b.stack=name=="estuary"?"js":"artifact";b.request=text(doc,"request");b.update=text(doc,"update");b.contract=text(doc,"contract");
    b.files=doc.at("initial");b.inputs=doc.at("inputs");
    for(auto& path:keys(b.files)){safe_path(path);b.outputs[path]=p.code()?"source":"json";}
    b.validate(b.files);
    p.required=doc.at("open");p.final_checks=doc.at("held");p.spec=p.origin=fingerprint(doc);p.kind="example";
    p.checker=[env,spec=p.spec,name,doc](const Json& files,bool audit){
        if(name=="estuary")return estuary(env,doc,spec,files,audit);
        auto flags=name=="folio"?folio(files,doc.at("inputs"),audit):postcards(files,audit);
        Json results=obj();string note;
        const auto& names=doc.at(audit?"held":"open");
        require(flags.size()==names.size(),"mismatched-sample-checks");
        for(size_t i=0;i<flags.size();i++){
            const auto& key=str(names[i]);
            results[key]=bool(flags[i]);note+=key+(flags[i]?" OK\n":" FAIL\n");
        }
        auto receipt=open_receipt(spec,files,results,audit);
        if(!audit)receipt["note"]=note;
        return receipt;
    };
    return p;
}
Json demo(const Environment& env){
    auto p=example(env,"postcards");
    auto dir=fs::temp_directory_path()/("proofloop-demo-"+random_id());
    private_dir(dir);
    try{
        const auto script=parse(R"([
            ["author",{"read":"*"}],
            ["designer",{"criteria":["Only open orders"],"risks":["Ordering"],"checks":["Compare IDs with the ledger"]}],
            ["author",{"done":"Ready"}],
            ["repair",{"changes":[{"path":"manifest.json","content":{"East":[34,10],"South":[25]}}],"run":true}],
            ["check",{"verdict":"pass","evidence":"All open orders are in ledger order."}],
            ["author",{"done":"Saved locally without dispatch."}]
        ])");
        size_t next=0;
        Inference fake;
        fake.ask=[&](const Json& q){
            const auto& event=script.at(next++);
            require(event[0]==q.at("role"),"unexpected-demo-transition");
            return Json{{"model",model},{"role",event[0]},{"effort",q.at("effort")},{"text",event[1].dump()},
                {"finish","stop"},{"tokens",1},{"ms",0}};
        };
        Options opts;opts.pin="offline";
        auto t=play(env,p,dir,opts,fake);
        auto v=grade(env,p,dir,opts);
        Json actions=arr();for(const auto& event:t.at("events"))actions.push_back(event.at("kind"));
        require(next==script.size()&&text(v.at("gate"),"action")=="accept"&&num(v.at("hidden"),"passed")==3,"demo-failed");
        Json result={{"mode","scripted offline demonstration"},{"actions",actions},{"checks",3},{"gate",v.at("gate")},{"files",t.at("files")}};
        fs::remove_all(dir);
        return result;
    }catch(...){fs::remove_all(dir);throw;}
}
} // namespace proof
