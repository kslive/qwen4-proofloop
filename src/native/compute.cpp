#include "engine.hpp"
#include <charconv>
#include <unicode/utf8.h>

namespace proof {
namespace {
constexpr size_t max_fields=4096;
size_t read_length(string_view& bytes,size_t upper){
    auto newline=bytes.find('\n');
    require(newline!=string_view::npos&&newline>0&&newline<=20&&
        (newline==1||bytes[0]!='0'),"invalid-calculation-length");
    size_t result=0;
    const auto [end,ec]=std::from_chars(bytes.data(),bytes.data()+newline,result);
    require(ec==std::errc{}&&end==bytes.data()+newline&&result<=upper,"invalid-calculation-length");
    bytes.remove_prefix(newline+1);
    return result;
}
void validate_bytes(string_view value){
    require(value.size()<=64*MiB&&value.find('\0')==string_view::npos,"expected-text-from-calculation");
    for(int32_t i=0;i<static_cast<int32_t>(value.size());){
        UChar32 c;
        U8_NEXT(value.data(),i,static_cast<int32_t>(value.size()),c);
        require(c>=0,"expected-utf8-from-calculation");
    }
}
vector<string> names(const Json& values){
    require(values.is_array()&&values.size()<=max_fields,"expected-array-of-paths");
    vector<string> list;
    set<string> seen;
    for(const auto& item:values){
        require(nonempty(item)&&seen.insert(str(item)).second,"expected-unique-paths");
        list.push_back(str(item));
    }
    return list;
}
}
string frame_inputs(const Json& values){
    require(values.is_array()&&values.size()<=max_fields,"invalid-calculation-inputs");
    size_t left=64*MiB;
    string data=std::to_string(values.size())+'\n';
    for(const auto& v:values){
        require(v.is_string(),"expected-input-string");
        const auto& text=str(v);
        require(text.size()<=left,"calculation-input-too-large");
        validate_bytes(text);
        left-=text.size();
        data+=std::to_string(text.size())+'\n';
        data+=text;
    }
    return data;
}
Json unpack_results(string_view bytes){
    require(bytes.size()<=1800000,"calculation-result-too-large");
    size_t n=read_length(bytes,max_fields);
    require(n>0,"empty-calculation-result");
    Json values=arr();
    for(size_t i=0;i<n;++i){
        size_t length=read_length(bytes,1800000);
        require(length<=bytes.size(),"incomplete-calculation-result");
        auto text=bytes.substr(0,length);
        validate_bytes(text);values.push_back(string(text));
        bytes.remove_prefix(length);
    }
    require(bytes.empty(),"extra-calculation-output");
    return values;
}

string Turn::compute(const Json& op){
    require(env.compute&&options.guided&&!options.worker,"calculation-not-enabled");
    const auto& spec=field(op,"compute");
    require(exactly(op,{"compute"})&&only(spec,{"source","inputs","outputs"})&&nonempty(field(spec,"source")),
        "expected-calculation-source-inputs-optional-outputs");
    const auto& source=text(spec,"source");
    require(source.size()<=512*1024,"calculation-source-too-large");
    auto reads=names(field(spec,"inputs"));
    auto writes=has(spec,"outputs")?names(spec.at("outputs")):vector<string>{};
    const auto& b=project.brief;
    auto& t=state;
    Json values=arr();
    for(const auto& path:reads){
        const auto& from=has(b.inputs,path)?b.inputs:t.at("files");
        require(has(from,path),"unknown-calculation-input");
        values.push_back(from.at(path));
    }
    for(const auto& path:writes)require(has(b.outputs,path),"not-writable");
    // All reads are from this revision. The isolated child never receives
    // output names, audit data, filesystem handles or a model credential.
    project.unchanged();
    auto result=run_cases(env,"compute",Json{{"src/calculation.cpp",source}},values);
    project.unchanged();
    Json receipt={{"language","cpp20"},{"base",t.at("hash")},{"source",sha(source)},
        {"read",reads},{"inputHash",fingerprint(values)},{"write",writes},{"ok",flag(result,"ok")}};
    if(!flag(result,"ok")){
        receipt["diagnostic"]=fingerprint(result);
        t["computations"].push_back(receipt);
        t["submitted"]=false;
        t["excerpt"]=display_excerpt(pick(result,{"stage","error"}).dump(),0);
        return "Calculation failed. No edits. "+text(t,"excerpt");
    }
    const auto& output=result.at("outputs");
    receipt["result"]=fingerprint(output);
    receipt["executions"]=2;
    string message;
    if(writes.empty()){
        t["excerpt"]=display_excerpt(output.dump(),0);
        t["submitted"]=false;
        message="Repeated calculation. Preview only. "+text(t,"excerpt");
    }else{
        require(writes.size()==output.size(),"one-string-per-output-required");
        Json edits=arr();
        bool matches=true;
        for(size_t i=0;i<writes.size();++i){
            if(output[i]!=t.at("files").at(writes[i]))matches=false;
            edits.push_back({{"path",writes[i]},{"content",output[i]}});
        }
        receipt["matchesCurrent"]=matches;
        if(matches){
            // A second derivation may confirm the current answer. It is not
            // an edit, a trial, or a reason to clear a reviewer's objection.
            require(fingerprint(t.at("files"))==text(t,"hash"),"stale-calculation");
            t["submitted"]=false;
            t["excerpt"]=display_excerpt(Json{{"unchanged",writes},{"equalBytes",true},{"executions",2}}.dump(),0);
            message="Both executions match the current bytes of every requested output. No change or new trial. "
                "This checks agreement, not correctness. Address any open objection with the derivation or a distinct check. "+
                text(t,"excerpt");
        }else{
            // The ordinary scratch path handles validation and explicit adoption.
            message=experiment({{"trial",{{"changes",std::move(edits)}}}});
            receipt["trial"]=t.at("candidate").at("id");
            message+=" Inspect this trial or adopt it explicitly.";
        }
    }
    t["computations"].push_back(receipt);
    return message;
}
} // namespace proof
