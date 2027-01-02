#include "engine.hpp"

namespace proof {
namespace {
constexpr size_t threshold=128*1024;
constexpr size_t work_budget=144*1024;
constexpr size_t plan_budget=48*1024;

const string& source(const Brief& b,const Json& files,const string& name){
    return str(has(files,name)?files.at(name):b.inputs.at(name));
}

// Relate a current public diagnostic to a byte offset in the supplied
// sources. This is a reading aid. It never names a file to open on disk,
// changes match semantics or becomes evidence of a passing test.
struct Location {
    string name;
    size_t byte;
    string basis;
};

optional<Location> diagnostic_location(const Brief& b,const Json& t){
    const auto& report=field(t,"tests");
    if(text(report,"hash")!=text(t,"hash")||text(report,"spec")!=text(t,"spec")||
       !flag(report,"sealed")||flag(report,"fresh")||flag(report,"pass"))return {};
    const auto& files=t.at("files");
    const auto& note=str(field(report,"note"));
    string_view log=string_view(note).substr(0,8192);
    // Compiler locations. Accept only full project names on a boundary and
    // valid one-based lines. Take the earliest match in the diagnostic.
    optional<Location> best;
    size_t earliest=log.size();
    auto word=[](char raw){
        const auto c=static_cast<unsigned char>(raw);
        return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c>=128;
    };
    for(const auto* group:{&files,&b.inputs}){
        for(const auto& [name,body]:group->items()){
            const auto& data=str(body);
            const string prefix=name+":";
            for(size_t p=log.find(prefix);p<earliest;p=log.find(prefix,p+1)){
                if(p&&string_view(" \t\n\r([\"'").find(log[p-1])==string_view::npos)continue;
                size_t start=p+prefix.size(),n=0,i=start;
                while(i<log.size()&&i-start<9&&log[i]>='0'&&log[i]<='9'){
                    n=n*10+size_t(log[i++]-'0');
                }
                if(n==0||n>data.size()||(i<log.size()&&word(log[i])))continue;
                size_t at=0;
                for(size_t line=1;line<n;++line){
                    at=data.find('\n',at);
                    if(at==string::npos)break;
                    ++at;
                }
                if(at>=data.size())continue;
                best=Location{name,at,"diagnostic line "+std::to_string(n)};
                earliest=p;
            }
        }
    }
    if(best)return best;
    // Look for a distinctive phrase when a runtime check only prints an
    // error message. Ignore short or ambiguous matches. Bound the total
    // number of probes even on very large logs.
    constexpr size_t minimum=20,limit=128;
    static_assert(minimum<=255&&limit<=255); // Shift lengths and one-based indices fit in a byte.
    struct Probe {
        size_t start;
        string_view key;
        string name;
        size_t pos=0,occurrences=0;
        unsigned char previous=0;
    };
    vector<Probe> probes,shorter;
    for(size_t i=0;i<log.size()&&probes.size()<limit;++i){
        if(!word(log[i])||(i&&word(log[i-1])))continue;
        size_t end=i,words=0;
        while(end<log.size()&&end-i<144&&log[end]!='\n'&&log[end]!='\r'){
            if(word(log[end])&&(end==i||!word(log[end-1])))++words;
            ++end;
            if(words>=3&&end-i>=minimum&&(end==log.size()||!word(log[end])))break;
        }
        if(end<log.size()&&word(log[end]))continue;
        if(words>=3&&end-i>=minimum)probes.push_back({i,log.substr(i,end-i),{}});
        else if(words>=2&&shorter.size()<limit){
            // Short messages need a complete quoted literal in the source.
            while(end>i&&!word(log[end-1]))--end;
            if(end-i>=8&&end-i<minimum)shorter.push_back({i,log.substr(i,end-i),{}});
        }
    }
    for(auto& p:shorter)if(probes.size()<limit)probes.push_back(std::move(p));
    if(probes.empty())return {};
    size_t width=minimum;
    for(const auto& p:probes)width=std::min(width,p.key.size());
    // Search all phrases in one traversal of each file. A two-byte
    // suffix of the common-width prefix rules out starts that cannot
    // match any phrase. Confirm the whole key before counting a hit.
    auto pair=[](string_view s,size_t k){
        return size_t(256)*static_cast<unsigned char>(s[k-1])+static_cast<unsigned char>(s[k]);
    };
    vector<unsigned char> shift(65536,static_cast<unsigned char>(width-1)),head(65536,0);
    for(size_t i=0;i<probes.size();++i){
        auto& p=probes[i];
        for(size_t end=1;end<width;++end){
            auto& step=shift[pair(p.key,end)];
            step=static_cast<unsigned char>(std::min<size_t>(step,width-end-1));
        }
        auto& last=head[pair(p.key,width-1)];
        p.previous=last;
        last=static_cast<unsigned char>(i+1);
    }
    size_t unresolved=probes.size();
    for(const auto* group:{&files,&b.inputs}){
        for(const auto& [name,body]:group->items()){
            const string_view data=str(body);
            for(size_t at=0;at+width<=data.size();){
                auto suffix=pair(data,at+width-1);
                if(shift[suffix]){at+=shift[suffix];continue;}
                // Retire ambiguous keys. Their shift entries remain safe
                // lower bounds. Other keys with this suffix still need a scan.
                auto* link=&head[suffix];
                while(*link){
                    auto& p=probes[*link-1];
                    if(data.substr(at,p.key.size())==p.key){
                        if(++p.occurrences==2){
                            *link=p.previous;
                            if(--unresolved==0)return {};
                            continue;
                        }
                        p.name=name;p.pos=at;
                    }
                    link=&p.previous;
                }
                ++at;
            }
        }
    }
    size_t longest=0;
    for(const auto& p:probes){
        if(p.occurrences!=1)continue;
        const auto& data=source(b,files,p.name);
        size_t n=p.key.size();
        if(n<minimum){
            if(!p.pos||p.pos+n>=data.size())continue;
            char delimiter=data[p.pos-1];
            if((delimiter!='"'&&delimiter!='\'')||delimiter!=data[p.pos+n])continue;
        }
        while(p.start+n<log.size()&&n<144&&p.pos+n<data.size()&&log[p.start+n]!='\n'&&
              log[p.start+n]!='\r'&&log[p.start+n]==data[p.pos+n])++n;
        if(n<=longest)continue;
        longest=n;
        best=Location{p.name,p.pos,"unique phrase in the diagnostic"};
    }
    return best;
}

// An added property can be lost when another module still unpacks only
// the earlier fields. Match simple, one-line JavaScript or TypeScript
// forms conservatively. This is a navigation hint, not a parser or proof.
string added_field(const Brief& b,const Json& files){
    using Keys=vector<string_view>;
    using Call=std::pair<string_view,Keys>;
    struct Row {string path;string_view body;size_t offset;};
    map<Call,vector<Row>> before,now;
    map<Keys,vector<Row>> readers;
    auto strip=[](string_view x){
        constexpr string_view spaces=" \r\t";
        auto start=x.find_first_not_of(spaces);
        if(start==x.npos)return string_view{};
        return x.substr(start,x.find_last_not_of(spaces)-start+1);
    };
    auto ident=[](string_view name){
        constexpr string_view letters="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$";
        return !name.empty()&&name.size()<=64&&letters.find(name.front())!=letters.npos&&
            name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$0123456789")==name.npos;
    };
    auto dotted=[&](string_view expr){
        for(;;){
            auto end=expr.find('.');
            if(!ident(expr.substr(0,end)))return false;
            if(end==expr.npos)return true;
            expr.remove_prefix(end+1);
        }
    };
    size_t rows=0;
    for(const auto& [name,content]:files.items()){
        if(!name.ends_with(".js")&&!name.ends_with(".ts")&&!name.ends_with(".mjs")&&
           !name.ends_with(".cjs")&&!name.ends_with(".tsx")&&!name.ends_with(".jsx"))continue;
        const auto& original=b.files.at(name);
        const bool changed=original!=content;
        for(bool old:{false,true}){
            if(old&&!changed)continue;
            string_view source=str(old?original:content);
            for(size_t start=0,next;start<source.size();start=next){
                auto end=std::min(source.find('\n',start),source.size());
                next=end+1;
                if(end-start>512)continue;
                auto row=strip(source.substr(start,end-start));
                auto open=row.find('{'),close=row.find('}');
                if(open==row.npos||close==row.npos||open>=close)continue;
                auto left=strip(row.substr(0,open)),right=strip(row.substr(close+1));
                if(right.ends_with(';'))right=strip(right.substr(0,right.size()-1));
                const bool binding=left=="const"||left=="let"||left=="var";
                if(binding){
                    if(old||!right.starts_with('=')||!dotted(strip(right.substr(1))))continue;
                }else{
                    if(!changed||!left.ends_with('(')||right!=")")continue;
                    left=strip(left.substr(0,left.size()-1));
                    if(!dotted(left))continue;
                }
                Keys keys;
                auto fields=strip(row.substr(open+1,close-open-1));
                while(!fields.empty()){
                    auto comma=fields.find(',');
                    auto field=strip(fields.substr(0,comma));
                    auto colon=field.find(':');
                    auto key=strip(field.substr(0,colon));
                    if(!ident(key)||keys.size()==16||
                       (colon!=field.npos&&(binding||!dotted(strip(field.substr(colon+1)))))){
                        keys.clear();break;
                    }
                    keys.push_back(key);
                    if(comma==fields.npos)break;
                    fields=strip(fields.substr(comma+1));
                }
                if(keys.size()<3)continue;
                std::sort(keys.begin(),keys.end());
                if(std::adjacent_find(keys.begin(),keys.end())!=keys.end())continue;
                if(++rows>512)return {};
                Row entry{name,row,start};
                if(binding)readers[keys].push_back(entry);
                else (old?before:now)[{left,keys}].push_back(entry);
            }
        }
    }
    string result;
    for(const auto& [call,sites]:now){
        if(sites.size()!=1||before.contains(call)||call.second.size()<4)continue;
        auto& current=sites.front();
        for(size_t i=0;i<call.second.size();++i){
            auto field=call.second[i];
            Keys prior=call.second;
            prior.erase(prior.begin()+static_cast<Keys::difference_type>(i));
            auto it=before.find({call.first,prior});
            if(it==before.end()||it->second.size()!=1||it->second.front().path!=current.path)continue;
            auto hit=readers.find(prior);
            if(hit==readers.end()||hit->second.size()!=1)continue;
            auto& peer=hit->second.front();
            if(peer.path==current.path||str(files.at(peer.path)).find(field)!=string::npos)continue;
            if(!result.empty())return {};
            auto show=[](const Row& x){
                return json_quote(x.path)+" at byte "+std::to_string(x.offset)+"\n"+string(x.body);
            };
            result="An object passed to a call gained the field "+json_quote(string(field))+
                ". Another file unpacks the earlier set of names. Check whether these sites exchange data. "
                "If so, follow the new field through the receiving code and its callers. A matching set of names is only a clue."
                "\nCall in "+show(current)+"\nBinding in "+show(peer);
        }
    }
    return result;
}

// A caller that still uses an older contract may never appear among the
// edits. Look for two nearby identifiers from the brief on both sides.
// The pair has to occur on new lines in one file and in an untouched file.
// This is a lexical navigation aid. It has no role in the test result.
string interface_pair(const Brief& b,const Json& t){
    const auto& checks=field(t,"tests");
    if(!flag(t,"updated")||!flag(checks,"sealed")||flag(checks,"pass")||flag(checks,"fresh")||
       text(checks,"hash")!=text(t,"hash")||text(checks,"spec")!=text(t,"spec")||has(t,"candidate")||
       !flag(field(t,"problem"),"repeated")||num(t,"fileReads")<3)return {};
    const auto& files=t.at("files");
    size_t bytes=0;
    for(const auto& [name,content]:files.items())
        bytes+=str(content).size()+str(b.files.at(name)).size();
    if(bytes>8*MiB)return {};
    if(auto match=added_field(b,files);!match.empty())return match;
    if(num(t,"fileReads")<5)return {};
    auto scan=[](string_view row,auto visit){
        auto lower=[](char c){return c>='a'&&c<='z';};
        auto upper=[](char c){return c>='A'&&c<='Z';};
        auto word=[&](char c){return lower(c)||upper(c)||(c>='0'&&c<='9')||c=='_';};
        for(size_t i=0;i<row.size();){
            if(!word(row[i])){++i;continue;}
            size_t start=i++;
            bool distinct=false;
            while(i<row.size()&&word(row[i])){
                if((lower(row[i-1])&&upper(row[i]))||row[i]=='_')distinct=true;
                ++i;
            }
            if(distinct&&i-start>=5&&i-start<=48&&(lower(row[start])||upper(row[start])))
                visit(row.substr(start,i-start),start);
        }
    };
    set<string_view> terms;
    for(const auto* brief:{&b.request,&b.update,&b.contract}){
        scan(*brief,[&](string_view term,size_t){if(terms.size()<128)terms.insert(term);});
    }
    if(terms.size()<2)return {};
    using Pair=std::pair<string_view,string_view>;
    struct Span {string path;size_t first,width;};
    using Index=map<Pair,Span>;
    Index edited,untouched;
    for(const auto& [name,content]:files.items()){
        const auto& old=str(b.files.at(name));
        const auto& now=str(content);
        const bool changed=old!=now;
        auto& index=changed?edited:untouched;
        auto lines=[](string_view data,auto visit){
            for(size_t i=0;i<data.size();){
                auto end=std::min(data.find('\n',i),data.size());
                visit(data.substr(i,end-i),i);i=end+1;
            }
        };
        set<string_view> prior;
        if(changed)lines(old,[&](string_view row,size_t){
            scan(row,[&](string_view key,size_t){if(terms.contains(key))prior.insert(row);});
        });
        vector<std::pair<string_view,size_t>> hits;
        lines(now,[&](string_view row,size_t offset){
            if(prior.contains(row))return;
            scan(row,[&](string_view key,size_t at){
                if(!terms.contains(key))return;
                const auto pos=offset+at;
                for(auto it=hits.rbegin();it!=hits.rend()&&pos-it->second<=1024;++it){
                    if(it->first==key)continue;
                    Pair pair=std::minmax(key,it->first);
                    auto width=pos+key.size()-it->second;
                    auto old=index.find(pair);
                    if(old==index.end()||width<old->second.width)index[pair]={name,it->second,width};
                }
                if(hits.size()>=16)hits.erase(hits.begin());
                hits.emplace_back(key,pos);
            });
        });
    }
    const Pair* winner=nullptr;
    size_t width=0;
    for(const auto& [key,span]:edited){
        auto peer=untouched.find(key);
        if(peer==untouched.end())continue;
        auto total=span.width+peer->second.width;
        if(!winner||total<width){winner=&key;width=total;}
    }
    if(!winner)return {};
    auto excerpt=[&](const Span& s){
        auto start=s.first>176?s.first-176:0;
        return json_quote(s.path)+"\n"+display_excerpt(str(files.at(s.path)),start,s.first-start+s.width+240);
    };
    return "Two identifiers from the brief occur together in both files. "+
           json_quote(string(winner->first))+" and "+json_quote(string(winner->second))+
           ". Check whether both sides still agree on the contract. Shared spelling alone does not establish a dependency."
           "\nEdited lines near "+excerpt(edited.at(*winner))+
           "\nUntouched file "+excerpt(untouched.at(*winner));
}

// Check names in a proposed stage against the open contract. Stages only
// prioritize context. They confer no access and never mark a check as passed.
Json active_stage(const Brief& b,const Json& t){
    const auto visible=stats(t);
    const auto& passed=visible.at("passed");
    const auto& checks=field(t,"tests");
    const bool current=text(checks,"hash")==text(t,"hash")&&text(checks,"spec")==text(t,"spec")&&
                       flag(checks,"sealed")&&!flag(checks,"fresh");
    // Several components may contribute to one end-to-end check.
    // Prefer a part the author hasn't changed yet, then revisit the first.
    const Json* first=nullptr;
    for(const auto& stage:field(field(t,"plan"),"stages")){
        bool pending=false;
        for(const auto& id:stage.at("checks"))if(!contains(passed,id))pending=true;
        if(!pending)continue;
        if(!current)return stage;
        if(!first)first=&stage;
        // Move between stages that share a pending check. A regression
        // in an earlier, independent step still takes precedence.
        bool overlap=false;
        for(const auto& id:stage.at("checks"))
            if(!contains(passed,id)&&contains(first->at("checks"),id))overlap=true;
        if(!overlap)continue;
        bool touched=false;
        for(const auto& path:stage.at("paths")){
            const auto& name=str(path);
            if(has(b.files,name)&&b.files.at(name)!=t.at("files").at(name))touched=true;
        }
        if(!touched)return stage;
    }
    return first?*first:Json(nullptr);
}

// A new compound name may be absent from every file. Offer locations
// for existing components of the name. Never use these for replacements.
string related_names(const Brief& b,const Json& files,const string& needle){
    if(needle.size()>200)return {};
    vector<string> terms;
    string word;
    auto finish=[&](){
        if(word.size()>=4&&word!=needle&&terms.size()<4&&
            std::find(terms.begin(),terms.end(),word)==terms.end())terms.push_back(word);
        word.clear();
    };
    for(char c:needle){
        if(c>='A'&&c<='Z'){
            if(!word.empty()&&word.back()>='a'&&word.back()<='z')finish();
            word+=c;
        }else if(c>='a'&&c<='z')word+=c;
        else finish();
    }
    finish();
    struct Locations {string term;vector<std::pair<string,size_t>> hits;};
    vector<Locations> choices;
    for(const auto& term:terms){
        Locations item{term,{}};
        for(const auto* group:{&files,&b.inputs}){
            for(const auto& [name,body]:group->items()){
                auto pos=str(body).find(term);
                if(pos!=string::npos)item.hits.emplace_back(name,pos);
                if(item.hits.size()>12)break;
            }
        }
        if(!item.hits.empty()&&item.hits.size()<=12)choices.push_back(std::move(item));
    }
    if(choices.empty())return {};
    std::stable_sort(choices.begin(),choices.end(),[](const auto& a,const auto& b){
        return a.hits.size()<b.hits.size();
    });
    string result="\nRelated names only. Locations in the current files, not exact hits for the search. Use read or page to inspect.";
    set<string> shown;
    for(const auto& choice:choices){
        for(const auto& [name,pos]:choice.hits){
            if(!shown.insert(name).second)continue;
            result+="\n"+json_quote(choice.term)+" in "+json_quote(name)+"\n"+
                display_excerpt(source(b,files,name),pos>108?pos-108:0,320);
            if(shown.size()==8)return result;
        }
    }
    return result;
}

// Keep a small trail of exact searches when moving from a definition to
// its callers. Only store literals. Render matches again from live files.
string previous_matches(const Brief& b,const Json& t,const set<string>& shown){
    const auto& files=t.at("files");
    const auto& recent=field(t,"recentFind");
    if(text(recent,"revision")!=text(t,"hash"))return {};
    string result;
    size_t count=0;
    for(const auto& item:field(recent,"terms")){
        const auto& needle=str(item);
        for(const auto* group:{&files,&b.inputs}){
            for(const auto& [name,body]:group->items()){
                if(shown.contains(name))continue;
                auto pos=str(body).find(needle);
                if(pos==string::npos)continue;
                if(count==0)result="Earlier exact searches, excerpts from the current revision";
                result+="\n"+json_quote(needle)+" in "+json_quote(name)+"\n"+
                        display_excerpt(str(body),pos>108?pos-108:0,320);
                if(++count==6)return result;
            }
        }
    }
    return result;
}

struct File {
    string name;
    const string* bytes;
    size_t take;
};

// Share space among the requested files. First finish small files, then
// redistribute their unused shares to larger ones without reordering inputs.
void allocate(vector<File>& files,size_t budget){
    vector<File*> order;
    for(auto& f:files)order.push_back(&f);
    std::stable_sort(order.begin(),order.end(),[](auto a,auto b){return a->bytes->size()<b->bytes->size();});
    size_t left=files.size();
    for(auto f:order){
        f->take=std::min(f->bytes->size(),budget/left);
        budget-=f->take;
        --left;
    }
}

string around(const string& body,size_t n,const string& needle,size_t anchor){
    auto hit=needle.empty()?anchor:body.find(needle);
    size_t start=0;
    if(hit!=string::npos){
        auto margin=n>needle.size()?(n-needle.size())/2:0;
        start=std::min(body.size()-n,hit>margin?hit-margin:0);
    }
    return display_excerpt(body,start,n);
}
}

bool focus_enabled(const Brief& b,const Options& options){
    if(!options.guided||options.worker||options.arm!="full")return false;
    size_t bytes=0;
    for(const auto& f:b.files){
        bytes+=str(f).size();
        if(bytes>=threshold)return true;
    }
    return false;
}

Json checked_stages(const Brief& b,const Json& proposed,const Json& required){
    Json stages=arr();
    if(!proposed.is_array()||proposed.size()>10)return stages;
    for(const auto& stage:proposed){
        const auto& paths=field(stage,"paths");
        const auto& checks=field(stage,"checks");
        if(!nonempty(field(stage,"goal"))||!paths.is_array()||!checks.is_array()||
           paths.empty()||paths.size()>12||checks.empty()||checks.size()>16)continue;
        if(!std::all_of(paths.begin(),paths.end(),[&](const auto& p){
            return p.is_string()&&(has(b.outputs,str(p))||has(b.inputs,str(p)));
        }))continue;
        if(!std::all_of(checks.begin(),checks.end(),[&](const auto& c){
            return c.is_string()&&contains(required,c);
        }))continue;
        stages.push_back({{"goal",clip(text(stage,"goal"),400)},{"paths",paths},{"checks",checks}});
    }
    return stages;
}

// Unlike an event string, this key distinguishes two literals that happened
// to match the same files, and treats reordered lookups of one set alike.
void remember_view(Json& t,const Json& op,const Json& paths,const string& excerpt){
    const auto& last=field(t,"view");
    const auto& tests=field(t,"tests");
    const bool fixing=text(tests,"hash")==text(t,"hash")&&flag(tests,"sealed")&&!flag(tests,"pass");
    const bool carry=flag(t,"updated")&&has(op,"read")&&!has(op,"find")&&!has(op,"page")&&
                     paths.size()<=8&&(num(t,"edits")==0||fixing);
    Json previous;
    if(carry&&text(last,"revision")==text(t,"hash"))previous=field(last,"paths");
    t.erase("view");
    const bool journal_only=!has(op,"read")&&!has(op,"find")&&!has(op,"page");
    if(journal_only&&(has(op,"changes")||(!has(op,"history")&&!has(op,"recall"))))return;
    if(!journal_only&&flag(t,"updated"))t["fileReads"]=num(t,"fileReads")+1;
    set<string> names=paths.get<set<string>>();
    auto needle=text(op,"find");
    if(!has(op,"read")&&!has(op,"page")&&!paths.empty()&&needle.size()>=3&&needle.size()<=100){
        Json terms=Json::array({needle});
        const auto& prior=field(t,"recentFind");
        if(text(prior,"revision")==text(t,"hash")){
            for(const auto& term:field(prior,"terms")){
                if(term!=needle){terms.push_back(term);break;}
            }
        }
        t["recentFind"]={{"revision",t.at("hash")},{"terms",terms}};
    }
    auto page=field(op,"page");
    if(page.is_object())page=Json{{"path",page.at("path")},{"start",num(page,"start")}};
    auto signature=fingerprint(Json::array({t.at("hash"),t.at("updated"),names,needle,page,
                                            pick(op,{"history","recall","run"}),has(op,"done"),excerpt,
                                            field(field(t,"tests"),"checks")}));
    t["view"]={{"key",signature},{"call",t.at("calls")},{"revision",t.at("hash")},
               {"needle",clip(needle,4096)},{"page",page}};
    // Recalling an event keeps the normal stage in view. Its note is not
    // progress. A new search result in a growing journal is.
    if(journal_only)t["view"]["journalOnly"]=true;
    // The edit also touched files that were never requested. Keep the
    // requested paths distinct from the record of all touched files.
    if(has(op,"changes"))t["view"]["requested"]=paths;
    if(carry){
        t["view"]["paths"]=paths;
        if(!previous.empty())t["view"]["prior"]=previous;
    }
}

Json focused_sources(const Brief& b,const Json& t,const string& mode,vector<Part>& parts,
                     string& system,string& tail){
    const auto& files=t.at("files");
    const auto& view=field(t,"view");
    const bool planning=mode=="design";
    const auto stage=active_stage(b,t);
    const bool denied=!planning&&!field(t,"events").empty()&&
        text(t.at("events").back(),"note").starts_with("Action refused. unknown-file");
    const bool lookup=!planning&&!denied&&mode!="recover"&&has(t,"view")&&
                      !flag(view,"journalOnly")&&text(view,"revision")==text(t,"hash");
    const auto& page=field(view,"page");
    const auto needle=lookup?text(view,"needle"):"";
    vector<File> sources;
    set<string> added;
    auto add=[&](const string& name){
        if(!added.insert(name).second)return;
        const auto& body=source(b,files,name);
        sources.push_back({name,&body,0});
    };
    if(lookup){
        const auto& selected=has(view,"requested")?view.at("requested"):t.at("focus");
        for(const auto& name:selected)add(str(name));
        // A caller and a definition often arrive in alternating reads.
        // Keep one previous group only if it cannot displace requested text.
        if(!field(view,"prior").empty()&&mode!="investigate"){
            size_t used=0;
            for(const auto& f:sources)used+=f.bytes->size();
            Json carried=arr();
            for(const auto& path:view.at("prior")){
                const auto& name=str(path);
                if(added.contains(name))continue;
                auto n=source(b,files,name).size();
                if(used+n>work_budget)continue;
                add(name);used+=n;carried.push_back(name);
            }
            if(!carried.empty())tail+="\nAlso visible from the preceding read on this revision "+carried.dump()+
                ". Connect the two sides in one edit when possible.";
        }
        if(page.is_object()){
            tail+="\nRequested range of "+json_quote(text(page,"path"));
            if(mode=="recover"||mode=="investigate")
                tail+="\n"+display_excerpt(source(b,files,text(page,"path")),size_t(num(page,"start")));
        }
    }
    const bool miss=lookup&&!needle.empty()&&sources.empty()&&!page.is_object();
    if(miss)tail+="\nNo exact match for "+json_quote(clip(needle,200))+
        ". The requested behavior may need a new identifier. The source view uses the plan and current edits.";
    if(denied)tail+="\nA requested file is unavailable. The read was rejected. Paths in diagnostics may be private to the checker. Work from the listed files.";
    optional<Location> jump;
    if(!planning&&(!lookup||miss)){
        jump=diagnostic_location(b,t);
        if(jump){
            add(jump->name);
            tail+="\nPossible starting point from the latest open checks. "+json_quote(jump->name)+
                " at UTF-8 byte "+std::to_string(jump->byte)+" ("+jump->basis+
                "). Trace the caller and confirm the cause before editing.";
        }
        if(!stage.is_null())for(const auto& name:stage.at("paths"))add(str(name));
        size_t used=0;
        for(const auto& f:sources)used+=f.bytes->size();
        for(const auto& name:field(t,"editPaths")){
            if(added.contains(str(name)))continue;
            auto n=str(files.at(str(name))).size();
            if(stage.is_null()||used+n<=work_budget){
                add(str(name));
                used+=n;
            }
        }
    }
    if((!lookup||miss)&&sources.empty()){
        for(const auto& name:keys(files))add(name);
        for(const auto& name:keys(b.inputs))add(name);
    }
    allocate(sources,planning?plan_budget:work_budget);
    size_t complete=0,bytes=0;
    for(const auto& f:sources){
        auto id="F"+std::to_string(parts.size());
        const auto& raw=*f.bytes;
        string title=id+" "+json_quote(f.name)+" ("+std::to_string(raw.size())+" bytes)";
        if(raw.size()==f.take){
            ++complete;
            parts.push_back({id,title+" complete\n"+raw,99});
        }else{
            auto anchor=jump&&jump->name==f.name?jump->byte:string::npos;
            parts.push_back({id,title+" excerpt\n"+around(raw,f.take,miss?"":needle,anchor),97});
        }
        bytes+=f.take;
    }
    if(!planning&&!page.is_object()){
        auto pair=interface_pair(b,t);
        if(!pair.empty())parts.push_back({"interface",std::move(pair),93});
    }
    if(miss){
        auto hints=related_names(b,files,needle);
        if(!hints.empty())parts.push_back({"nearby",std::move(hints),94});
    }
    // When two searches alternate, the previous literal may identify
    // the other end of the call. Keep short excerpts after repeated
    // navigation, without mixing them into the exact hits or a page.
    const bool carry_match=needle.empty()||(!miss&&num(t,"fileReads")>=3);
    if((mode=="work"||mode=="alternate"||mode=="repair")&&carry_match&&!page.is_object()){
        auto trail=previous_matches(b,t,added);
        if(!trail.empty())parts.push_back({"recent",std::move(trail),91});
    }
    const size_t total=files.size()+b.inputs.size();
    tail+="\nSource view "+std::to_string(sources.size())+" of "+std::to_string(total)+
        " files. "+std::to_string(complete)+" complete. Missing or partial files still exist.";
    if(planning){
        tail+="\nAvailable open check IDs "+field(t,"required").dump();
        system+=R"(
For this large workspace include "stages" in the plan, an ordered array of small independently testable changes. Each entry has "goal" (short), "paths" (exact filenames to show together), "checks" (relevant open check IDs). Group related changes by interface. Use 2 to 6 entries. The excerpts are for orientation. Do not copy source code into the plan.)";
    }else{
        system+=R"(
Large workspace. Solve one small, testable part per edit. Start with a concrete patch as soon as the relevant code is visible. You can leave later work for the next turn. Each read selects the next source view. Use a short list of paths, find an exact symbol or page a partial file using UTF-8 byte offsets. Never replace a complete file with an excerpt. Once you have the exact lines, change them with old/new and check before moving on.
You have no private memory across turns. When switching files, include "note" in the read, find or page action. In one short sentence record the concrete finding, the symbol that connects the files and the next edit. An edit with changes can also include a note. Notes are optional and limited to 800 UTF-8 bytes. Rely on current source over earlier notes.
Trace changes across the interfaces in both directions. Preserve behavior covered by existing tests in the source files, including compatibility with older data and callers.
Each named interface must also work for an independent caller. Use the contract to decide what one element means at each boundary, even when two representations have the same type. Before editing, trace a direct call with two different items that interact. Preserve the specified roles of the existing functions. Do not silently change both ends of a call or duplicate and bypass a required transformation.)";
        if(!stage.is_null())tail+="\nSuggested next stage from the plan "+stage.dump()+
            ". Check the live failure first. Stage order is advisory.";
        if(denied||miss||mode=="recover")
            tail+="\nUse the visible diagnostics and source to fix one missing piece now. Use only declared paths. Do not request test infrastructure. If you need code from a different module, specify the exact listed path.";
        if(denied||flag(t,"loop"))
            tail+="\nIf multiple files are needed, send one read array of declared names. Paths in stack traces are not requests. A missing identifier may be part of the change to implement.";
        if(lookup&&flag(t,"loop"))
            tail+="\nThat lookup already returned this revision. Apply one concrete edit now. If evidence is missing, target a different symbol or byte range.";
        if(num(t,"fileReads")>=3&&!flag(field(t,"tests"),"pass"))
            tail+="\nYou have already requested source "+std::to_string(num(t,"fileReads"))+
                  " times on this revision. Make a small, reversible edit now. It is fine if a later change is needed to finish the feature. If blocked by a missing definition, name it in a note with your next lookup.";
        if(!field(t,"editPaths").empty()){
            tail+="\nMost recent edits "+t.at("editPaths").dump();
            if(num(t,"edits")>1){
                Json other=arr();
                for(const auto& [name,value]:files.items()){
                    if(!contains(t.at("editPaths"),name)&&has(b.files,name)&&b.files.at(name)!=value)
                        other.push_back(name);
                }
                if(!other.empty())tail+="\nEarlier edits still in effect "+other.dump();
            }
        }
    }
    return {{"selected",sources.size()},{"complete",complete},{"bytes",bytes},{"total",total}};
}
} // namespace proof
