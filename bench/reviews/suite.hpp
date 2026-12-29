// Standalone generator and independent scoring controls. Never link
// the solutions or the defective programs into the inference executable.
#pragma once
#include "../transfer/set.hpp"
namespace reviews {
using namespace transfer;
struct Case:Exercise {
    string language="artifact";
    vector<string> faults;
    Json manifest()const{
        auto value=plan();value["stack"]=language;
        return value;
    }
    void mutate(const string& label,const Json& files){
        faults.push_back(label);defects.push_back(files);
    }
    void mutate(const string& label,const string& path,const string& needle,const string& replacement){
        auto v=solutions.at(0);v[path]=replace_once(text(v,path),needle,replacement);
        mutate(label,v);
    }
};
inline Json example(const Tape& script,const Tape& output){
    return {{"input",script},{"expected",output}};
}
inline Json group(const string& id,Json cases){return {{"id",id},{"cases",std::move(cases)}};}
Case umbra(unsigned);
Case carousel(unsigned);
Case waypost(unsigned);
Case shuttle(unsigned);
} // namespace reviews
