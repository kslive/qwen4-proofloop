// Compare a failed rewrite with its own starting point. The generator has
// access only to the initial brief and current work. It never sees a solution,
// expected output, test name, language grammar or evaluation history.
#include "engine.hpp"
#include "prefix.hpp"

namespace proof {
namespace {
struct Line {
    size_t off,length;
    string_view body;
};
struct Index {
    // A name or complete line must identify a single location on its side.
    map<string_view,size_t> locations,names;
    vector<Line> lines;
    static constexpr size_t ambiguous=string_view::npos;
    static void link(map<string_view,size_t>& m,string_view key,size_t n){
        if(key.empty())return;
        auto [it,ok]=m.emplace(key,n);
        if(!ok&&it->second!=n)it->second=ambiguous;
    }
    static bool constituent(unsigned char c){
        return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c>=128;
    }
    explicit Index(string_view src){
        for(size_t start=0;start<src.size();){
            size_t end=src.find('\n',start);
            if(end==string_view::npos)end=src.size();
            auto length=end-start;
            if(length&&src[start+length-1]=='\r')--length;
            auto body=src.substr(start,length);
            auto first=body.find_first_not_of(" \t");
            if(first==string_view::npos)body={};
            else body=body.substr(first,body.find_last_not_of(" \t")-first+1);
            size_t i=lines.size();
            lines.push_back({start,length,body});
            link(locations,body,i);
            for(size_t a=0;a<body.size();){
                if(!constituent(body[a])){++a;continue;}
                size_t b=a+1;
                while(b<body.size()&&constituent(body[b]))++b;
                link(names,body.substr(a,b-a),i);
                a=b;
            }
            start=end+1;
        }
    }
    static size_t entry(const map<string_view,size_t>& m,string_view key){
        auto it=m.find(key);
        return it==m.end()?ambiguous:it->second;
    }
    bool distinctive(size_t i)const{
        return i<lines.size()&&entry(locations,lines[i].body)==i;
    }
};
struct Match {
    size_t score=0,other=0;
    bool tied=false;
    void add(size_t value,size_t id){
        if(score==value)tied=true;
        if(score<value){other=id;score=value;tied=false;}
    }
};
struct Pair {
    size_t names=0,neighbors=0;
};
struct Idea {
    string path;
    size_t rank;
    Line current,seed;
    bool file;
};
void compare_lines(const string& path,string_view src,string_view initial,vector<Idea>& ideas){
    Index now(src),prior(initial);
    map<std::pair<size_t,size_t>,Pair> counts;
    for(const auto& [term,i]:now.names){
        auto j=Index::entry(prior.names,term);
        if(i!=Index::ambiguous&&j!=Index::ambiguous)++counts[{i,j}].names;
    }
    for(const auto& [span,i]:now.locations){
        auto j=Index::entry(prior.locations,span);
        if(i==Index::ambiguous||j==Index::ambiguous)continue;
        if(i&&j)++counts[{i-1,j-1}].neighbors;
        if(i+1<now.lines.size()&&j+1<prior.lines.size())++counts[{i+1,j+1}].neighbors;
    }
    vector<Match> a(now.lines.size()),b(prior.lines.size());
    for(const auto& [pair,hints]:counts){
        const auto [i,j]=pair;
        if(!now.distinctive(i)||!prior.distinctive(j))continue;
        auto x=now.lines[i].body,y=prior.lines[j].body;
        // A line already present in both versions may just have moved.
        if(prior.locations.contains(x)||now.locations.contains(y))continue;
        auto prefix=matched_prefix(x,y);
        // A shared first word and indentation alone can be just a type or keyword.
        auto anchor=x.substr(0,prefix);
        auto boundary=std::find_if(anchor.begin(),anchor.end(),[](unsigned char c){
            return !Index::constituent(c)&&c!=' '&&c!='\t';
        });
        if(hints.names+hints.neighbors<2&&!(hints.names&&prefix>=3&&boundary!=anchor.end()))continue;
        size_t score=hints.names*256+hints.neighbors*192+std::min<size_t>(prefix,128);
        a[i].add(score,j);b[j].add(score,i);
    }
    for(size_t i=0;i<a.size();++i){
        auto m=a[i];
        if(!m.score||m.tied||b[m.other].tied||b[m.other].other!=i)continue;
        const auto& line=now.lines[i];
        // A substring match inside another line may still be ambiguous.
        // The ordinary edit validator checks this before each probe.
        ideas.push_back({path,m.score,line,prior.lines[m.other],false});
    }
}
} // namespace

// These descriptors consist of offsets, not copies of source files. A caller
// can recompute their order after a restart without rerunning a single check.
Json isolation_plan(const Brief& b,const Json& files){
    vector<Idea> ideas,whole;
    for(const auto& [name,type]:b.outputs.items()){
        if(type!="source")continue;
        const auto& original=text(b.files,name);
        const auto& current=text(files,name);
        if(original.empty()||current.empty()||original==current)continue;
        compare_lines(name,current,original,ideas);
        whole.push_back({name,0,{0,current.size(),{}},{0,original.size(),{}},true});
    }
    // Full rollback of the only changed file would discard all work.
    if(whole.size()>1)ideas.insert(ideas.end(),whole.begin(),whole.end());
    std::sort(ideas.begin(),ideas.end(),[](const auto& a,const auto& b){
        if(a.rank!=b.rank)return a.rank>b.rank;
        if(a.path!=b.path)return a.path<b.path;
        return a.current.off<b.current.off;
    });
    Json out=arr();
    for(const auto& idea:ideas){
        out.push_back({{"path",idea.path},{"start",idea.current.off},{"length",idea.current.length},
            {"initial",idea.seed.off},{"count",idea.seed.length},{"whole",idea.file}});
    }
    return out;
}
Json isolation_edit(const Brief& brief,const Json& files,const Json& idea){
    const auto& name=text(idea,"path");
    require(text(brief.outputs,name)=="source","restore-source-only");
    const auto& source=text(files,name);
    const auto& original=text(brief.files,name);
    auto segment=[&](const string& body,string key,string size){
        auto offset=num(idea,key,-1),n=num(idea,size,-1);
        require(offset>=0&&n>0&&size_t(offset)<body.size()&&size_t(n)<=body.size()-size_t(offset),"invalid-source-range");
        return body.substr(size_t(offset),size_t(n));
    };
    auto existing=segment(source,"start","length"),value=segment(original,"initial","count");
    require(existing!=value,"empty-isolation");
    Json edit={{"path",name}};
    if(flag(idea,"whole")){
        require(existing==source&&value==original,"incomplete-source-restore");
        edit["content"]=value;
    }else{
        edit["old"]=existing;edit["new"]=value;
    }
    return Json::array({edit});
}
} // namespace proof
