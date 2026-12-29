#include "engine.hpp"

namespace proof {
namespace {
bool data_only(const string& mode,const Json& value){
    // No instruction, review, acknowledgement, query or write can use this path.
    // The usual semantic validator still checks every field and the current phase.
    if(mode=="forecast")return exactly(value,{"predictions","evidence"})&&
        field(value,"predictions").is_array()&&nonempty(field(value,"evidence"));
    if(mode!="explore"&&mode!="work"&&mode!="repair"&&mode!="alternate"&&mode!="investigate"&&mode!="recover")
        return false;
    return value.size()==1&&only(value,{"read","find","inspect","compare","history","page","recall"});
}
}
optional<DataFrame> data_frame(const string& mode,string_view raw){
    // First establish the *complete* root, then inspect the suffix. Never search
    // for a valid subsequence inside a broken, prefixed or multi-object response.
    if(raw.find('\0')!=string_view::npos)return std::nullopt;
    const auto start=raw.find_first_not_of(" \n\r\t");
    if(start==string_view::npos||raw[start]!='{')return std::nullopt;
    string close;
    size_t max_depth=0;
    bool quoted=false,escaped=false;
    for(size_t i=start;i<raw.size();++i){
        const auto c=raw[i];
        if(quoted){
            if(escaped)escaped=false;
            else if(c=='\\')escaped=true;
            else if(c=='"')quoted=false;
            continue;
        }
        if(c=='"')quoted=true;
        else if(c=='{'||c=='['){
            if(close.size()>=128)return std::nullopt;
            close.push_back(c=='{'?'}':']');
            max_depth=std::max(max_depth,close.size());
        }else if(c=='}'||c==']'){
            if(close.empty()||c!=close.back())return std::nullopt;
            close.pop_back();
            if(!close.empty())continue;
            const auto body=raw.substr(start,i+1-start);
            const auto tail=trim(raw.substr(i+1));
            if(tail.empty()||tail.size()>max_depth||tail.find_first_not_of("]}")!=string::npos||
                tail.back()!='}')return std::nullopt;
            try{
                const auto value=parse(body);
                if(!data_only(mode,value))return std::nullopt;
                return DataFrame{value,Json{{"mode",mode},{"byte",start},{"length",body.size()},
                    {"object",sha(body)},{"suffix",tail},{"source",sha(raw)}}};
            }catch(const Error&){return std::nullopt;}
        }
    }
    return std::nullopt;
}
i64 frame_count(const Json& state){
    i64 n=0;
    for(const auto& item:field(state,"meter"))if(has(item,"dataFrame"))++n;
    return n;
}
} // namespace proof
