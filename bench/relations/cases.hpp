// Independent inputs, full solutions and fault controls for the comparison study.
// The inference executable has no dependency on this directory.
#pragma once
#include "../reviews/suite.hpp"
namespace relationships {
using namespace reviews;
Case harvest(unsigned);
Case tern(unsigned);
Case anvil(unsigned);
Case ravel(unsigned);
inline std::array<Case(*)(unsigned),4> cohort(){return {harvest,tern,anvil,ravel};}
}
