#include "prefix.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
namespace proof {
// Unaligned input is legal. No loads before or after either view.
std::size_t portable_prefix(const char* x,const char* y,std::size_t n){
    std::size_t k=0;
    while(n-k>=128&&std::memcmp(x+k,y+k,128)==0)k+=128;
    while(n-k>=8){
        std::uint64_t left,right;
        std::memcpy(&left,x+k,8);
        std::memcpy(&right,y+k,8);
        std::uint64_t bits=left^right;
        if(bits){
            if constexpr(std::endian::native==std::endian::little)return k+std::countr_zero(bits)/8;
            else break;
        }
        k+=8;
    }
    while(k<n&&x[k]==y[k])k++;
    return k;
}
std::size_t matched_prefix(std::string_view a,std::string_view b){
    const auto n=std::min(a.size(),b.size());
#ifdef PROOFLOOP_VECTOR
#ifdef __aarch64__
    if(n>=512&&n<=8192)return proof_prefix(a.data(),b.data(),n);
#else
    if(n>=256)return proof_prefix(a.data(),b.data(),n);
#endif
#endif
    if(!n)return 0;
    return std::size_t(std::mismatch(a.data(),a.data()+n,b.data()).first-a.data());
}
}
