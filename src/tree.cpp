#include "tree.hpp"

#include <charconv>
#include <cmath>

namespace redline {

namespace {

constexpr double LARGEST_EXACT = 0x1p53;
constexpr std::string_view MINUS = "\u2212";
constexpr std::string_view TIMES = "\u00b7";

std::string render(const Node& node) {
    std::string out;
    node.html(out);
    return out;
}

void wrapped(std::string& out, const Node& node, bool needed) {
    if (needed) {
        out += '(';
        node.html(out);
        out += ')';
    } else {
        node.html(out);
    }
}

bool loose(const Node& node) { return node.level() == Level::Sum || node.level() == Level::Sign; }

bool startsWithDigit(const std::string& text) {
    return !text.empty() && text.front() >= '0' && text.front() <= '9';
}

}

Number::Number(std::string digits) : digits_{std::move(digits)} {
    std::from_chars(digits_.data(), digits_.data() + digits_.size(), fast_);
    DoubleDouble mantissa;
    double tenths = 1.0;
    bool fraction = false;
    bool fractionDigits = false;
    for (char c : digits_) {
        if (c == '.') {
            fraction = true;
            continue;
        }
        mantissa = mantissa * 10.0 + static_cast<double>(c - '0');
        if (fraction) {
            tenths *= 10.0;
            fractionDigits = fractionDigits || c != '0';
        }
    }
    wide_ = mantissa / DoubleDouble{tenths};
    exact_ = !fractionDigits && fast_ < LARGEST_EXACT;
}

std::optional<int> Number::integer() const {
    if (exact_ && fast_ <= 1e9) {
        return static_cast<int>(fast_);
    }
    return std::nullopt;
}

void Number::html(std::string& out) const { out += digits_; }

void Named::html(std::string& out) const { out += which_ == Constant::Pi ? "\u03c0" : "e"; }

void Letter::html(std::string& out) const {
    out += "<i>";
    out += static_cast<char>('a' + index_);
    out += "</i>";
}

std::optional<int> Negation::integer() const {
    if (auto whole = inner_->integer()) {
        return -*whole;
    }
    return std::nullopt;
}

void Negation::html(std::string& out) const {
    out += MINUS;
    wrapped(out, *inner_, loose(*inner_));
}

void Sum::html(std::string& out) const {
    left_->html(out);
    out += " + ";
    wrapped(out, *right_, right_->level() == Level::Sign);
}

void Difference::html(std::string& out) const {
    left_->html(out);
    out += ' ';
    out += MINUS;
    out += ' ';
    wrapped(out, *right_, loose(*right_));
}

void Product::html(std::string& out) const {
    wrapped(out, *left_, left_->level() < Level::Product);
    std::string right;
    wrapped(right, *right_, loose(*right_));
    if (startsWithDigit(right) || (right_->level() == Level::Atom && !right_->bare() && left_->level() == Level::Atom && !left_->bare())) {
        out += TIMES;
    }
    out += right;
}

void Quotient::html(std::string& out) const {
    out += "<span class=\"fr\"><span>";
    left_->html(out);
    out += "</span><span>";
    right_->html(out);
    out += "</span></span>";
}

void Power::html(std::string& out) const {
    wrapped(out, *left_, !left_->bare());
    out += "<sup>";
    right_->html(out);
    out += "</sup>";
}

void Call::html(std::string& out) const {
    static constexpr std::array<std::string_view, 7> NAMES{"\u221a", "sin", "cos", "tan", "exp", "ln", "log"};
    if (which_ == Function::Sqrt) {
        out += "<span class=\"rt\">\u221a<span>";
        argument_->html(out);
        out += "</span></span>";
        return;
    }
    out += NAMES[static_cast<int>(which_)];
    if (argument_->bare()) {
        out += ' ';
        argument_->html(out);
    } else {
        wrapped(out, *argument_, true);
    }
}

std::string toHtml(const Node& node) { return render(node); }

}