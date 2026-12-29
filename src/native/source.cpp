// Cheap source diagnostics. These never replace the process sandbox.
// Check identifiers in the translation unit, not words in prose or samples.
#include "project.hpp"
#include <cctype>
#include <regex>

namespace proof {
namespace {
bool digit(char c){return c>='0'&&c<='9';}
bool ident(char c){return std::isalnum(static_cast<unsigned char>(c))||c=='_'||static_cast<unsigned char>(c)>=128;}
struct Lines {
    string data;
    vector<size_t> first;
    explicit Lines(string_view src){
        first.push_back(0);
        data.reserve(src.size());
        for(size_t i=0;i<src.size();++i){
            if(src[i]!='\n'&&src[i]!='\r'){data+=src[i];continue;}
            if(src[i]=='\r'&&i+1<src.size()&&src[i+1]=='\n')++i;
            auto at=data.find_last_not_of(" \t\v\f");
            if(at!=string::npos&&data[at]=='\\'){
                require(at+1==data.size(),"remove-trailing-space-after-line-continuation");
                data.pop_back();
            }else data+='\n';
            first.push_back(data.size());
        }
    }
    string location(const string& name,size_t index)const{
        auto file=fs::path(name).filename().string();
        if(file.size()>46)file=file.substr(0,23)+"..."+file.substr(file.size()-20);
        size_t n=size_t(std::upper_bound(first.begin(),first.end(),index)-first.begin());
        return file+" line "+std::to_string(n);
    }
};
}
void check_cpp(const string& name,string_view content){
    static const std::regex forbidden(R"(\b(main|asm|__asm__|__asm|__attribute__|__builtin_[a-z_]+|fork|exec[a-z]*|system|exit|abort|open|read|write|printf|fopen|scanf|cin|cout|cerr|socket|dlopen|syscall|getenv|environ|stdin|stderr|stdout|import|__FILE__|__has_include)\b)");
    static const std::regex directive(R"rx(^#\s*(pragma\s+once|include\s*(<[a-z][a-z0-9_]*>|"[a-zA-Z0-9_-]+\.hpp"))\s*$)rx");
    Lines joined(content);
    const auto& s=joined.data;
    const auto n=s.size();
    string code=s,headers=s;
    auto clear=[&](size_t i,size_t end,bool comment){
        for(;i<end;i++)if(s[i]!='\n'){
            code[i]=' ';
            if(comment)headers[i]=' ';
        }
    };
    for(size_t i=0;i<n;){
        size_t start=i;
        if(s.compare(i,2,"//")==0){
            i=std::min(n,s.find('\n',i+2));clear(start,i,true);continue;
        }
        if(s.compare(i,2,"/*")==0){
            i=s.find("*/",i+2);
            if(i==string::npos)throw Error("unclosed comment in "+joined.location(name,start));
            i+=2;clear(start,i,true);continue;
        }
        // Raw string delimiters are bounded by the language. Preserve header
        // text so that include validation can still inspect the local path.
        if(s.compare(i,2,"R\"")==0){
            const auto open=s.find('(',i+2);
            if(open==string::npos||open-i-2>16)throw Error("invalid raw delimiter in "+joined.location(name,i));
            auto delim=s.substr(i+2,open-i-2);
            require(delim.find_first_of(" \\\t\n\r\f\v)")==string::npos,"invalid-raw-delimiter");
            string suffix=")"+delim+"\"";
            auto close=s.find(suffix,open+1);
            if(close==string::npos)throw Error("unclosed raw literal in "+joined.location(name,i));
            i=close+suffix.size();clear(start,i,true);
            headers[start]='r';continue;
        }
        if(digit(s[i])&&(i==0||!ident(s[i-1]))){
            // Treat apostrophes inside C++ numeric literals as separators.
            ++i;
            while(i<n&&(ident(s[i])||s[i]=='.'||(s[i]=='\''&&i+1<n&&ident(s[i+1]))))++i;
            continue;
        }
        if(s[i]=='"'||s[i]=='\''){
            const char quote=s[i++];
            bool closed=false;
            while(i<n&&s[i]!='\n'){
                if(s[i]=='\\'&&i+1<n){i+=2;continue;}
                if(s[i++]==quote){closed=true;break;}
            }
            if(!closed)throw Error("unclosed literal in "+joined.location(name,start));
            clear(start,i,false);continue;
        }
        ++i;
    }
    for(size_t start=0;start<n;){
        const size_t end=std::min(n,headers.find('\n',start));
        auto line=string_view(headers).substr(start,end-start);
        auto off=line.find_first_not_of(" \t\v\f");
        if(off!=string::npos&&(line[off]=='#'||line.substr(off,2)=="%:")){
            if(line.find("<bits/stdc++.h>")!=string_view::npos)
                throw Error("nonportable-GNU-header-use-individual-standard-headers-such-as-vector-string-algorithm-and-limits");
            if(!std::regex_match(trim(line),directive))
                throw Error("unsupported Cpp directive in "+joined.location(name,start+off));
            clear(start,end,false);
        }
        start=end+1;
    }
    std::smatch m;
    if(std::regex_search(code,m,forbidden))
        throw Error("unsupported Cpp identifier "+clip(m[0].str(),26)+" in "+joined.location(name,size_t(m.position())));
}
} // namespace proof
