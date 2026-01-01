#pragma once

#include "numbers.hpp"

#include <array>
#include <bitset>
#include <memory>
#include <optional>
#include <string>

namespace redline {

inline constexpr int LETTERS = 26;

template <class T>
using Values = std::array<T, LETTERS>;

using Fast = Approx<double>;
using Wide = Approx<DoubleDouble>;

enum class Level { Sum = 1, Product = 2, Sign = 3, Power = 4, Atom = 5 };

class Node {
public:
    virtual ~Node() = default;
    virtual Fast eval(const Values<Fast>& values) const = 0;
    virtual Wide eval(const Values<Wide>& values) const = 0;
    virtual Dual eval(const Values<Dual>& values) const = 0;
    virtual Level level() const = 0;
    virtual void html(std::string& out) const = 0;
    virtual void letters(std::bitset<LETTERS>& found) const = 0;
    virtual std::optional<int> integer() const { return std::nullopt; }
    virtual bool bare() const { return false; }
};

using Tree = std::unique_ptr<Node>;

template <class Derived>
class Evaluated : public Node {
public:
    Fast eval(const Values<Fast>& values) const override { return self().compute(values); }
    Wide eval(const Values<Wide>& values) const override { return self().compute(values); }
    Dual eval(const Values<Dual>& values) const override { return self().compute(values); }

private:
    const Derived& self() const { return static_cast<const Derived&>(*this); }
};

class Number final : public Evaluated<Number> {
public:
    explicit Number(std::string digits);

    template <class T>
    T compute(const Values<T>&) const {
        if constexpr (std::same_as<T, Fast>) {
            return exact_ ? exactly(Complex<double>{fast_}) : rounded(Complex<double>{fast_});
        } else if constexpr (std::same_as<T, Wide>) {
            return exact_ ? exactly(Complex<DoubleDouble>{wide_}) : rounded(Complex<DoubleDouble>{wide_});
        } else {
            return Dual{fast_, 0.0};
        }
    }

    Level level() const override { return Level::Atom; }
    void html(std::string& out) const override;
    bool bare() const override { return true; }
    void letters(std::bitset<LETTERS>&) const override {}
    std::optional<int> integer() const override;

private:
    std::string digits_;
    double fast_ = 0.0;
    DoubleDouble wide_;
    bool exact_ = false;
};

enum class Constant { Pi, Euler };

class Named final : public Evaluated<Named> {
public:
    explicit Named(Constant which) : which_{which} {}

    template <class T>
    T compute(const Values<T>&) const {
        DoubleDouble value = which_ == Constant::Pi ? PI : EULER;
        if constexpr (std::same_as<T, Fast>) {
            return rounded(Complex<double>{toDouble(value)});
        } else if constexpr (std::same_as<T, Wide>) {
            return rounded(Complex<DoubleDouble>{value});
        } else {
            return Dual{toDouble(value), 0.0};
        }
    }

    Level level() const override { return Level::Atom; }
    void html(std::string& out) const override;
    bool bare() const override { return true; }
    void letters(std::bitset<LETTERS>&) const override {}

private:
    Constant which_;
};

class Letter final : public Evaluated<Letter> {
public:
    explicit Letter(int index) : index_{index} {}

    template <class T>
    T compute(const Values<T>& values) const { return values[index_]; }

    Level level() const override { return Level::Atom; }
    void html(std::string& out) const override;
    bool bare() const override { return true; }
    void letters(std::bitset<LETTERS>& found) const override { found.set(index_); }

private:
    int index_;
};

class Negation final : public Evaluated<Negation> {
public:
    explicit Negation(Tree inner) : inner_{std::move(inner)} {}

    template <class T>
    T compute(const Values<T>& values) const { return -inner_->eval(values); }

    Level level() const override { return Level::Sign; }
    void html(std::string& out) const override;
    void letters(std::bitset<LETTERS>& found) const override { inner_->letters(found); }
    std::optional<int> integer() const override;

private:
    Tree inner_;
};

template <class Derived>
class Pair : public Evaluated<Derived> {
public:
    Pair(Tree left, Tree right) : left_{std::move(left)}, right_{std::move(right)} {}

    void letters(std::bitset<LETTERS>& found) const override {
        left_->letters(found);
        right_->letters(found);
    }

protected:
    Tree left_;
    Tree right_;
};

class Sum final : public Pair<Sum> {
public:
    using Pair::Pair;

    template <class T>
    T compute(const Values<T>& values) const { return left_->eval(values) + right_->eval(values); }

    Level level() const override { return Level::Sum; }
    void html(std::string& out) const override;
};

class Difference final : public Pair<Difference> {
public:
    using Pair::Pair;

    template <class T>
    T compute(const Values<T>& values) const { return left_->eval(values) - right_->eval(values); }

    Level level() const override { return Level::Sum; }
    void html(std::string& out) const override;
};

class Product final : public Pair<Product> {
public:
    using Pair::Pair;

    template <class T>
    T compute(const Values<T>& values) const { return left_->eval(values) * right_->eval(values); }

    Level level() const override { return Level::Product; }
    void html(std::string& out) const override;
};

class Quotient final : public Pair<Quotient> {
public:
    using Pair::Pair;

    template <class T>
    T compute(const Values<T>& values) const { return left_->eval(values) / right_->eval(values); }

    Level level() const override { return Level::Atom; }
    void html(std::string& out) const override;
};

class Power final : public Pair<Power> {
public:
    using Pair::Pair;

    template <class T>
    T compute(const Values<T>& values) const {
        if (auto whole = right_->integer(); whole && std::abs(*whole) <= MAX_REPEATED) {
            return integerPower(left_->eval(values), *whole);
        }
        return power(left_->eval(values), right_->eval(values));
    }

    Level level() const override { return Level::Power; }
    void html(std::string& out) const override;

private:
    static constexpr int MAX_REPEATED = 1024;
};

enum class Function { Sqrt, Sin, Cos, Tan, Exp, Ln, Log };

class Call final : public Evaluated<Call> {
public:
    Call(Function which, Tree argument) : which_{which}, argument_{std::move(argument)} {}

    template <class T>
    T compute(const Values<T>& values) const {
        T x = argument_->eval(values);
        switch (which_) {
        case Function::Sqrt:
            return sqrt(x);
        case Function::Sin:
            return sin(x);
        case Function::Cos:
            return cos(x);
        case Function::Tan:
            return tan(x);
        case Function::Exp:
            return exp(x);
        case Function::Ln:
            return log(x);
        case Function::Log:
            return log(x) / log(tenAs(x));
        }
        return x;
    }

    Level level() const override { return Level::Atom; }
    void html(std::string& out) const override;
    void letters(std::bitset<LETTERS>& found) const override { argument_->letters(found); }

private:
    template <class T>
    static T tenAs(const T& like) {
        if constexpr (std::same_as<T, Dual>) {
            return Dual{10.0, 0.0};
        } else {
            return exactly(decltype(like.value){10.0});
        }
    }

    Function which_;
    Tree argument_;
};

std::string toHtml(const Node& node);

}