#pragma once

#include "tree.hpp"

#include <stdexcept>
#include <string_view>
#include <vector>

namespace redline {

class ParseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct Line {
    bool leading = false;
    std::vector<Tree> parts;
};

Line parseLine(std::string_view text);
Tree parseExpression(std::string_view text);

}