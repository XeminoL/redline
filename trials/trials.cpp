#include "judge.hpp"
#include "parse.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace redline;

namespace {

__extension__ typedef unsigned __int128 Big;

constexpr int SLIP_FROM = 5;
constexpr int SLIP_TO = 120;
constexpr int SLIP_STEP = 5;
constexpr int SHOWN_MISSES = 12;

struct Tally {
    int pairs = 0;
    int same = 0;
    int red = 0;
    int unsure = 0;
    double seconds = 0.0;
};

std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream stream{line};
    std::string part;
    while (std::getline(stream, part, '\t')) {
        parts.push_back(part);
    }
    return parts;
}

std::string percent(int part, int whole) {
    char text[16];
    std::snprintf(text, sizeof text, "%.2f", whole == 0 ? 0.0 : 100.0 * part / whole);
    return text;
}

const char* word(Verdict verdict) {
    switch (verdict) {
    case Verdict::Same:
        return "same";
    case Verdict::Differ:
        return "red";
    case Verdict::Unsure:
        return "unsure";
    case Verdict::Gains:
        return "gains";
    }
    return "?";
}

int runPairs(const char* path, const std::string& split, bool showMisses) {
    std::ifstream input{path};
    if (!input) {
        std::printf("cannot open %s\n", path);
        return 1;
    }
    std::map<std::string, Tally> tallies;
    int shown = 0;
    std::string line;
    while (std::getline(input, line)) {
        std::vector<std::string> row = fields(line);
        if (row.size() != 5 || row[0] != split) {
            continue;
        }
        Tally& tally = tallies[row[1] + " " + row[2]];
        auto started = std::chrono::steady_clock::now();
        Finding finding = compareExpressions(*parseExpression(row[3]), *parseExpression(row[4]));
        tally.seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        ++tally.pairs;
        tally.same += finding.verdict == Verdict::Same;
        tally.red += finding.verdict == Verdict::Differ;
        tally.unsure += finding.verdict == Verdict::Unsure;
        bool wrong = (row[2] == "true") != (finding.verdict == Verdict::Same);
        if (showMisses && wrong && shown < SHOWN_MISSES) {
            ++shown;
            std::printf("miss  %s %s %s  %s  |  %s\n", word(finding.verdict), row[1].c_str(), row[2].c_str(), row[3].c_str(), row[4].c_str());
        }
    }
    std::printf("%-44s %7s %8s %8s %8s %9s\n", "module and pair kind", "pairs", "same %", "red %", "unsure %", "us/pair");
    for (const auto& [name, tally] : tallies) {
        std::printf("%-44s %7d %8s %8s %8s %9.1f\n", name.c_str(), tally.pairs, percent(tally.same, tally.pairs).c_str(),
                    percent(tally.red, tally.pairs).c_str(), percent(tally.unsure, tally.pairs).c_str(),
                    1e6 * tally.seconds / tally.pairs);
    }
    return 0;
}

std::string wideInteger(Big value) {
    std::string digits;
    do {
        digits.insert(digits.begin(), static_cast<char>('0' + static_cast<int>(value % 10)));
        value /= 10;
    } while (value > 0);
    return digits;
}

std::string expanded(int degree, int slipAt) {
    std::string text;
    Big coefficient = 1;
    for (int k = 0; k <= degree; ++k) {
        Big shown = coefficient + (k == slipAt ? 1 : 0);
        bool negative = (degree - k) % 2 == 1;
        text += negative ? " - " : " + ";
        text += wideInteger(shown) + "x^" + std::to_string(k);
        coefficient = coefficient * static_cast<unsigned>(degree - k) / static_cast<unsigned>(k + 1);
    }
    return text;
}

int runSlip() {
    std::printf("%-8s %-10s %-10s %s\n", "degree", "exact", "slip of 1", "largest coefficient");
    for (int degree = SLIP_FROM; degree <= SLIP_TO; degree += SLIP_STEP) {
        Tree compact = parseExpression("(x-1)^" + std::to_string(degree));
        Verdict exact = compareExpressions(*compact, *parseExpression(expanded(degree, -1))).verdict;
        Verdict slipped = compareExpressions(*compact, *parseExpression(expanded(degree, degree / 2))).verdict;
        Big middle = 1;
        for (int k = 0; k < degree / 2; ++k) {
            middle = middle * static_cast<unsigned>(degree - k) / static_cast<unsigned>(k + 1);
        }
        std::printf("%-8d %-10s %-10s %.1e\n", degree, word(exact), word(slipped), static_cast<double>(middle));
    }
    return 0;
}

}

int main(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "pairs" && argc >= 4) {
        return runPairs(argv[2], argv[3], argc > 4 && std::string{argv[4]} == "--misses");
    }
    if (mode == "slip") {
        return runSlip();
    }
    std::printf("usage: trials pairs <pairs.tsv> <split> [--misses]\n       trials slip\n");
    return 1;
}