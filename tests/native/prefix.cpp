// Compare every possible first-difference position and place both inputs against guard pages.
#include "prefix.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
using namespace proof;
namespace {
struct Pages {
    size_t n=size_t(sysconf(_SC_PAGESIZE));
    char* base=static_cast<char*>(mmap(nullptr,n*3,PROT_NONE,MAP_PRIVATE|MAP_ANON,-1,0));
    Pages(){
        if(base==MAP_FAILED||mprotect(base+n,n,PROT_READ|PROT_WRITE))std::abort();
    }
    char* end(){return base+2*n;}
    ~Pages(){munmap(base,n*3);}
};
}
int main(){
    size_t checks=0;
    Pages a,b;
    auto check=[&](const char* x,const char* y,size_t n,size_t pos){
        if(portable_prefix(x,y,n)!=pos||matched_prefix({x,n},{y,n})!=pos)std::abort();
#ifdef PROOFLOOP_VECTOR
        if(proof_prefix(x,y,n)!=pos)std::abort();
#endif
        ++checks;
    };
    for(auto align:{0u,1u,7u,15u,32u}){
        for(size_t n=0;n<514;n++){
            auto x=a.end()-n;
            auto y=b.end()-n-align;
            for(size_t i=0;i<n;++i)x[i]=y[i]=char(37*i+align);
            check(x,y,n,n);
            for(size_t i=0;i<n;i++){
                x[i]^=char(1<<(i%8));
                check(x,y,n,i);check(y,x,n,i);
                x[i]^=char(1<<(i%8));
            }
        }
    }
    std::mt19937 rng(704);
    for(int k=0;k<2000;++k){
        size_t n=rng()%(a.n-64)+1;
        auto x=a.end()-n-rng()%32;
        auto y=b.end()-n-rng()%32;
        for(size_t i=0;i<n;i++)x[i]=y[i]=char(rng());
        const size_t p=rng()%n;
        for(size_t i=p;i<n;i+=1+rng()%29)y[i]^=char(1+rng()%255);
        check(x,y,n,p);
    }
    std::cout<<checks<<" prefix cases passed\n";
}
