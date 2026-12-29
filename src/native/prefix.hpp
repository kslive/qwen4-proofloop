#pragma once
#include <cstddef>
#include <string_view>
namespace proof {
using Prefix = std::size_t (*)(const char*,const char*,std::size_t);
std::size_t portable_prefix(const char*,const char*,std::size_t);
std::size_t matched_prefix(std::string_view,std::string_view);
#ifdef PROOFLOOP_VECTOR
extern "C" std::size_t proof_prefix(const char*,const char*,std::size_t);
#endif
}
