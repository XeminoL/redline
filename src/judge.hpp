#pragma once

#include "tree.hpp"

#include <string>

namespace redline {

enum class Verdict { Same, Differ, Unsure, Gains };

struct Finding {
    Verdict verdict;
    std::string note;
};

Finding compareExpressions(const Node& before, const Node& after);
Finding compareEquations(const Node& beforeLeft, const Node& beforeRight, const Node& afterLeft, const Node& afterRight);

}