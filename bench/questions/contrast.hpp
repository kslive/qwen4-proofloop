// Compare an independent hypothesis with two observed behaviors.
// No scores, reviewer conclusions, source files or author labels enter this comparison.
#pragma once
#include "base.hpp"
namespace questions {
using namespace proof;
inline Json contrast(const Json& guess,const Json& left,const Json& right){
    require(guess.is_array()&&!guess.empty()&&left.is_array()&&right.is_array()&&
            guess.size()==left.size()&&left.size()==right.size(),"incomplete-contrast");
    i64 shared=0,conflict=0,l=0,r=0,other=0;
    for(size_t i=0;i<guess.size();++i){
        const bool a=same(guess[i],left[i]), b=same(guess[i],right[i]);
        if(same(left[i],right[i])){
            if(a)++shared;else ++conflict;
        }else if(a)++l;
        else if(b)++r;
        else ++other;
    }
    // A witness supports one side only if all of its examples match that side.
    // These are inspection hints. No branch authorizes acceptance.
    const string action=conflict||other?"question-premise":l&&r?"split":l?"inspect-right":r?"inspect-left":"tie";
    return {{"action",action},{"same",shared},{"commonConflict",conflict},{"leftOnly",l},{"rightOnly",r},{"neither",other}};
}
inline void contrast_tests(){
    auto a=Json::array({4,6}),b=Json::array({4,7}),c=Json::array({2,7});
    require(text(contrast(a,a,a),"action")=="tie","agreement-is-not-selection");
    require(text(contrast(a,a,b),"action")=="inspect-right","right-witness");
    require(text(contrast(a,b,a),"action")=="inspect-left","left-witness");
    require(text(contrast(b,a,c),"action")=="split","opposing-witnesses");
    require(text(contrast(c,a,b),"action")=="question-premise","common-conflict");
    require(text(contrast(Json::array({4,8}),a,b),"action")=="question-premise","unknown-alternative");
    const auto value=Json::array({nullptr,0,"0",obj(),arr()});
    auto mutated=value;mutated[1]=false;
    require(num(contrast(value,value,mutated),"leftOnly")==1,"typed-values");
    for(auto invalid:{arr(),obj(),Json::array({4})}){
        bool refused=false;
        try{(void)contrast(invalid,a,b);}catch(const Error&){refused=true;}
        require(refused,"misaligned-prediction");
    }
}
} // namespace questions
