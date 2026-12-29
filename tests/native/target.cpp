#include "script.hpp"
using namespace proof;
int main(int,char** argv){
    try{
        test::Suite s(argv[0]);
        auto& e=s.env;
        const auto files=Json{{"src/api.hpp",R"cpp(#pragma once
#include <string>
#include <vector>
using Tape=std::vector<std::string>;
)cpp"},{"src/main.cpp",R"cpp(#include "api.hpp"
#include <algorithm>
Tape simulate(const Tape& v){
    Tape out=v;
    std::reverse(out.begin(),out.end());
    return out;
}
)cpp"}};
        auto inputs=parse(R"([["a","b"],["c"],["red apple","blue","pear"]])");
        for(const auto& [p,c]:files.items())validate_source("cpp",p,str(c));
        s.rejects([](){validate_source("cpp","src/x.cpp","#include \"../x.hpp\"");},"include");
        s.rejects([](){validate_source("cpp","src/x.cpp","int main(){}");},"driver");
        s.rejects([](){input_shape("cpp",Json::array({"a\tb"}));},"delimiter");
#ifdef __APPLE__
        auto r=run_cases(e,"cpp",files,inputs);
        if(!flag(r,"ok"))std::cerr<<text(r,"stage")<<" "<<clip(text(r,"error"),420)<<"\n";
        s.check(flag(r,"ok")&&same(r.at("outputs"),parse(R"([["b","a"],["c"],["pear","blue","red apple"]])")),"cpp-roundtrip");
        auto broken=files;
        broken["src/main.cpp"]="syntax mistake";
        auto failure=run_cases(e,"cpp",broken,inputs);
        s.check(!flag(failure,"ok")&&text(failure,"stage")=="cpp"&&text(failure,"error").find(e.root.string())==string::npos,"compiler-diagnostic");
#else
        s.rejects([&](){run_cases(e,"cpp",files,inputs);},"no-unisolated-fallback");
#endif
        std::cout<<s.passed<<" source checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
