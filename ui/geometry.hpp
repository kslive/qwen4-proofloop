#pragma once
#include "base.hpp"
namespace proof {
Json inspect_frame(const Environment&,const fs::path& stem);
Json target_plan(const Json& frame,const Json& action);
}
