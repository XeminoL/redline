#include "parse.hpp"

#include <array>
#include <utility>
#include <variant>

namespace redline {

namespace {

constexpr int MAX_DEPTH = 200;
constexpr std::size_t MAX_TOKENS = 1500;

enum class Symbol { Plus, Minus, Times, Divide, Raise, Open, Close, Equals, End };

struct Digits {
    std::string text;
};

struct Variable {
    int index;
};

using Token = std::variant<Symbol, Digits, Variable, Constant, Function>;

struct Spelling {
    std::string_view text;
    Token token;
};

const std::array<Spelling, 22> SPELLINGS{{
    {"sqrt", Function::Sqrt},
    {"sin", Function::Sin},
    {"cos", Function::Cos},
    {"tan", Function::Tan},
    {"exp", Function::Exp},
    {"ln", Function::Ln},
    {"log", Function::Log},
    {"pi", Constant::Pi},
    {"**", Symbol::Raise},
    {"\u221a", Function::Sqrt},
    {"\u03c0", Constant::Pi},
    {"\u2212", Symbol::Minus},
    {"\u00d7", Symbol::Times},
    {"\u00b7", Symbol::Times},
    {"\u2219", Symbol::Times},
    {"\u22c5", Symbol::Times},
    {"\u00f7", Symbol::Divide},
    {":", Symbol::Divide},
    {"[", Symbol::Open},
    {"]", Symbol::Close},
    {"{", Symbol::Open},
    {"}", Symbol::Close},
}};

bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

Symbol single(char c) {
    switch (c) {
    case '+':
        return Symbol::Plus;
    case '-':
        return Symbol::Minus;
    case '*':
        return Symbol::Times;
    case '/':
        return Symbol::Divide;
    case '^':
        return Symbol::Raise;
    case '(':
        return Symbol::Open;
    case ')':
        return Symbol::Close;
    case '=':
        return Symbol::Equals;
    default:
        throw ParseError("can't read this symbol");
    }
}

std::vector<Token> tokenize(std::string_view text) {
    std::vector<Token> tokens;
    std::size_t at = 0;
    while (at < text.size()) {
        char c = text[at];
        if (c == ' ' || c == '\t' || c == '\r') {
            ++at;
            continue;
        }
        if (text.substr(at, 2) == "\u00b2" || text.substr(at, 2) == "\u00b3") {
            tokens.emplace_back(Symbol::Raise);
            tokens.emplace_back(Digits{text[at + 1] == '\xb2' ? "2" : "3"});
            at += 2;
            continue;
        }
        bool spelled = false;
        for (const Spelling& spelling : SPELLINGS) {
            if (text.substr(at, spelling.text.size()) == spelling.text) {
                tokens.push_back(spelling.token);
                at += spelling.text.size();
                spelled = true;
                break;
            }
        }
        if (spelled) {
            continue;
        }
        if (isDigit(c) || (c == '.' && at + 1 < text.size() && isDigit(text[at + 1]))) {
            std::string digits;
            bool point = false;
            while (at < text.size()) {
                char d = text[at];
                bool separator = (d == '.' || d == ',') && !point && at + 1 < text.size() && isDigit(text[at + 1]);
                if (isDigit(d)) {
                    digits += d;
                } else if (separator) {
                    digits += '.';
                    point = true;
                } else {
                    break;
                }
                ++at;
            }
            tokens.emplace_back(Digits{digits});
            continue;
        }
        if (isLetter(c)) {
            char lower = static_cast<char>(c | 0x20);
            if (lower == 'e') {
                tokens.emplace_back(Constant::Euler);
            } else {
                tokens.emplace_back(Variable{lower - 'a'});
            }
            ++at;
            continue;
        }
        tokens.emplace_back(single(c));
        ++at;
    }
    if (tokens.size() > MAX_TOKENS) {
        throw ParseError("this line is too long");
    }
    tokens.emplace_back(Symbol::End);
    return tokens;
}

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_{std::move(tokens)} {}

    Line line() {
        Line result;
        result.leading = take(Symbol::Equals);
        result.parts.push_back(expression());
        while (take(Symbol::Equals)) {
            result.parts.push_back(expression());
        }
        finish();
        return result;
    }

    Tree single() {
        Tree tree = expression();
        finish();
        return tree;
    }

private:
    class Depth {
    public:
        explicit Depth(int& depth) : depth_{depth} {
            if (++depth_ > MAX_DEPTH) {
                throw ParseError("too deeply nested");
            }
        }
        ~Depth() { --depth_; }
        Depth(const Depth&) = delete;
        Depth& operator=(const Depth&) = delete;

    private:
        int& depth_;
    };

    const Token& peek() const { return tokens_[at_]; }

    bool is(Symbol symbol) const {
        const Symbol* found = std::get_if<Symbol>(&peek());
        return found && *found == symbol;
    }

    bool take(Symbol symbol) {
        if (!is(symbol)) {
            return false;
        }
        ++at_;
        return true;
    }

    bool startsFactor() const {
        return !std::holds_alternative<Symbol>(peek()) || is(Symbol::Open);
    }

    void finish() {
        if (is(Symbol::Close)) {
            throw ParseError("a ) has no matching (");
        }
        if (!is(Symbol::End)) {
            throw ParseError("something is out of place here");
        }
    }

    Tree expression() {
        Depth depth{depth_};
        Tree tree = term();
        while (true) {
            if (take(Symbol::Plus)) {
                tree = std::make_unique<Sum>(std::move(tree), term());
            } else if (take(Symbol::Minus)) {
                tree = std::make_unique<Difference>(std::move(tree), term());
            } else {
                return tree;
            }
        }
    }

    Tree term() {
        Tree tree = unary();
        while (true) {
            if (take(Symbol::Times)) {
                tree = std::make_unique<Product>(std::move(tree), unary());
            } else if (take(Symbol::Divide)) {
                tree = std::make_unique<Quotient>(std::move(tree), unary());
            } else if (startsFactor()) {
                tree = std::make_unique<Product>(std::move(tree), power());
            } else {
                return tree;
            }
        }
    }

    Tree unary() {
        Depth depth{depth_};
        if (take(Symbol::Minus)) {
            return std::make_unique<Negation>(unary());
        }
        if (take(Symbol::Plus)) {
            return unary();
        }
        return power();
    }

    Tree power() {
        Tree base = atom();
        if (take(Symbol::Raise)) {
            return std::make_unique<Power>(std::move(base), unary());
        }
        return base;
    }

    Tree atom() {
        Depth depth{depth_};
        Token token = peek();
        if (is(Symbol::End) || is(Symbol::Equals)) {
            throw ParseError("something is missing at the end");
        }
        ++at_;
        if (auto* digits = std::get_if<Digits>(&token)) {
            return std::make_unique<Number>(digits->text);
        }
        if (auto* variable = std::get_if<Variable>(&token)) {
            return std::make_unique<Letter>(variable->index);
        }
        if (auto* constant = std::get_if<Constant>(&token)) {
            return std::make_unique<Named>(*constant);
        }
        if (auto* function = std::get_if<Function>(&token)) {
            return call(*function);
        }
        if (std::get<Symbol>(token) == Symbol::Open) {
            Tree inside = expression();
            if (!take(Symbol::Close)) {
                throw ParseError("a ( is never closed");
            }
            return inside;
        }
        throw ParseError("something is missing before this");
    }

    Tree call(Function function) {
        Tree exponent;
        if (take(Symbol::Raise)) {
            exponent = unary();
        }
        Tree argument = is(Symbol::Open) ? atom() : power();
        Tree result = std::make_unique<Call>(function, std::move(argument));
        if (exponent) {
            return std::make_unique<Power>(std::move(result), std::move(exponent));
        }
        return result;
    }

    std::vector<Token> tokens_;
    std::size_t at_ = 0;
    int depth_ = 0;
};

}

Line parseLine(std::string_view text) { return Parser{tokenize(text)}.line(); }

Tree parseExpression(std::string_view text) { return Parser{tokenize(text)}.single(); }

}