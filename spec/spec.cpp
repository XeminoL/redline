#include "../src/judge.hpp"
#include "../src/parse.hpp"
#include "../src/sheet.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace redline;

namespace {

struct Pair {
    const char* before;
    const char* after;
    Verdict expected;
};

struct Step {
    const char* before;
    const char* after;
    Verdict expected;
};

struct Page {
    const char* text;
    std::vector<std::string> statuses;
};

constexpr Verdict SAME = Verdict::Same;
constexpr Verdict DIFFER = Verdict::Differ;
constexpr Verdict GAINS = Verdict::Gains;

const std::vector<Pair> EXPRESSIONS{
    {"(a+b)^2", "a^2+2ab+b^2", SAME},
    {"(a+b)^2", "a^2+b^2", DIFFER},
    {"(x-3)(x+3)", "x^2-9", SAME},
    {"(x-3)(x+3)", "x^2-6x-9", DIFFER},
    {"2(x+4)", "2x+8", SAME},
    {"2(x+4)", "2x+4", DIFFER},
    {"-(x-5)", "-x+5", SAME},
    {"-(x-5)", "-x-5", DIFFER},
    {"(x^2-1)/(x-1)", "x+1", SAME},
    {"(x+2)/x", "2", DIFFER},
    {"sqrt(a^2+b^2)", "a+b", DIFFER},
    {"sqrt(4x^2)", "2x", SAME},
    {"ln(ab)", "ln(a)+ln(b)", SAME},
    {"ln(a+b)", "ln(a)ln(b)", DIFFER},
    {"ln(a^3)", "3ln(a)", SAME},
    {"exp(a+b)", "exp(a)exp(b)", SAME},
    {"exp(2x)", "exp(x)^2", SAME},
    {"exp(x)^2", "exp(x^2)", DIFFER},
    {"sin(x)^2+cos(x)^2", "1", SAME},
    {"sin(2x)", "2sin(x)", DIFFER},
    {"sin(2x)", "2sin(x)cos(x)", SAME},
    {"cos(2x)", "1-2sin(x)^2", SAME},
    {"1/(a+b)", "1/a+1/b", DIFFER},
    {"1/a+1/b", "(a+b)/(ab)", SAME},
    {"x^a x^b", "x^(a+b)", SAME},
    {"(x^a)^b", "x^(ab)", SAME},
    {"x^a+x^b", "x^(a+b)", DIFFER},
    {"(2x)^3", "2x^3", DIFFER},
    {"(2x)^3", "8x^3", SAME},
    {"x/(x+y)", "1/y", DIFFER},
    {"tan(x)", "sin(x)/cos(x)", SAME},
    {"(a-b)^3", "a^3-3a^2b+3ab^2-b^3", SAME},
    {"(a-b)^3", "a^3-b^3", DIFFER},
    {"x^2-5x+6", "(x-2)(x-3)", SAME},
    {"x^2-5x+6", "(x+2)(x+3)", DIFFER},
    {"(x+1)^2-(x-1)^2", "4x", SAME},
    {"3x+2x", "5x", SAME},
    {"3x*2x", "6x", DIFFER},
    {"3x*2x", "6x^2", SAME},
    {"sqrt(x)sqrt(x)", "x", SAME},
    {"(1+x)^10", "1+10x+45x^2+120x^3+210x^4+252x^5+210x^6+120x^7+45x^8+10x^9+x^10", SAME},
    {"(1+x)^10", "1+10x+45x^2+120x^3+210x^4+252x^5+210x^6+120x^7+45x^8+10x^9+x^10+0.000001x^3", DIFFER},
    {"a/b+c/d", "(a+c)/(b+d)", DIFFER},
    {"sqrt(a)+sqrt(b)", "sqrt(a+b)", DIFFER},
    {"(x^3)^2", "x^5", DIFFER},
    {"x^2 x^3", "x^6", DIFFER},
    {"2^3*2^2", "2^5", SAME},
    {"-x^2", "x^2", DIFFER},
    {"(-x)^2", "x^2", SAME},
    {"log(100)", "2", SAME},
    {"ln(e^2)", "2", SAME},
    {"sqrt(8)", "2sqrt(2)", SAME},
    {"sqrt(12)", "3sqrt(2)", DIFFER},
    {"0,5x", "x/2", SAME},
    {"x\u00b2\u22121", "(x\u22121)(x+1)", SAME},
    {"2\u00b73", "6", SAME},
    {"sin^2 x + cos^2 x", "1", SAME},
    {"\u221a(x\u00b2)", "x", SAME},
    {"x**2 - 1", "(x - 1)*(x + 1)", SAME},
    {"\u03c0r^2", "pi r r", SAME},
    {"sqrt(x-3)^2", "x-3", SAME},
    {"ln(x-5) - ln(x-6)", "ln((x-5)/(x-6))", SAME},
    {"sqrt(x-3)^2", "3-x", DIFFER},
};

const std::vector<Step> EQUATIONS{
    {"2x+3=7", "2x=4", SAME},
    {"2x+3=7", "2x=7+3", DIFFER},
    {"2x=4", "x=2", SAME},
    {"x^2=4", "x=2", DIFFER},
    {"sqrt(x+2)=x", "x+2=x^2", GAINS},
    {"(x-2)^3=0", "x=2", SAME},
    {"x(x-1)=0", "x-1=0", DIFFER},
    {"x+y=5", "x=5-y", SAME},
    {"x+y=5", "x=5+y", DIFFER},
    {"x/3 + 1 = 2", "x + 3 = 6", SAME},
    {"3(x-1) = 2(x+1)", "3x - 3 = 2x + 2", SAME},
    {"3(x-1) = 2(x+1)", "3x - 1 = 2x + 2", DIFFER},
    {"x^2 - 5x + 6 = 0", "(x-2)(x-3) = 0", SAME},
    {"(x-2)(x-3) = 0", "x = 2", DIFFER},
};

const std::vector<Page> PAGES{
    {"(x+1)^2\n= x^2+2x+1\n= x^2+1", {"start", "same", "red"}},
    {"2x+3=7\n2x=4\nx=2", {"start", "same", "same"}},
    {"2x+3=7\n2x=10\nx=5", {"start", "red", "after"}},
    {"(a+b)^2 = a^2+2ab+b^2 = a^2+b^2", {"red"}},
    {"x+1\n\nx+2", {"start", "gap", "start"}},
    {"2x+\nx", {"bad", "start"}},
    {"(x+1)(x-1)\nx^2-1\nx^2+1\nx^2+1", {"start", "same", "red", "after"}},
};

int failures = 0;

void expect(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

const char* name(Verdict verdict) {
    switch (verdict) {
    case Verdict::Same:
        return "same";
    case Verdict::Differ:
        return "differ";
    case Verdict::Unsure:
        return "unsure";
    case Verdict::Gains:
        return "gains";
    }
    return "?";
}

void checkExpressions() {
    for (const Pair& pair : EXPRESSIONS) {
        Finding finding = compareExpressions(*parseExpression(pair.before), *parseExpression(pair.after));
        expect(finding.verdict == pair.expected,
               std::string{pair.before} + "  vs  " + pair.after + "  got " + name(finding.verdict) + " " + finding.note);
    }
}

void checkEquations() {
    for (const Step& step : EQUATIONS) {
        Line before = parseLine(step.before);
        Line after = parseLine(step.after);
        Finding finding = compareEquations(*before.parts[0], *before.parts[1], *after.parts[0], *after.parts[1]);
        expect(finding.verdict == step.expected,
               std::string{step.before} + "  ->  " + step.after + "  got " + name(finding.verdict) + " " + finding.note);
    }
}

std::vector<std::string> statuses(const std::string& json) {
    std::vector<std::string> found;
    std::size_t at = 0;
    while ((at = json.find("\"s\":\"", at)) != std::string::npos) {
        at += 5;
        found.push_back(json.substr(at, json.find('"', at) - at));
    }
    return found;
}

void checkPages() {
    for (const Page& page : PAGES) {
        std::string json = checkSheet(page.text);
        expect(statuses(json) == page.statuses, std::string{"page "} + page.text + "  got " + json);
    }
}

void checkNumbers() {
    DoubleDouble one{1.0};
    expect(std::abs(toDouble(exp(one) - EULER)) < 1e-29, "exp(1)");
    expect(std::abs(toDouble(log(EULER) - one)) < 1e-29, "log(e)");
    expect(std::abs(toDouble(sineCosine(PI).sine)) < 1e-29, "sin(pi)");
    DoubleDouble root = sqrt(DoubleDouble{2.0});
    expect(std::abs(toDouble(root * root - 2.0)) < 1e-29, "sqrt(2)");
    expect(std::abs(toDouble(atan2(DoubleDouble{1.0}, DoubleDouble{1.0}) * 4.0 - PI)) < 1e-29, "atan2(1,1)");
}

const std::vector<std::pair<const char*, const char*>> DRAWINGS{
    {"3x - 2x", "3<i>x</i> \u2212 2<i>x</i>"},
    {"-(2x)", "\u22122<i>x</i>"},
    {"a - (b + c)", "<i>a</i> \u2212 (<i>b</i> + <i>c</i>)"},
    {"2*-x", "2(\u2212<i>x</i>)"},
    {"x*2", "<i>x</i>\u00b72"},
    {"(x+1)^2", "(<i>x</i> + 1)<sup>2</sup>"},
};

void checkDrawings() {
    for (const auto& [text, html] : DRAWINGS) {
        std::string drawn = toHtml(*parseExpression(text));
        expect(drawn == html, std::string{"draw "} + text + "  got " + drawn);
    }
}

void checkErrors() {
    for (const char* text : {"2x+", "(x+1", "x+1)", "x $ 2", "", "*x"}) {
        bool thrown = false;
        try {
            parseLine(text);
        } catch (const ParseError&) {
            thrown = true;
        }
        expect(thrown, std::string{"parse error for '"} + text + "'");
    }
}

}

int main() {
    checkNumbers();
    checkErrors();
    checkDrawings();
    checkExpressions();
    checkEquations();
    checkPages();
    std::size_t total = 5 + 6 + DRAWINGS.size() + EXPRESSIONS.size() + EQUATIONS.size() + PAGES.size();
    std::printf("%-8s %zu\n%-8s %d\n", "checks", total, "failed", failures);
    return failures == 0 ? 0 : 1;
}