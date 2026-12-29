#include "project.hpp"
#include <unicode/ustring.h>
#include <unicode/unorm2.h>
#include <unicode/utf8.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>

namespace proof {
namespace {
bool slug(string_view s){
    return !s.empty()&&s.size()<=63&&s.front()!='-'&&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==string_view::npos;
}
void valid_text(string_view s){
    require(s.size()<=INT32_MAX&&s.find('\0')==string_view::npos,"expected-utf8-text");
    for(int32_t i=0;i<static_cast<int32_t>(s.size());){
        UChar32 c;
        U8_NEXT(s.data(),i,static_cast<int32_t>(s.size()),c);
        require(c>=0,"expected-utf8-text");
    }
}
string canonical_name(const string& name){
    UErrorCode status=U_ZERO_ERROR;
    vector<UChar> input(name.size()+1),folded((name.size()+1)*5),norm((name.size()+1)*10);
    int32_t n=0;
    u_strFromUTF8(input.data(),input.size(),&n,name.data(),name.size(),&status);
    n=u_strFoldCase(folded.data(),folded.size(),input.data(),n,U_FOLD_CASE_DEFAULT,&status);
    const auto* form=unorm2_getNFCInstance(&status);
    n=unorm2_normalize(form,folded.data(),n,norm.data(),norm.size(),&status);
    require(U_SUCCESS(status),"invalid-artifact-name");
    string out(norm.size()*4,0);
    int32_t used=0;
    u_strToUTF8(out.data(),out.size(),&used,norm.data(),n,&status);
    require(U_SUCCESS(status),"invalid-artifact-name");
    out.resize(used);
    return out;
}
struct Descriptor {
    int fd;
    explicit Descriptor(int n):fd(n){}
    ~Descriptor(){if(fd>=0)close(fd);}
    Descriptor(const Descriptor&)=delete;
};
class Reader {
    Descriptor parent;
    set<std::pair<dev_t,ino_t>> seen;
public:
    explicit Reader(const fs::path& directory):
        parent(open(directory.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC)){
        require(parent.fd>=0&&!fs::is_symlink(fs::symlink_status(directory)),"project-directory-required");
    }
    optional<string> load(const string& name,bool missing=false){
        safe_path(name);
        Descriptor current(dup(parent.fd));
        require(current.fd>=0,"invalid-project-directory");
        fs::path rel(name);
        for(auto it=rel.begin();it!=rel.end();++it){
            bool last=std::next(it)==rel.end();
            const auto part=it->string();
            const int next=openat(current.fd,part.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC|(last?0:O_DIRECTORY));
            if(next<0&&missing&&errno==ENOENT)return std::nullopt;
            require(next>=0,"missing-or-linked-artifact");
            close(current.fd);current.fd=next;
        }
        struct stat start{},end{};
        require(fstat(current.fd,&start)==0&&S_ISREG(start.st_mode)&&start.st_nlink==1&&
            start.st_size>=0&&size_t(start.st_size)<=64*MiB,"regular-file-required");
        require(seen.emplace(start.st_dev,start.st_ino).second,"file-alias");
        string result(size_t(start.st_size),0);
        for(size_t off=0;off<result.size();){
            auto n=read(current.fd,result.data()+off,result.size()-off);
            if(n<0&&errno==EINTR)continue;
            require(n>0,"file-changed-during-read");off+=size_t(n);
        }
        require(fstat(current.fd,&end)==0&&start.st_size==end.st_size&&end.st_nlink==1,"file-changed-during-read");
#ifdef __APPLE__
        require(start.st_mtimespec.tv_sec==end.st_mtimespec.tv_sec&&start.st_mtimespec.tv_nsec==end.st_mtimespec.tv_nsec&&
            start.st_ctimespec.tv_sec==end.st_ctimespec.tv_sec&&start.st_ctimespec.tv_nsec==end.st_ctimespec.tv_nsec,"file-changed-during-read");
#else
        require(start.st_mtim.tv_sec==end.st_mtim.tv_sec&&start.st_mtim.tv_nsec==end.st_mtim.tv_nsec&&
            start.st_ctim.tv_sec==end.st_ctim.tv_sec&&start.st_ctim.tv_nsec==end.st_ctim.tv_nsec,"file-changed-during-read");
#endif
        valid_text(result);
        return result;
    }
};
void check_paths(const vector<string>& all){
    set<string> names;
    for(const auto& name:all){
        safe_path(name);
        require(names.insert(canonical_name(name)).second,"file-alias");
    }
    for(const auto& name:names){
        for(size_t i=0;(i=name.find('/',i))!=string::npos;i++)
            require(!names.count(name.substr(0,i)),"nested-file-conflict");
    }
}
} // namespace
void safe_path(const string& p){
    require(!p.empty()&&p.size()<=1024&&p[0]!='/'&&p.back()!='/'&&p.find("//")==string::npos,"invalid-artifact-name");
    valid_text(p);
    for(unsigned char c:p)require(c>=32&&c!=127&&c!='\\'&&c!=':',"invalid-artifact-name");
    for(const auto& step:fs::path(p)){
        auto s=step.string();
        require(!s.empty()&&s.size()<=240&&s[0]!='.'&&s.back()!='.'&&s!="__proto__"&&s==trim(s),"unsafe-path-segment");
    }
}
Json Brief::metadata()const{
    return Json{{"id",id},{"stack",stack},{"request",request},{"update",update},{"contract",contract},{"outputs",outputs}};
}
string Brief::identity()const{return fingerprint(Json::array({"contract-2",metadata(),inputs,files}));}
void Brief::accept(const string& path,string_view value)const{
    require(has(outputs,path),"not-writable");
    valid_text(value);
    const auto& type=text(outputs,path);
    if(type=="json"){auto checked=parse(value,"expected-json");(void)checked;}
    else if(type=="source")validate_source(stack,path,value);
    else require(type=="text","unknown-format");
}
void Brief::validate(const Json& f)const{
    require(f.is_object()&&f.size()==outputs.size(),"output-count");
    for(const auto& [p,v]:f.items()){
        require(v.is_string(),"expected-file");
        accept(p,str(v));
    }
}
void input_shape(const string& stack,const Json& v){
    if(stack=="swift"||stack=="kt"||stack=="cpp"){
        require(v.is_array()&&!v.empty(),"expected-command-array");
        for(const auto& q:v)require(q.is_string()&&!str(q).empty()&&str(q).find_first_of("\t\r\n")==string::npos&&str(q).find('\0')==string::npos,"invalid-command");
    }else if(stack=="rn")require(field(v,"init").is_object()&&field(v,"ops").is_array(),"expected-interactions");
    else require(stack=="js","unsupported-project-stack");
}
Project load_project(const Environment& env,const fs::path& directory,bool brief){
    Reader root(directory);
    const auto manifest=brief?"brief.json":"proofloop.json";
    const auto doc=parse(root.load(manifest).value());
    require(only(doc,{"format","synthetic","id","request","update","contract","inputs","outputs","stack","checks","audit","probes"})&&
        text(doc,"format")==(brief?"proofloop/brief-1":"proofloop/1")&&flag(doc,"synthetic"),"expected-synthetic-project");
    require(!brief||(!has(doc,"checks")&&!has(doc,"audit")&&!has(doc,"probes")),"brief-with-operator-checks");
    Project p;
    auto& b=p.brief;
    b.id=text(doc,"id");b.request=text(doc,"request");b.update=text(doc,"update");b.contract=text(doc,"contract");
    if(brief&&!has(doc,"contract"))b.contract="Use the user request and named files. Do not invent missing facts.";
    b.stack=has(doc,"stack")?text(doc,"stack"):"artifact";
    require(slug(b.id)&&!trim(b.request).empty()&&!trim(b.contract).empty()&&(!has(doc,"update")||nonempty(doc["update"])),"invalid-project-brief");
    for(const auto* sentence:{&b.request,&b.update,&b.contract})valid_text(*sentence);
    require(b.stack=="artifact"||b.stack=="swift"||b.stack=="kt"||b.stack=="js"||b.stack=="rn"||b.stack=="cpp","unsupported-project-stack");
    b.outputs=field(doc,"outputs");
    require(field(doc,"inputs").is_array()&&b.outputs.is_object()&&!b.outputs.empty(),"explicit-files-required");
    vector<string> names{"proofloop.json","brief.json","assessment.json"};
    for(const auto& q:doc["inputs"])names.push_back(str(q));
    for(auto [name,type]:b.outputs.items()){
        names.push_back(name);
        require(p.code()?type=="source":type=="text"||type=="json","unsupported-output-kind");
    }
    check_paths(names);
    for(const auto& q:doc["inputs"])b.inputs[str(q)]=root.load(str(q)).value();
    for(const auto& [name,type]:b.outputs.items())
        b.files[name]=root.load(name,true).value_or(type=="json"?"null":"");
    b.validate(b.files);
    p.kind=brief?"brief":"project";
    p.origin=fingerprint(Json::array({doc,b.identity()}));
    if(!brief){
        if(has(doc,"probes"))p.define_probes(doc.at("probes"));
        p.visible=field(doc,"checks");p.hidden=field(doc,"audit");p.seal(env);
    }
    p.unchanged=[env,source=fs::absolute(directory),brief,origin=p.origin](){
        require(load_project(env,source,brief).origin==origin,"project-changed");
    };
    return p;
}

Json select(const Environment& env,const Brief& b,const Json& files,const string& sql){
    require(env.calculator,"calculator-unavailable");
    Json data=arr();
    for(const auto& [p,x]:b.inputs.items())data.push_back({{"path",p},{"content",x},{"writable",false}});
    for(const auto& [p,x]:files.items())data.push_back({{"path",p},{"content",x},{"writable",true}});
    return env.tool("proofquery",{},Json{{"sql",sql},{"files",std::move(data)}});
}
void Project::seal(const Environment& env){
    required=arr();final_checks=arr();
    for(bool final:{false,true}){
        const auto& group=final?hidden:visible;
        require(group.is_array()&&!group.empty(),"empty-verification");
        set<string> names;
        bool executable=false;
        for(const auto& item:group){
            string id=text(item,"id");
            require(slug(id)&&names.insert(id).second,"unique-check-names-required");
            auto& target=final?final_checks:required;
            target.push_back(final?"holdout-"+std::to_string(target.size()+1):id);
            if(exactly(item,{"id","path","equals"})){
                const auto& name=text(item,"path");
                require(has(brief.outputs,name)&&(brief.outputs[name]=="json"||item["equals"].is_string()),"invalid-exact-check");
            }else if(code()&&exactly(item,{"id","cases"})){
                const auto& cases=item["cases"];
                require(cases.is_array()&&!cases.empty(),"empty-cases");
                for(const auto& test:cases){
                    require(exactly(test,{"input","expected"}),"invalid-test");
                    input_shape(brief.stack,test["input"]);
                    if(brief.stack=="cpp"){
                        const auto& expected=test["expected"];
                        require(expected.is_array()&&std::all_of(expected.begin(),expected.end(),
                            [](const Json& j){return j.is_string();}),"expected-an-array-of-answer-strings");
                    }
                }
                executable=true;
            }else if(!code()&&exactly(item,{"id","sql"})){
                require(env.calculator&&nonempty(item["sql"]),"requires-valid-calculator");
            }else throw Error("unsupported-validation");
        }
        require(!code()||executable,"code-needs-runnable-cases");
    }
    spec=fingerprint(Json::array({kind,origin,brief.identity(),visible,hidden,model_checks}));
    if(!probes.empty()){
        require(kind=="project"&&!predictions&&!model_checks&&!contains(required,Json("probe-shape")),
            "invalid-public-probes");
        required.push_back("probe-shape");
        Json bindings=arr();
        for(const auto& row:probes)bindings.push_back(Json::array({row.stimulus,row.path,row.at}));
        spec=fingerprint(Json::array({"public-probes-1",spec,bindings}));
    }
}
Json Project::inspect()const{
    return Json{{"project",brief.id},{"stack",brief.stack},{"revision",spec.empty()?origin:spec},
        {"inputs",brief.inputs.size()},{"outputs",brief.files.size()},{"checks",required.size()},
        {"audit",final_checks.size()},{"authority",model_checks?"model":"operator"},{"probes",probes.size()}};
}
Project load_fixture(const Environment& env,const string& id){
    require(slug(id),"invalid-catalog-id");
    const auto doc=read_json(env.root/"fixtures"/(id+".json"));
    require(text(doc,"format")=="proofloop/catalog-2"&&flag(doc,"synthetic")&&text(doc,"id")==id,"invalid-catalog-entry");
    Project p;
    auto& b=p.brief;
    b.id=id;b.request=text(doc,"request");b.update=text(doc,"update");b.contract=text(doc,"contract");b.stack=text(doc,"stack");
    b.inputs=doc.at("inputs");b.files=doc.at("initial");p.reference=doc.at("reference");p.regression=flag(doc,"regression");
    p.kind="catalog";p.spec=p.origin=fingerprint(doc);
    vector<string> names=keys(b.inputs);
    for(const auto& [name,x]:b.files.items()){
        names.push_back(name);
        b.outputs[name]=p.code()&&name!="tests/new.json"?"source":name.ends_with(".json")?"json":"text";
    }
    check_paths(names);b.validate(b.files);
    if(p.code()){
        p.visible=Json::array({Json{{"id","examples"},{"cases",doc.at("examples")}},Json{{"id","integration"},{"cases",doc.at("integration")}}});
        p.hidden=Json::array({Json{{"id","functional"},{"cases",doc.at("hidden")}}});
        p.required=Json::array({"scope","compile","examples","integration"});
        if(p.regression){
            p.required.push_back("regression");p.required.push_back("reproduced");
            p.predictions=[](const Json& files){
                auto sample=parse(text(files,"tests/new.json"));
                require(exactly(sample,{"input","expected"}),"invalid-sample");
                return vector<Expectation>{{sample.at("input"),sample.at("expected"),"regression"}};
            };
        }
        p.final_checks=Json::array({"functional","immutable","authored-test"});
        for(const auto& [path,content]:p.reference.items()){
            require(has(b.outputs,path)&&b.outputs[path]=="source","unexpected-reference");
            b.accept(path,str(content));
        }
    }else{
        p.required=doc.at("publicNames");p.final_checks=doc.at("privateNames");b.validate(p.reference);
    }
    return p;
}
Json open_receipt(const string& spec,const Json& files,const Json& checks,bool final){
    require(checks.is_object()&&!checks.empty(),"empty-receipt");
    Json results=arr();
    string revision=fingerprint(files);
    size_t passed=0;
    for(const auto& [key,ok]:checks.items()){
        require(ok.is_boolean(),"invalid-receipt");
        if(ok==true)++passed;
        results.push_back({{"spec",spec},{"hash",revision},{"id",key},{"ok",ok}});
    }
    return Json{{"spec",spec},{"hash",revision},{"sealed",true},{"fresh",final},{"checks",std::move(results)},
        {"stage","verification"},{"count",checks.size()},{"passed",passed},{"pass",passed==checks.size()}};
}
static Json sources(const Brief& b,const Json& files){
    Json code=obj();
    for(const auto& [p,type]:b.outputs.items())if(type=="source")code[p]=files.at(p);
    return code;
}
static Json own_test(const Project& p,const Json& files){
    if(!p.regression)return nullptr;
    auto pair=parse(text(files,"tests/new.json"));
    if(!exactly(pair,{"input","expected"})||pair["input"].is_null()||pair["input"].dump().size()>12000)return nullptr;
    try{input_shape(p.brief.stack,pair["input"]);}catch(const Error&){return nullptr;}
    if(p.brief.stack!="js"&&!pair["expected"].is_array())return nullptr;
    for(const auto& group:p.visible)for(const auto& q:group.at("cases"))
        if(same(q["input"],pair["input"]))return nullptr;
    return pair;
}
Json Project::probe(const Environment& env,const Json& files,const Json& inputs)const{
    require(code()&&inputs.is_array()&&!inputs.empty(),"expected-nonempty-probe");
    brief.validate(files);
    for(const auto& sample:inputs)input_shape(brief.stack,sample);
    return run_cases(env,brief.stack,sources(brief,files),inputs);
}
Json Project::evaluate(const Environment& env,const Json& files,bool audit)const{
    auto start=Tick::now();
    brief.validate(files);
    if(checker)return checker(files,audit);
    const bool catalog=kind=="catalog";
    Json values=obj(),proof=arr(),observed=arr();
    string note;
    size_t count=0,passed=0;
    bool executed=false;
    string witness;
    auto report=[&](const string& id,size_t n,size_t hits,const string& diagnostic=string()){
        count+=n;passed+=hits;
        values[id]=n>0&&n==hits;
        if(!audit)note+=id+" "+std::to_string(hits)+"/"+std::to_string(n)+(diagnostic.empty()?"":" "+clip(diagnostic,1280))+"\n";
    };
    if(catalog&&!code()){
        const auto result=score_documents(brief.id,brief.inputs,files,reference,audit?final_checks:required,audit);
        const auto& names=audit?final_checks:required;
        for(const auto& name:names)report(str(name),1,flag(result,str(name)));
    }else if(!code()){
        size_t i=0;
        for(const auto& rule:audit?hidden:visible){
            const auto& id=str((audit?final_checks:required)[i++]);
            bool ok=false;
            string detail;
            if(has(rule,"sql")){
                try{
                    const auto answer=select(env,brief,files,text(rule,"sql"));
                    const auto& rows=answer.at("rows");
                    ok=rows.size()==1&&rows[0].size()==1&&rows[0][0]==1;
                    if(!ok)detail="predicate returned "+clip(rows.dump(),320);
                }catch(const Error& e){detail=e.what();}
            }else{
                const auto& name=text(rule,"path");
                const Json actual=brief.outputs[name]=="json"?parse(text(files,name)):files[name];
                ok=same(actual,rule.at("equals"));
                if(!ok&&!audit){
                    auto mismatch=compare_case(rule["equals"],actual);
                    detail=mismatch.dump();proof.push_back(std::move(mismatch));
                }
            }
            report(id,1,ok,detail);
        }
    }else{
        const auto code_files=sources(brief,files);
        const auto sample=own_test(*this,files);
        auto groups=audit?hidden:visible;
        if(!audit&&!sample.is_null())groups.push_back({{"id","regression"},{"cases",Json::array({sample})}});
        bool compiled=true;
        Json inputs=arr(),slices=arr();
        for(size_t i=0;i<groups.size();i++){
            const auto& g=groups[i];
            const string id=audit?str(final_checks[i]):text(g,"id");
            if(has(g,"cases")){
                for(const auto& c:g["cases"])inputs.push_back(c["input"]);
                slices.push_back({{"id",id},{"cases",g["cases"]}});
            }else{
                const auto& path=text(g,"path");
                report(id,1,has(g,"equals")&&same(files.at(path),g["equals"]));
            }
        }
        auto run=run_cases(env,brief.stack,code_files,inputs);
        executed=compiled=flag(run,"ok");
        if(!compiled&&!audit)note=text(run,"stage")+" "+text(run,"error")+"\n";
        size_t index=0;
        for(const auto& group:slices){
            size_t hits=0,idx=0;
            string error,id=text(group,"id");
            const auto& tests=group["cases"];
            for(const auto& q:tests){
                auto at=index++;idx++;
                if(!compiled)continue;
                const auto& actual=run.at("outputs").at(at);
                const bool ok=same(q["expected"],actual);
                if(ok)++hits;
                if(audit)continue;
                if(!catalog||id!="regression")
                    observed.push_back({{"id",id+"#"+std::to_string(idx)},{"ok",ok}});
                if(!ok&&proof.size()<4){
                    auto detail=compare_case(q["expected"],actual);
                    detail["group"]=id;detail["case"]=idx;detail["input"]=clip(q["input"].dump(),640);
                    if(error.empty())error=detail.dump();
                    proof.push_back(std::move(detail));
                }
            }
            report(id,tests.size(),hits,error);
        }
        if(catalog){
            if(!audit){
                values["compile"]=compiled;
                values["scope"]=!same(code_files,sources(brief,brief.files));
            }
            bool legal=!regression;
            if(regression){
                if(sample.is_null())witness="missing-invalid-or-reused-test";
                else if(!compiled)witness="candidate-run-unavailable";
                else{
                    Json one=Json::array({sample["input"]});
                    if(audit){
                        // This branch is isolated from live checks and from every model call.
                        const bool valid=valid_sample(brief.id,sample["input"]);
                        Json expected,initial,after;
                        if(valid){
                            expected=run_cases(env,brief.stack,reference,one);
                            if(flag(expected,"ok")&&same(expected["outputs"][0],sample["expected"])){
                                initial=run_cases(env,brief.stack,sources(brief,brief.files),one);
                                if(flag(initial,"ok")&&!same(initial["outputs"][0],sample["expected"]))
                                    after=run_cases(env,brief.stack,code_files,one);
                            }
                        }
                        witness=audit_witness(valid,sample["expected"],expected,initial,after);
                        legal=witness=="verified";
                    }else{
                        const auto original=run_cases(env,brief.stack,sources(brief,brief.files),one);
                        if(flag(original,"ok")){
                            const auto& before=original.at("outputs").at(0);
                            const auto& after=run.at("outputs").back();
                            witness=witness_kind(before,after,sample.at("expected"));
                            legal=!same(before,sample.at("expected"));
                            note+=witness_hint(witness)+"\n";
                        }else{
                            witness="original-run-unavailable";
                            note+="The original could not run this input. Check input shape and domain.\n";
                        }
                    }
                }
            }
            if(audit){values["immutable"]=true;values["authored-test"]=legal;}
            else if(regression){
                if(sample.is_null())values["regression"]=false;
                values["reproduced"]=legal;
                if(!legal)note+=sample.is_null()?"Supply a new valid tests/new.json with input and expected.\n":
                    "The test must run on the original and expose a real defect.\n";
            }
        }
    }
    Json measured;
    if(!audit&&!probes.empty()){
        string message;
        if(count==passed){
            try{measured=observe_probes(env,files);}
            catch(const Error& ex){message=clean_message(ex.what());}
        }else message="Resolve open failures first.";
        report("probe-shape",1,measured.is_object()?1:0,message);
    }
    auto r=open_receipt(spec,files,values,audit);
    if(measured.is_object())r["probeResults"]=std::move(measured);
    require(count>0&&values.size()==(audit?final_checks:required).size(),"incomplete-checkset");
    r["count"]=count;r["passed"]=passed;r["ms"]=elapsed(start);
    if(code())r["executed"]=executed;
    if(!witness.empty())r["witness"]=witness;
    if(!audit){r["note"]=clip(note,7800);r["observed"]=std::move(observed);r["proof"]=std::move(proof);}
    return r;
}

void verify_export(const fs::path& directory,const Brief& brief,const Json& files){
    brief.validate(files);
    Reader current(directory);
    set<string> expected;
    for(const auto& [p,v]:files.items()){
        require(current.load(p).value()==str(v),"changed-export");
        expected.insert(p);
        for(auto parent=fs::path(p).parent_path();!parent.empty();parent=parent.parent_path())expected.insert(parent.string());
    }
    for(const auto& it:fs::recursive_directory_iterator(directory)){
        const auto rel=it.path().lexically_relative(directory).generic_string();
        require(!it.is_symlink()&&expected.erase(rel)==1,"foreign-export-entry");
    }
    require(expected.empty(),"missing-export-entry");
}
void export_files(const fs::path& directory,const Brief& brief,const Json& files){
    brief.validate(files);
    if(present(directory)){verify_export(directory,brief,files);return;}
    private_dir(directory.parent_path());
    const auto work=directory.parent_path()/(".pending-"+random_id());
    require(mkdir(work.c_str(),0700)==0,"export-stage");
    try{
        for(const auto& [p,v]:files.items()){
            safe_path(p);
            durable(work/p,str(v),false);
        }
        verify_export(work,brief,files);
        require(!present(directory)&&rename(work.c_str(),directory.c_str())==0,"export-publish");
        verify_export(directory,brief,files);
    }catch(...){fs::remove_all(work);throw;}
}
} // namespace proof
