#include "project.hpp"
#include "prefix.hpp"
#include <unicode/utf8.h>
#include <unicode/unorm2.h>
#include <unicode/ustring.h>
#include <cstdio>

namespace proof {
namespace {
string code(string_view value,size_t pos){
    if(pos>=value.size())return "END";
    int32_t n=static_cast<int32_t>(pos);UChar32 cp;
    U8_NEXT(value.data(),n,static_cast<int32_t>(value.size()),cp);
    char out[16];
    std::snprintf(out,sizeof out,"U+%04X",unsigned(cp));
    return out;
}
bool same_nfc(string_view a,string_view b){
    require(a.size()<INT32_MAX&&b.size()<INT32_MAX,"unicode-input-too-long");
    vector<UChar> left(a.size()+1),right(b.size()+1);
    UErrorCode status=U_ZERO_ERROR;
    int32_t n=0,m=0;
    u_strFromUTF8(left.data(),left.size(),&n,a.data(),a.size(),&status);
    u_strFromUTF8(right.data(),right.size(),&m,b.data(),b.size(),&status);
    const auto* form=unorm2_getNFCInstance(&status);
    require(U_SUCCESS(status),"invalid-comparison-input");
    auto normalize=[&](auto& input,int32_t count){
        const auto size=unorm2_normalize(form,input.data(),count,nullptr,0,&status);
        require(status==U_BUFFER_OVERFLOW_ERROR||U_SUCCESS(status),"unicode-comparison-error");
        status=U_ZERO_ERROR;
        vector<UChar> result(size);
        if(size)unorm2_normalize(form,input.data(),count,result.data(),size,&status);
        require(U_SUCCESS(status),"unicode-comparison-error");
        return result;
    };
    const auto first=normalize(left,n);
    return first==normalize(right,m);
}
Json locate(const Json& expected,const Json& actual,const string& path){
    if(expected.is_array()&&actual.is_array()){
        size_t n=std::min(expected.size(),actual.size());
        for(size_t i=0;i<n;++i)if(!same(expected[i],actual[i]))return locate(expected[i],actual[i],path+"["+std::to_string(i)+"]");
        if(expected.size()!=actual.size())return {{"path",path},{"wantLength",expected.size()},{"gotLength",actual.size()}};
    }
    if(expected.is_object()&&actual.is_object()){
        for(const auto& [key,value]:expected.items()){
            const string sub=path+"["+json_quote(key)+"]";
            if(!has(actual,key))return {{"path",sub},{"reason","missing"}};
            if(!same(value,actual[key]))return locate(value,actual[key],sub);
        }
        for(const auto& [key,value]:actual.items())if(!has(expected,key))return {{"path",path+"["+json_quote(key)+"]"},{"reason","extra"}};
    }
    Json diff{{"path",path},{"expected",clip(expected.dump(),400)},{"actual",clip(actual.dump(),400)}};
    if(expected.is_string()&&actual.is_string()){
        const auto& a=str(expected);const auto& b=str(actual);
        size_t i=matched_prefix(a,b);
        while(i&&i<a.size()&&(static_cast<unsigned char>(a[i])&192)==128)--i;
        int32_t k=0,units=0,chars=0;
        while(size_t(k)<i){
            UChar32 cp;U8_NEXT(a.data(),k,static_cast<int32_t>(a.size()),cp);
            units+=cp>65535?2:1;chars++;
        }
        diff["byte"]=i;diff["scalar"]=chars;diff["utf16"]=units;
        diff["expectedCode"]=code(a,i);diff["actualCode"]=code(b,i);
        // Keep exact bytes authoritative. Canonical equivalence is a diagnostic only.
        diff["sameNFC"]=same_nfc(a,b);
    }
    return diff;
}
}
Json compare_case(const Json& expected,const Json& actual){
    if(same(expected,actual))return nullptr;
    return locate(expected,actual,"$");
}
} // namespace proof
