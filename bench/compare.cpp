// Standalone kernel microbenchmark. Model generation time is outside this measurement.
#include "prefix.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <random>
#include <string>
#include <vector>
using namespace proof;
using namespace std::chrono;
namespace {
size_t simple(const char* x,const char* y,size_t n){
    return size_t(std::mismatch(x,x+n,y).first-x);
}
struct Pair {std::string a,b;size_t n;};
double time_ns(Prefix fn,const std::vector<Pair>& inputs,size_t repeat){
    size_t result=0;
    auto start=steady_clock::now();
    for(size_t r=0;r<repeat;r++)for(const auto& p:inputs){
        auto pos=fn(p.a.data(),p.b.data(),p.a.size());
        if(pos!=p.n)std::abort();
        result+=pos;
    }
    auto elapsed=duration<double,std::nano>(steady_clock::now()-start).count();
    if(result==0)std::abort();
    return elapsed/(repeat*inputs.size());
}
}
int main(int argc,char** argv){
    std::string source;
    if(argc>1){
        std::ifstream in(argv[1]);
        source.assign(std::istreambuf_iterator<char>(in),{});
        if(source.empty())return 2;
    }else source="this text is a deterministic seed for a repeated file. ";
    while(source.size()<1048576)source+=source;
    std::mt19937 rng(90423);
    std::vector<Prefix> variants{simple,portable_prefix};
#ifdef PROOFLOOP_VECTOR
    variants.push_back(proof_prefix);
#endif
    std::cout<<"bytes,naive_ns,portable_ns";
    if(variants.size()>2)std::cout<<",asm_ns";
    std::cout<<'\n'<<std::fixed<<std::setprecision(2);
    for(auto n:{32u,64u,256u,1024u,4096u,65536u,1048576u}){
        std::vector<Pair> cases;
        for(unsigned i=0;i<16;++i){
            auto a=source.substr(0,n),b=a;
            size_t pos=i%4==0?n:i%4==1?n-1:rng()%n;
            if(pos<n)b[pos]^=1;
            cases.push_back({std::move(a),std::move(b),pos});
        }
        size_t repeat=std::max(size_t(1),size_t(4194304)/(n*cases.size()));
        std::array<std::vector<double>,3> readings;
        for(unsigned round=0;round<12;++round){
            for(unsigned k=0;k<variants.size();++k){
                size_t id=(k+round)%variants.size();
                double duration=time_ns(variants[id],cases,repeat);
                if(round>=3)readings[id].push_back(duration);
            }
        }
        std::cout<<n;
        for(size_t k=0;k<variants.size();k++){
            auto& data=readings[k];
            std::sort(data.begin(),data.end());
            std::cout<<','<<data[4];
        }
        std::cout<<'\n';
    }
}
