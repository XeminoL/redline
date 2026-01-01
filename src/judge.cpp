#include "judge.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <vector>

namespace redline {

namespace {

constexpr std::uint64_t SEED = 0x9e3779b97f4a7c15ull;
constexpr int TRIALS = 12;
constexpr int MIN_VALID = 6;
constexpr int MIN_SHARP = 3;
constexpr double SLACK = 1.0;
constexpr double NOISE_LIMIT = 1e-6;
constexpr double NOISE_RATIO = 1e-9;
constexpr double RADIUS_LOW = 0.6;
constexpr double RADIUS_HIGH = 1.7;
constexpr double MAX_ANGLE = 0.002;
constexpr std::array<double, 12> WITNESS_VALUES{2, 3, 1, 5, 0.5, 4, -1, 10, 1.5, -2, 7, 0};
constexpr int WITNESS_STRIDE = 5;
constexpr std::array<double, 6> FIXED_VALUES{2, 3, 5, 7, 11, 13};
constexpr double ROOT_FROM = -20.0;
constexpr double ROOT_TO = 20.0;
constexpr double ROOT_STEP = 0.5;
constexpr double ROOT_NUDGE = 0.0137;
constexpr double ROOT_LIMIT = 1e6;
constexpr int NEWTON_STEPS = 80;
constexpr double ROOT_SLACK = 64.0;
constexpr double VISIBLE = 1e-9;
constexpr std::string_view MINUS = "\u2212";
constexpr std::string_view NOT_REAL = "not real here";

struct Sample {
    Values<Fast> fast;
    Values<Wide> wide;
    Values<Fast> realFast;
    Values<Wide> realWide;
};

struct Lens {
    Values<Fast> Sample::*fast;
    Values<Wide> Sample::*wide;
    bool realOnly;
};

constexpr Lens REAL_POINTS{&Sample::realFast, &Sample::realWide, true};
constexpr Lens COMPLEX_POINTS{&Sample::fast, &Sample::wide, false};

std::uint64_t nextRandom(std::uint64_t& state) {
    std::uint64_t z = (state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

double uniform(std::uint64_t& state) { return static_cast<double>(nextRandom(state) >> 11) * 0x1p-53; }

const std::vector<Sample>& samples() {
    static const std::vector<Sample> made = [] {
        std::vector<Sample> points(TRIALS);
        std::uint64_t state = SEED;
        for (Sample& point : points) {
            for (int letter = 0; letter < LETTERS; ++letter) {
                double radius = RADIUS_LOW + (RADIUS_HIGH - RADIUS_LOW) * uniform(state);
                double angle = MAX_ANGLE * (2.0 * uniform(state) - 1.0);
                double re = radius * std::cos(angle);
                double im = radius * std::sin(angle);
                point.fast[letter] = exactly(Complex<double>{re, im});
                point.wide[letter] = exactly(Complex<DoubleDouble>{re, im});
                point.realFast[letter] = exactly(Complex<double>{radius});
                point.realWide[letter] = exactly(Complex<DoubleDouble>{radius});
            }
        }
        return points;
    }();
    return made;
}

std::string show(double x) {
    if (std::abs(x - std::nearbyint(x)) < 1e-9 * std::max(1.0, std::abs(x))) {
        x = std::nearbyint(x);
    }
    std::string text = std::format("{:.4g}", x == 0.0 ? 0.0 : x);
    if (text.front() == '-') {
        return std::string{MINUS} + text.substr(1);
    }
    return text;
}

char letterName(int index) { return static_cast<char>('a' + index); }

std::bitset<LETTERS> lettersOf(std::initializer_list<const Node*> nodes) {
    std::bitset<LETTERS> found;
    for (const Node* node : nodes) {
        node->letters(found);
    }
    return found;
}

enum class Gap { Close, Blurred, Apart };

template <Real R>
Gap measure(const Approx<R>& a, const Approx<R>& b) {
    double distance = magnitude(a.value - b.value);
    double budget = a.error + b.error;
    if (distance > SLACK * budget) {
        return Gap::Apart;
    }
    return budget > NOISE_LIMIT ? Gap::Blurred : Gap::Close;
}

bool isReal(const Fast& x) { return std::abs(x.value.im) <= VISIBLE * (1.0 + std::abs(x.value.re)); }

std::string witness(const Node& before, const Node& after) {
    std::bitset<LETTERS> used = lettersOf({&before, &after});
    for (std::size_t attempt = 0; attempt < WITNESS_VALUES.size(); ++attempt) {
        Values<Fast> values{};
        std::string where;
        std::size_t position = 0;
        for (int letter = 0; letter < LETTERS; ++letter) {
            if (!used[letter]) {
                continue;
            }
            double x = WITNESS_VALUES[(attempt + WITNESS_STRIDE * position++) % WITNESS_VALUES.size()];
            values[letter] = exactly(Complex<double>{x});
            where += std::format("{}{} = {}", where.empty() ? "" : ", ", letterName(letter), show(x));
        }
        Fast a = before.eval(values);
        Fast b = after.eval(values);
        if (!isFinite(a) || !isFinite(b) || !isReal(a) || !isReal(b) || measure(a, b) != Gap::Apart) {
            continue;
        }
        double scale = std::max({1.0, std::abs(a.value.re), std::abs(b.value.re)});
        if (std::abs(a.value.re - b.value.re) < VISIBLE * scale) {
            continue;
        }
        std::string comparison = std::format("{} vs {}", show(a.value.re), show(b.value.re));
        return where.empty() ? comparison : where + ": " + comparison;
    }
    return "";
}

Finding tally(const Node& before, const Node& after, const Lens& lens) {
    int valid = 0;
    int sharp = 0;
    bool complexValued = false;
    for (const Sample& sample : samples()) {
        Fast a = before.eval(sample.*lens.fast);
        Fast b = after.eval(sample.*lens.fast);
        if (!isFinite(a) || !isFinite(b)) {
            continue;
        }
        if (lens.realOnly && (!isReal(a) || !isReal(b))) {
            complexValued = true;
            continue;
        }
        ++valid;
        if (measure(a, b) == Gap::Close) {
            ++sharp;
            continue;
        }
        Wide wideA = before.eval(sample.*lens.wide);
        Wide wideB = after.eval(sample.*lens.wide);
        if (!isFinite(wideA) || !isFinite(wideB)) {
            continue;
        }
        Gap wide = measure(wideA, wideB);
        if (wide == Gap::Apart) {
            return {Verdict::Differ, witness(before, after)};
        }
        sharp += wide == Gap::Close;
    }
    if (valid < MIN_VALID) {
        return {Verdict::Unsure, std::string{complexValued ? NOT_REAL : "can't work these out"}};
    }
    if (sharp < MIN_SHARP) {
        return {Verdict::Unsure, "too close to call"};
    }
    return {Verdict::Same, ""};
}

template <class T>
T gap(const Node& left, const Node& right, const Values<T>& values) {
    return left.eval(values) - right.eval(values);
}

enum class Shape { Match, Mismatch, Blurred, Unknown };

template <class T>
Shape proportionality(const Node& bl, const Node& br, const Node& al, const Node& ar, Values<T> Sample::*field, bool realOnly) {
    std::vector<T> before;
    std::vector<T> after;
    for (const Sample& sample : samples()) {
        T f = gap(bl, br, sample.*field);
        T g = gap(al, ar, sample.*field);
        bool real = !realOnly || (std::abs(toDouble(f.value.im)) <= VISIBLE * (1.0 + magnitude(f.value)) &&
                                  std::abs(toDouble(g.value.im)) <= VISIBLE * (1.0 + magnitude(g.value)));
        if (isFinite(f) && isFinite(g) && real) {
            before.push_back(f);
            after.push_back(g);
        }
    }
    if (static_cast<int>(before.size()) < MIN_VALID) {
        return Shape::Unknown;
    }
    auto biggest = [](const std::vector<T>& list) {
        return static_cast<std::size_t>(std::max_element(list.begin(), list.end(), [](const T& x, const T& y) {
            return magnitude(x.value) < magnitude(y.value);
        }) - list.begin());
    };
    std::size_t pivot = biggest(after);
    bool afterVanishes = magnitude(after[pivot].value) <= SLACK * after[pivot].error;
    std::size_t other = biggest(before);
    bool beforeVanishes = magnitude(before[other].value) <= SLACK * before[other].error;
    if (afterVanishes || beforeVanishes) {
        return afterVanishes == beforeVanishes ? Shape::Match : Shape::Mismatch;
    }
    bool blurred = false;
    for (std::size_t i = 0; i < before.size(); ++i) {
        T cross = before[i] * after[pivot] - before[pivot] * after[i];
        double scale = magnitude(before[i].value) * magnitude(after[pivot].value) +
                       magnitude(before[pivot].value) * magnitude(after[i].value);
        if (magnitude(cross.value) > SLACK * cross.error) {
            return Shape::Mismatch;
        }
        blurred = blurred || cross.error > NOISE_RATIO * scale;
    }
    return blurred ? Shape::Blurred : Shape::Match;
}

struct Root {
    double at;
    double spread;
};

Values<Fast> realPoint(const Values<Dual>& values) {
    Values<Fast> point{};
    for (int letter = 0; letter < LETTERS; ++letter) {
        point[letter] = exactly(Complex<double>{values[letter].value});
    }
    return point;
}

bool fits(const Node& left, const Node& right, Values<Dual> values, int unknown, const Root& root) {
    values[unknown] = Dual{root.at, 1.0};
    Fast value = gap(left, right, realPoint(values));
    Dual slope = gap(left, right, values);
    if (!isFinite(value)) {
        return false;
    }
    double allowed = ROOT_SLACK * value.error + (std::isfinite(slope.slope) ? std::abs(slope.slope) * root.spread : 0.0);
    return magnitude(value.value) <= allowed;
}

std::vector<Root> roots(const Node& left, const Node& right, Values<Dual> values, int unknown) {
    std::vector<Root> found;
    for (double start = ROOT_FROM; start <= ROOT_TO; start += ROOT_STEP) {
        double x = start + ROOT_NUDGE;
        double lastStep = 0.0;
        for (int step = 0; step < NEWTON_STEPS; ++step) {
            values[unknown] = Dual{x, 1.0};
            Dual y = gap(left, right, values);
            if (!isFinite(y) || y.slope == 0.0) {
                break;
            }
            lastStep = y.value / y.slope;
            x -= lastStep;
            if (!std::isfinite(x) || std::abs(x) > ROOT_LIMIT || std::abs(lastStep) <= 1e-15 * (1.0 + std::abs(x))) {
                break;
            }
        }
        if (!std::isfinite(x) || std::abs(x) > ROOT_LIMIT) {
            continue;
        }
        Root candidate{x, 10.0 * std::abs(lastStep) + VISIBLE * (1.0 + std::abs(x))};
        values[unknown] = Dual{x, 1.0};
        Fast check = gap(left, right, realPoint(values));
        if (!isFinite(check) || magnitude(check.value) > ROOT_SLACK * check.error) {
            continue;
        }
        bool known = std::any_of(found.begin(), found.end(), [&](const Root& root) {
            return std::abs(root.at - x) <= std::max(root.spread, candidate.spread);
        });
        if (!known) {
            found.push_back(candidate);
        }
    }
    return found;
}

Finding compareSolutions(const Node& bl, const Node& br, const Node& al, const Node& ar) {
    std::bitset<LETTERS> used = lettersOf({&bl, &br, &al, &ar});
    bool sawRoot = false;
    std::string gained;
    for (int unknown = 0; unknown < LETTERS; ++unknown) {
        if (!used[unknown]) {
            continue;
        }
        Values<Dual> values{};
        std::string held;
        std::size_t position = 0;
        for (int letter = 0; letter < LETTERS; ++letter) {
            if (used[letter] && letter != unknown) {
                double fixed = FIXED_VALUES[position++ % FIXED_VALUES.size()];
                values[letter] = Dual{fixed, 0.0};
                held += std::format("{}{} = {}", held.empty() ? " (with " : ", ", letterName(letter), show(fixed));
            }
        }
        if (!held.empty()) {
            held += ')';
        }
        std::vector<Root> lost = roots(bl, br, values, unknown);
        std::vector<Root> fresh = roots(al, ar, values, unknown);
        sawRoot = sawRoot || !lost.empty() || !fresh.empty();
        for (const Root& root : lost) {
            if (!fits(al, ar, values, unknown, root)) {
                return {Verdict::Differ, std::format("{} = {} fits the line above but not this one{}", letterName(unknown), show(root.at), held)};
            }
        }
        for (const Root& root : fresh) {
            if (gained.empty() && !fits(bl, br, values, unknown, root)) {
                gained = std::format("{} = {} fits this line but not the one above{}", letterName(unknown), show(root.at), held);
            }
        }
    }
    if (!gained.empty()) {
        return {Verdict::Gains, gained};
    }
    if (!sawRoot) {
        return {Verdict::Unsure, "not the same equation, and no real solution to compare"};
    }
    return {Verdict::Same, ""};
}

}

Finding compareExpressions(const Node& before, const Node& after) {
    Finding onReals = tally(before, after, REAL_POINTS);
    if (onReals.note != NOT_REAL) {
        return onReals;
    }
    return tally(before, after, COMPLEX_POINTS);
}

Finding compareEquations(const Node& beforeLeft, const Node& beforeRight, const Node& afterLeft, const Node& afterRight) {
    for (const Lens& lens : {REAL_POINTS, COMPLEX_POINTS}) {
        Shape fast = proportionality(beforeLeft, beforeRight, afterLeft, afterRight, lens.fast, lens.realOnly);
        if (fast == Shape::Match) {
            return {Verdict::Same, ""};
        }
        if (fast == Shape::Unknown) {
            continue;
        }
        Shape wide = proportionality(beforeLeft, beforeRight, afterLeft, afterRight, lens.wide, lens.realOnly);
        if (wide == Shape::Match) {
            return {Verdict::Same, ""};
        }
        if (wide == Shape::Blurred) {
            return {Verdict::Unsure, "too close to call"};
        }
        break;
    }
    return compareSolutions(beforeLeft, beforeRight, afterLeft, afterRight);
}

}