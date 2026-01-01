#pragma once

#include <cmath>
#include <concepts>
#include <limits>

namespace redline {

struct DoubleDouble {
    double hi = 0.0;
    double lo = 0.0;

    constexpr DoubleDouble() = default;
    constexpr DoubleDouble(double value) : hi{value} {}
    constexpr DoubleDouble(double high, double low) : hi{high}, lo{low} {}
};

inline constexpr DoubleDouble LN2{0.6931471805599453, 2.3190468138462996e-17};
inline constexpr DoubleDouble HALF_PI{1.5707963267948966, 6.123233995736766e-17};
inline constexpr DoubleDouble PI{3.141592653589793, 1.2246467991473532e-16};
inline constexpr DoubleDouble EULER{2.718281828459045, 1.4456468917292502e-16};
inline constexpr DoubleDouble LN10{2.302585092994046, -2.1707562233822494e-16};

inline constexpr double SPLITTER = 134217729.0;
inline constexpr int EXP_HALVINGS = 5;
inline constexpr int EXP_TERMS = 18;
inline constexpr int TRIG_TERMS = 16;

namespace detail {

inline DoubleDouble quickTwoSum(double a, double b) {
    double sum = a + b;
    return {sum, b - (sum - a)};
}

inline DoubleDouble twoSum(double a, double b) {
    double sum = a + b;
    double shifted = sum - a;
    return {sum, (a - (sum - shifted)) + (b - shifted)};
}

inline DoubleDouble split(double a) {
    double scaled = SPLITTER * a;
    double high = scaled - (scaled - a);
    return {high, a - high};
}

inline DoubleDouble twoProduct(double a, double b) {
    double product = a * b;
    DoubleDouble x = split(a);
    DoubleDouble y = split(b);
    return {product, ((x.hi * y.hi - product) + x.hi * y.lo + x.lo * y.hi) + x.lo * y.lo};
}

}

inline DoubleDouble operator+(DoubleDouble a, DoubleDouble b) {
    DoubleDouble high = detail::twoSum(a.hi, b.hi);
    DoubleDouble low = detail::twoSum(a.lo, b.lo);
    high.lo += low.hi;
    high = detail::quickTwoSum(high.hi, high.lo);
    high.lo += low.lo;
    return detail::quickTwoSum(high.hi, high.lo);
}

inline DoubleDouble operator-(DoubleDouble a) { return {-a.hi, -a.lo}; }

inline DoubleDouble operator-(DoubleDouble a, DoubleDouble b) { return a + (-b); }

inline DoubleDouble operator*(DoubleDouble a, DoubleDouble b) {
    DoubleDouble product = detail::twoProduct(a.hi, b.hi);
    product.lo += a.hi * b.lo + a.lo * b.hi;
    return detail::quickTwoSum(product.hi, product.lo);
}

inline DoubleDouble operator/(DoubleDouble a, DoubleDouble b) {
    double first = a.hi / b.hi;
    DoubleDouble rest = a - b * first;
    double second = rest.hi / b.hi;
    rest = rest - b * second;
    double third = rest.hi / b.hi;
    return detail::quickTwoSum(first, second) + third;
}

inline bool operator<(DoubleDouble a, DoubleDouble b) { return a.hi < b.hi || (a.hi == b.hi && a.lo < b.lo); }

inline double toDouble(double x) { return x; }
inline double toDouble(DoubleDouble x) { return x.hi + x.lo; }

inline bool isFinite(double x) { return std::isfinite(x); }
inline bool isFinite(DoubleDouble x) { return std::isfinite(x.hi) && std::isfinite(x.lo); }

inline bool isNegative(double x) { return std::signbit(x); }
inline bool isNegative(DoubleDouble x) { return std::signbit(x.hi); }

inline double abs(double x) { return std::fabs(x); }
inline DoubleDouble abs(DoubleDouble x) { return isNegative(x) ? -x : x; }

inline double scale(double x, int power) { return std::ldexp(x, power); }
inline DoubleDouble scale(DoubleDouble x, int power) { return {std::ldexp(x.hi, power), std::ldexp(x.lo, power)}; }

inline double sqrt(double x) { return std::sqrt(x); }
inline DoubleDouble sqrt(DoubleDouble x) {
    if (x.hi <= 0.0) {
        return x.hi == 0.0 ? DoubleDouble{} : DoubleDouble{std::nan("")};
    }
    DoubleDouble guess{std::sqrt(x.hi)};
    return guess + (x - guess * guess) / (guess * 2.0);
}

inline double exp(double x) { return std::exp(x); }
inline DoubleDouble exp(DoubleDouble x) {
    if (x.hi > 709.0) {
        return {std::numeric_limits<double>::infinity()};
    }
    if (x.hi < -745.0) {
        return {};
    }
    double halvings = std::nearbyint(x.hi / LN2.hi);
    DoubleDouble reduced = scale(x - LN2 * halvings, -EXP_HALVINGS);
    DoubleDouble term{1.0};
    DoubleDouble sum{1.0};
    for (int n = 1; n <= EXP_TERMS; ++n) {
        term = term * reduced / static_cast<double>(n);
        sum = sum + term;
    }
    for (int i = 0; i < EXP_HALVINGS; ++i) {
        sum = sum * sum;
    }
    return scale(sum, static_cast<int>(halvings));
}

inline double log(double x) { return std::log(x); }
inline DoubleDouble log(DoubleDouble x) {
    if (x.hi <= 0.0) {
        return {x.hi == 0.0 ? -std::numeric_limits<double>::infinity() : std::nan("")};
    }
    int exponent = 0;
    std::frexp(x.hi, &exponent);
    DoubleDouble mantissa = scale(x, -exponent);
    DoubleDouble guess{std::log(mantissa.hi)};
    return guess + mantissa * exp(-guess) - 1.0 + LN2 * static_cast<double>(exponent);
}

template <class R>
struct SineCosine {
    R sine;
    R cosine;
};

inline SineCosine<double> sineCosine(double x) { return {std::sin(x), std::cos(x)}; }
inline SineCosine<DoubleDouble> sineCosine(DoubleDouble x) {
    double quarterTurns = std::nearbyint(x.hi / HALF_PI.hi);
    DoubleDouble reduced = x - HALF_PI * quarterTurns;
    DoubleDouble square = reduced * reduced;
    DoubleDouble sineTerm = reduced;
    DoubleDouble cosineTerm{1.0};
    DoubleDouble sine = sineTerm;
    DoubleDouble cosine = cosineTerm;
    for (int n = 1; n <= TRIG_TERMS; ++n) {
        sineTerm = -sineTerm * square / static_cast<double>((2 * n) * (2 * n + 1));
        cosineTerm = -cosineTerm * square / static_cast<double>((2 * n - 1) * (2 * n));
        sine = sine + sineTerm;
        cosine = cosine + cosineTerm;
    }
    switch (((static_cast<long long>(quarterTurns) % 4) + 4) % 4) {
    case 1:
        return {cosine, -sine};
    case 2:
        return {-sine, -cosine};
    case 3:
        return {-cosine, sine};
    default:
        return {sine, cosine};
    }
}

inline double atan2(double y, double x) { return std::atan2(y, x); }
inline DoubleDouble atan2(DoubleDouble y, DoubleDouble x) {
    DoubleDouble angle{std::atan2(y.hi, x.hi)};
    auto [sine, cosine] = sineCosine(angle);
    return angle + (y * cosine - x * sine) / (x * cosine + y * sine);
}

template <class R>
concept Real = requires(R a, R b) {
    { a + b } -> std::convertible_to<R>;
    { a - b } -> std::convertible_to<R>;
    { a * b } -> std::convertible_to<R>;
    { a / b } -> std::convertible_to<R>;
    { -a } -> std::convertible_to<R>;
    { sqrt(a) } -> std::convertible_to<R>;
    { exp(a) } -> std::convertible_to<R>;
    { log(a) } -> std::convertible_to<R>;
    { atan2(a, b) } -> std::convertible_to<R>;
    { toDouble(a) } -> std::same_as<double>;
};

template <Real R>
inline constexpr double UNIT_ROUNDOFF = 0x1p-53;

template <>
inline constexpr double UNIT_ROUNDOFF<DoubleDouble> = 0x1p-100;

template <Real R>
struct Complex {
    R re{};
    R im{};
};

template <Real R>
Complex<R> operator+(const Complex<R>& a, const Complex<R>& b) { return {a.re + b.re, a.im + b.im}; }

template <Real R>
Complex<R> operator-(const Complex<R>& a, const Complex<R>& b) { return {a.re - b.re, a.im - b.im}; }

template <Real R>
Complex<R> operator-(const Complex<R>& a) { return {-a.re, -a.im}; }

template <Real R>
Complex<R> operator*(const Complex<R>& a, const Complex<R>& b) {
    return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
}

template <Real R>
Complex<R> operator*(const Complex<R>& a, R factor) { return {a.re * factor, a.im * factor}; }

template <Real R>
Complex<R> operator/(const Complex<R>& a, const Complex<R>& b) {
    if (abs(b.im) < abs(b.re) || toDouble(b.im) == 0.0) {
        R ratio = b.im / b.re;
        R scale = b.re + b.im * ratio;
        return {(a.re + a.im * ratio) / scale, (a.im - a.re * ratio) / scale};
    }
    R ratio = b.re / b.im;
    R scale = b.re * ratio + b.im;
    return {(a.re * ratio + a.im) / scale, (a.im * ratio - a.re) / scale};
}

template <Real R>
double magnitude(const Complex<R>& z) {
    return std::hypot(toDouble(z.re), toDouble(z.im));
}

template <Real R>
R exactMagnitude(const Complex<R>& z) {
    R larger = abs(z.re) < abs(z.im) ? abs(z.im) : abs(z.re);
    if (toDouble(larger) == 0.0) {
        return larger;
    }
    R re = z.re / larger;
    R im = z.im / larger;
    return larger * sqrt(re * re + im * im);
}

template <Real R>
bool isFinite(const Complex<R>& z) { return isFinite(z.re) && isFinite(z.im); }

template <Real R>
Complex<R> sqrt(const Complex<R>& z) {
    R radius = exactMagnitude(z);
    if (toDouble(radius) == 0.0) {
        return {};
    }
    R half = sqrt((radius + abs(z.re)) * R{0.5});
    R other = abs(z.im) / (half * R{2.0});
    if (!isNegative(z.re)) {
        return {half, isNegative(z.im) ? -other : other};
    }
    return {other, isNegative(z.im) ? -half : half};
}

template <Real R>
Complex<R> exp(const Complex<R>& z) {
    R grow = exp(z.re);
    auto [sine, cosine] = sineCosine(z.im);
    return {grow * cosine, grow * sine};
}

template <Real R>
Complex<R> log(const Complex<R>& z) { return {log(exactMagnitude(z)), atan2(z.im, z.re)}; }

template <Real R>
Complex<R> sin(const Complex<R>& z) {
    auto [sine, cosine] = sineCosine(z.re);
    R up = exp(z.im);
    R down = R{1.0} / up;
    return {sine * (up + down) * R{0.5}, cosine * (up - down) * R{0.5}};
}

template <Real R>
Complex<R> cos(const Complex<R>& z) {
    auto [sine, cosine] = sineCosine(z.re);
    R up = exp(z.im);
    R down = R{1.0} / up;
    return {cosine * (up + down) * R{0.5}, -(sine * (up - down) * R{0.5})};
}

template <Real R>
struct Approx {
    Complex<R> value;
    double error = 0.0;
};

inline constexpr double SMALLEST_USABLE = 1e-250;

template <Real R>
Approx<R> exactly(const Complex<R>& value) { return {value, 0.0}; }

template <Real R>
Approx<R> usable(const Approx<R>& result, bool nonzero) {
    double size = magnitude(result.value);
    if ((nonzero || size != 0.0) && size < SMALLEST_USABLE) {
        return {result.value, std::numeric_limits<double>::infinity()};
    }
    return result;
}

template <Real R>
Approx<R> rounded(const Complex<R>& value) { return {value, UNIT_ROUNDOFF<R> * magnitude(value)}; }

template <Real R>
bool isFinite(const Approx<R>& x) { return isFinite(x.value) && std::isfinite(x.error); }

template <Real R>
Approx<R> operator+(const Approx<R>& a, const Approx<R>& b) {
    Complex<R> value = a.value + b.value;
    return {value, a.error + b.error + UNIT_ROUNDOFF<R> * magnitude(value)};
}

template <Real R>
Approx<R> operator-(const Approx<R>& a, const Approx<R>& b) {
    Complex<R> value = a.value - b.value;
    return {value, a.error + b.error + UNIT_ROUNDOFF<R> * magnitude(value)};
}

template <Real R>
Approx<R> operator-(const Approx<R>& a) { return {-a.value, a.error}; }

template <Real R>
Approx<R> operator*(const Approx<R>& a, const Approx<R>& b) {
    double sizeA = magnitude(a.value);
    double sizeB = magnitude(b.value);
    double error = sizeA * b.error + sizeB * a.error + a.error * b.error + 3.0 * UNIT_ROUNDOFF<R> * sizeA * sizeB;
    return usable(Approx<R>{a.value * b.value, error}, sizeA > 0.0 && sizeB > 0.0);
}

template <Real R>
Approx<R> operator/(const Approx<R>& a, const Approx<R>& b) {
    double sizeB = magnitude(b.value);
    if (sizeB <= b.error) {
        return {a.value / b.value, std::numeric_limits<double>::infinity()};
    }
    Complex<R> value = a.value / b.value;
    double size = magnitude(value);
    double error = (a.error + size * b.error) / (sizeB - b.error) + 4.0 * UNIT_ROUNDOFF<R> * size;
    return usable(Approx<R>{value, error}, magnitude(a.value) > 0.0);
}

template <Real R>
Approx<R> carried(const Complex<R>& value, double slope, const Approx<R>& input) {
    return {value, slope * input.error + 8.0 * UNIT_ROUNDOFF<R> * magnitude(value)};
}

template <Real R>
Approx<R> reduced(const Complex<R>& value, double slope, const Approx<R>& input) {
    Approx<R> result = carried(value, slope, input);
    result.error += 2.0 * UNIT_ROUNDOFF<R> * magnitude(input.value) * magnitude(value);
    return result;
}

template <Real R>
Approx<R> sqrt(const Approx<R>& x) {
    Complex<R> value = sqrt(x.value);
    double size = magnitude(value);
    if (size * size <= x.error) {
        return {value, std::sqrt(x.error)};
    }
    return carried(value, 0.5 / size, x);
}

template <Real R>
Approx<R> exp(const Approx<R>& x) {
    Complex<R> value = exp(x.value);
    return usable(reduced(value, magnitude(value), x), true);
}

template <Real R>
Approx<R> log(const Approx<R>& x) {
    double size = magnitude(x.value);
    if (size <= x.error) {
        return {log(x.value), std::numeric_limits<double>::infinity()};
    }
    return carried(log(x.value), 1.0 / (size - x.error), x);
}

template <Real R>
Approx<R> sin(const Approx<R>& x) { return reduced(sin(x.value), magnitude(cos(x.value)), x); }

template <Real R>
Approx<R> cos(const Approx<R>& x) { return reduced(cos(x.value), magnitude(sin(x.value)), x); }

template <Real R>
Approx<R> tan(const Approx<R>& x) { return sin(x) / cos(x); }

template <Real R>
Approx<R> power(const Approx<R>& base, const Approx<R>& exponent) {
    if (magnitude(base.value) == 0.0 && base.error == 0.0) {
        return exactly(Complex<R>{});
    }
    return exp(exponent * log(base));
}

template <Real R>
Approx<R> unit(const Approx<R>&) { return exactly(Complex<R>{R{1.0}, R{}}); }

struct Dual {
    double value = 0.0;
    double slope = 0.0;
};

inline Dual operator+(Dual a, Dual b) { return {a.value + b.value, a.slope + b.slope}; }
inline Dual operator-(Dual a, Dual b) { return {a.value - b.value, a.slope - b.slope}; }
inline Dual operator-(Dual a) { return {-a.value, -a.slope}; }
inline Dual operator*(Dual a, Dual b) { return {a.value * b.value, a.value * b.slope + a.slope * b.value}; }
inline Dual operator/(Dual a, Dual b) {
    return {a.value / b.value, (a.slope * b.value - a.value * b.slope) / (b.value * b.value)};
}

inline bool isFinite(Dual x) { return std::isfinite(x.value) && std::isfinite(x.slope); }

inline Dual sqrt(Dual x) {
    double root = std::sqrt(x.value);
    return {root, x.slope / (2.0 * root)};
}

inline Dual exp(Dual x) {
    double grow = std::exp(x.value);
    return {grow, grow * x.slope};
}

inline Dual log(Dual x) { return {std::log(x.value), x.slope / x.value}; }
inline Dual sin(Dual x) { return {std::sin(x.value), std::cos(x.value) * x.slope}; }
inline Dual cos(Dual x) { return {std::cos(x.value), -std::sin(x.value) * x.slope}; }
inline Dual tan(Dual x) { return sin(x) / cos(x); }

inline Dual power(Dual base, Dual exponent) {
    if (base.value == 0.0 && exponent.value > 0.0) {
        return {};
    }
    return exp(exponent * log(base));
}

inline Dual unit(Dual) { return {1.0, 0.0}; }

template <class T>
T integerPower(const T& base, int exponent) {
    if (exponent < 0) {
        return unit(base) / integerPower(base, -exponent);
    }
    T result = unit(base);
    T square = base;
    for (int bits = exponent; bits > 0; bits >>= 1) {
        if (bits & 1) {
            result = result * square;
        }
        if (bits > 1) {
            square = square * square;
        }
    }
    return result;
}

}