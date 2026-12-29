// Standalone calibration code. No definitions in this folder are linked into proofloop.
#pragma once
#include "../transfer/set.hpp"
namespace questions {
using namespace transfer;
struct Task:Exercise {
    Json probes=arr(),correct=arr();
    void ask(Json prompt,Json value){
        probes.push_back(std::move(prompt));correct.push_back(std::move(value));
    }
};
Task marquee(unsigned);
Task cairn(unsigned);
} // namespace questions
