#include "engine.hpp"
#include <sstream>
namespace proof {
// Preserve what the operator wrote. No model can remove a paragraph, an
// output or a clarification by drafting a shorter plan.
Json obligations(const Brief& b){
    auto rows=obj();
    auto add=[&](const string& prefix,const string& name,const string& value){
        std::istringstream input(value);string line;
        int n=0;
        while(std::getline(input,line)){
            auto body=trim(line);
            if(!body.empty())rows[prefix+std::to_string(++n)]={{"source",name},{"text",body}};
        }
    };
    add("R","request",b.request);
    add("C","contract",b.contract);
    add("U","update",b.update);
    int n=0;
    for(const auto& [path,type]:b.outputs.items()){
        rows["F"+std::to_string(++n)]={{"path",path},{"format",type}};
    }
    require(!rows.empty()&&n>0,"empty-obligations");
    return rows;
}
namespace {
// Locate a span only to help a reviewer copy it. Validation below always
// requires exact bytes. Even spacing in source code can change its meaning.
struct Spaced {
    string compact;
    vector<size_t> starts;
    explicit Spaced(string_view src){
        bool gap=false;
        for(size_t i=0;i<src.size();++i){
            bool blank=src[i]==' '||src[i]=='\t'||src[i]=='\r'||src[i]=='\n';
            if(!blank||!gap){
                compact+=blank?' ':src[i];
                starts.push_back(i);
            }
            gap=blank;
        }
        starts.push_back(src.size());
    }
};
}
Json citation_hints(const Brief& brief,const Json& files,const Json& rejected){
    Json tips=arr();
    auto& rows=field(rejected,"items");
    if(text(rejected,"decision")!="ready"||!rows.is_array())return tips;
    size_t i=0;
    auto keys=obligations(brief);
    set<string> visited;
    for(const auto& row:rows){
        ++i;
        const auto& path=text(row,"path");
        const auto& quote=text(row,"quote");
        if(!has(brief.outputs,path)||quote.size()<12||quote.size()>1200)continue;
        const auto& src=text(files,path);
        if(src.empty()||!visited.insert(path).second||src.find(quote)!=string::npos)continue;
        Spaced body(src),copy(quote);
        if(copy.compact.size()<12)continue;
        auto at=body.compact.find(copy.compact);
        if(at==string::npos||body.compact.find(copy.compact,at+1)!=string::npos)continue;
        size_t start=body.starts.at(at),end=body.starts.at(at+copy.compact.size());
        if(end-start>1600)continue;
        for(const auto& [id,v]:keys.items())if(text(v,"path")==path){
            tips.push_back({{"item",i},{"file",id},{"offset",start},{"literal",src.substr(start,end-start)}});
            break;
        }
        if(tips.size()==brief.outputs.size())break;
    }
    return tips;
}
namespace {
void eligible(const Json& t){
    const auto& v=field(t,"review");const auto& checks=field(t,"tests");
    for(const auto& r:{&v,&checks})
        require(text(*r,"hash")==text(t,"hash")&&text(*r,"spec")==text(t,"spec"),"evidence-on-different-revision");
    require(flag(t,"assurance")&&!flag(t,"worker")&&text(t,"arm")=="full"&&flag(t,"planOK")&&flag(t,"updated")&&
        flag(t,"submitted")&&nonempty(field(t,"summary"))&&flag(checks,"pass")&&flag(checks,"sealed")&&
        !flag(checks,"fresh")&&flag(v,"recorded")&&text(v,"verdict")=="pass","coverage-prerequisites");
}
Json validate(const Project& p,const Json& t,const Json& op){
    eligible(t);
    const auto& items=field(op,"items");
    require(exactly(op,{"decision","items"})&&text(op,"decision")=="ready"&&items.is_array()&&!items.empty(),
            "need-ready-with-items-or-issue-with-id-and-why");
    const auto required=obligations(p.brief);
    auto missing=required;
    Json evidence=arr();size_t position=0;
    for(const auto& row:items){
        auto item="item-"+std::to_string(++position);
        const auto& ids=field(row,"ids");const auto& path=text(row,"path");
        require(exactly(row,{"ids","path","quote","why"})&&ids.is_array()&&!ids.empty()&&
            field(row,"quote").is_string()&&nonempty(field(row,"why")),"each-item-needs-ids-path-quote-why");
        require(has(p.brief.outputs,path),"cite-an-actual-output-for-"+item);
        const auto& data=text(t.at("files"),path);
        const auto& needle=text(row,"quote");
        const auto pos=data.find(needle);
        if((!data.empty()&&needle.empty())||pos==string::npos){
            string output;
            for(const auto& [id,rec]:required.items())if(text(rec,"path")==path){output=id;break;}
            throw Error("copy-exact-bytes-from-"+output+"-for-"+item);
        }
        for(const auto& id:ids){
            const auto key=str(id);
            require(has(required,key),"unknown-obligation-in-"+item);
            if(has(required.at(key),"path"))
                require(path==text(required.at(key),"path"),"wrong-output-for-"+key);
            missing.erase(key);
        }
        evidence.push_back({{"path",path},{"ids",ids},{"offset",pos},{"length",needle.size()},{"file",sha(data)}});
    }
    if(!missing.empty()){
        string note="uncovered-obligations";
        for(const auto& [key,v]:missing.items()){
            if(note.size()+key.size()>112){note+="-and-more";break;}
            note+="-"+key;
        }
        throw Error(note);
    }
    Json proof={{"decision","ready"},{"required",required.size()},{"covered",required.size()},
        {"recorded",true},{"spec",p.spec},{"hash",fingerprint(t.at("files"))},{"claim",sha(text(t,"summary"))},
        {"evidence",fingerprint(Json::array({t.at("contractId"),t.at("review"),t.at("tests")}))},
        {"obligations",fingerprint(required)},{"response",op},{"anchors",std::move(evidence)},{"call",t.at("calls")}};
    proof["receipt"]=fingerprint(proof);
    return proof;
}
}
string Turn::assess_coverage(const Json& op){
    auto& t=state;
    eligible(t);
    if(text(op,"decision")=="issue"){
        const auto id=text(op,"id");
        require(exactly(op,{"decision","id","why"})&&nonempty(field(op,"why"))&&
            has(obligations(project.brief),id),"state-one-listed-id-and-why");
        const auto finding="Unresolved obligation "+id+". "+text(op,"why");
        assess_review({{"verdict","issue"},{"evidence",finding}});
        return finding;
    }
    auto proof=validate(project,t,op);
    t["coverage"]=std::move(proof);
    return "Independent evidence recorded for every obligation.";
}
void verify_coverage(const Project& p,const Json& t){
    if(!has(t,"coverage")){
        require(!flag(t,"assurance")||text(t,"stop")!="freeze","missing-independent-coverage");
        return;
    }
    const auto& row=t.at("coverage");
    require(same(row,validate(p,t,row.at("response"))),"mismatched-coverage");
    require(num(row,"call")==num(t,"calls")&&!t.at("meter").empty()&&
        text(t.at("meter").back(),"action")=="coverage"&&!flag(t.at("meter").back(),"invalid"),"missing-coverage-call");
}
} // namespace proof
