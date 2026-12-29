// Transfer study. None of these files are linked into the model runtime.
// Stage inputs and calibrate the scorer before the first model call.
#pragma once
#include "project.hpp"
#include <numeric>
#include <queue>
#include <random>
#include <sstream>
#include <tuple>

namespace transfer {
using namespace proof;
using std::to_string;
using Tape=vector<string>;
struct Draw {
    std::mt19937 gen;
    explicit Draw(unsigned seed):gen(seed){}
    // Keep a draw reproducible across standard libraries.
    int below(int n){
        require(n>0,"invalid-sample-size");
        const auto bound=uint32_t(n);
        uint32_t v;
        do{v=gen();}while(v<uint32_t(-bound)%bound);
        return int(v%bound);
    }
    template<class V>void mix(V& a){
        for(size_t n=a.size();n>1;--n)std::swap(a[n-1],a[size_t(below(int(n)))]);
    }
};
inline string pad(int n,size_t width){
    auto s=to_string(n);
    return string(width>s.size()?width-s.size():0,'0')+s;
}
inline Json equal_to(string id,string path,Json expected){
    return {{"id",id},{"path",path},{"equals",std::move(expected)}};
}
inline Json test(string id,string sql){return {{"id",id},{"sql",sql}};}
inline string from(string path){
    require(path.find('\'')==string::npos,"bad-synthetic-input");
    return "(SELECT content FROM files WHERE path='"+path+"')";
}
inline string replace_once(string s,const string& needle,const string& replacement){
    auto p=s.find(needle);
    require(!needle.empty()&&p!=string::npos&&s.find(needle,p+needle.size())==string::npos,"ambiguous-replacement");
    s.replace(p,needle.size(),replacement);
    return s;
}
struct Exercise {
    string id,request,update,contract;
    bool code=false;
    Json inputs=obj(),outputs=obj(),initial=obj(),open=arr(),audit=arr();
    vector<Json> solutions,defects;
    Json scale=obj();
    void input(const string& path,const Json& value){ inputs[path]=value.dump()+"\n"; }
    void defect(string path,string content){
        auto v=solutions.front();
        v[path]=std::move(content);
        defects.push_back(std::move(v));
    }
    void document(const string& path,const Json& value){defect(path,value.dump());}
    Json plan()const{
        return {{"format","proofloop/1"},{"synthetic",true},{"id",id},{"request",request},
                {"update",update},{"contract",contract},{"stack",code?"cpp":"artifact"},
                {"inputs",keys(inputs)},{"outputs",outputs},{"checks",open},{"audit",audit}};
    }
};
Exercise cirrus(unsigned);
Exercise moraine(unsigned);
Exercise trestle(unsigned);
Exercise saffron(unsigned);
Exercise spindle(unsigned);
Exercise orrery(unsigned);
} // namespace transfer
