#include "sheet.hpp"

#include <emscripten/emscripten.h>

#include <string>

namespace {

std::string reply;

}

extern "C" EMSCRIPTEN_KEEPALIVE const char* check(const char* text) {
    reply = redline::checkSheet(text);
    return reply.c_str();
}