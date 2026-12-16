#include "Expression.h"

#include <cmath>    // for sin, cos...
#include <cstdlib>  // for strtod
#include <utility>  // for move

#include "util/i18n.h"  // for _

namespace xoj::aula {

namespace {

struct FuncInfo {
    const char* name;
    double (*f)(double);
};

double sign(double v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }
double log10f_(double v) { return std::log10(v); }
double log2f_(double v) { return std::log2(v); }
double lnf_(double v) { return std::log(v); }

// Longer names first, so that "sinh" is not read as "sin" "h"
const FuncInfo FUNCS[] = {
        {"arcsen", [](double v) { return std::asin(v); }}, {"arcsin", [](double v) { return std::asin(v); }},
        {"arccos", [](double v) { return std::acos(v); }}, {"arctan", [](double v) { return std::atan(v); }},
        {"arctg", [](double v) { return std::atan(v); }},  {"asin", [](double v) { return std::asin(v); }},
        {"acos", [](double v) { return std::acos(v); }},   {"atan", [](double v) { return std::atan(v); }},
        {"sinh", [](double v) { return std::sinh(v); }},   {"cosh", [](double v) { return std::cosh(v); }},
        {"tanh", [](double v) { return std::tanh(v); }},   {"sqrt", [](double v) { return std::sqrt(v); }},
        {"raiz", [](double v) { return std::sqrt(v); }},   {"cbrt", [](double v) { return std::cbrt(v); }},
        {"log2", log2f_},                                   {"sin", [](double v) { return std::sin(v); }},
        {"sen", [](double v) { return std::sin(v); }},     {"cos", [](double v) { return std::cos(v); }},
        {"tan", [](double v) { return std::tan(v); }},     {"tg", [](double v) { return std::tan(v); }},
        {"abs", [](double v) { return std::abs(v); }},     {"log", log10f_},
        {"ln", lnf_},                                       {"exp", [](double v) { return std::exp(v); }},
        {"floor", [](double v) { return std::floor(v); }}, {"ceil", [](double v) { return std::ceil(v); }},
        {"sign", sign},                                     {"sgn", sign},
};
auto funcIndex(const char* name) -> int {
    for (int i = 0; i < static_cast<int>(std::size(FUNCS)); ++i) {
        if (std::string(FUNCS[i].name) == name) {
            return i;
        }
    }
    return 0;
}

/// Recursive descent parser producing reverse Polish notation
class Parser {
public:
    explicit Parser(std::string text): s(normalize(std::move(text))) {}

    auto run(std::vector<Expression::Token>& out, std::string& error) -> bool {
        try {
            expr();
            skipSpaces();
            if (pos < s.size()) {
                fail(_("Unexpected symbol"));
            }
        } catch (const std::string& e) {
            error = e;
            return false;
        }
        out = std::move(rpn);
        return true;
    }

private:
    std::string s;
    size_t pos = 0;
    std::vector<Expression::Token> rpn;

    /// Replace the typographic symbols by ASCII ones
    static auto normalize(std::string t) -> std::string {
        const std::pair<const char*, const char*> repl[] = {
                {"π", "pi"}, {"·", "*"}, {"×", "*"}, {"÷", "/"}, {"−", "-"}, {"²", "^2"}, {"³", "^3"},
                {"√", "sqrt"}, {"**", "^"}, {"[", "("}, {"]", ")"}, {"{", "("}, {"}", ")"}};
        for (const auto& [from, to]: repl) {
            for (size_t p = t.find(from); p != std::string::npos; p = t.find(from, p + std::string(to).size())) {
                t.replace(p, std::string(from).size(), to);
            }
        }
        // Lowercase ASCII letters (Sin, PI...)
        for (char& c: t) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
        return t;
    }

    [[noreturn]] void fail(const char* msg) const {
        throw std::string(msg) + " (" + std::to_string(pos + 1) + ")";
    }

    void skipSpaces() {
        while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) {
            pos++;
        }
    }

    auto peek() -> char {
        skipSpaces();
        return pos < s.size() ? s[pos] : '\0';
    }

    void emit(Expression::Op op, double v = 0, int f = 0) { rpn.push_back({op, v, f}); }

    // expr := term (('+'|'-') term)*
    void expr() {
        term();
        for (char c = peek(); c == '+' || c == '-'; c = peek()) {
            pos++;
            term();
            emit(c == '+' ? Expression::Op::Add : Expression::Op::Sub);
        }
    }

    /// Whether an implicit product starts here: 2x, 2(x), x(x), 2sin(x), (x+1)(x-1)
    auto startsFactor() -> bool {
        char c = peek();
        return c == '(' || c == 'x' || c == 'p' || c == 'e' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
               c == '.';
    }

    // term := unary (('*'|'/') unary | implicit unary)*
    void term() {
        unary();
        while (true) {
            char c = peek();
            if (c == '*' || c == '/') {
                pos++;
                unary();
                emit(c == '*' ? Expression::Op::Mul : Expression::Op::Div);
            } else if (startsFactor()) {
                power();
                emit(Expression::Op::Mul);
            } else {
                break;
            }
        }
    }

    // unary := ('-'|'+') unary | power
    void unary() {
        char c = peek();
        if (c == '-') {
            pos++;
            unary();
            emit(Expression::Op::Neg);
        } else if (c == '+') {
            pos++;
            unary();
        } else {
            power();
        }
    }

    // power := primary ('^' unary)?   (right associative: 2^3^2 = 2^9, and -x^2 = -(x^2))
    void power() {
        primary();
        if (peek() == '^') {
            pos++;
            unary();
            emit(Expression::Op::Pow);
        }
    }

    void primary() {
        char c = peek();
        if (c == '(') {
            pos++;
            expr();
            if (peek() != ')') {
                fail(_("Missing closing parenthesis"));
            }
            pos++;
            return;
        }
        if ((c >= '0' && c <= '9') || c == '.' || c == ',') {
            number();
            return;
        }
        if (c == '|') {  // |x| = abs(x)
            pos++;
            expr();
            if (peek() != '|') {
                fail(_("Missing closing |"));
            }
            pos++;
            emit(Expression::Op::Func, 0, funcIndex("abs"));
            return;
        }
        if (c >= 'a' && c <= 'z') {
            for (int i = 0; i < static_cast<int>(std::size(FUNCS)); ++i) {
                const std::string name = FUNCS[i].name;
                if (s.compare(pos, name.size(), name) == 0) {
                    pos += name.size();
                    // The argument: parenthesized, or a single factor as in "sin x" or "√2"
                    if (peek() == '(') {
                        primary();
                        emit(Expression::Op::Func, 0, i);
                        if (peek() == '^') {  // sin(x)^2 means (sin x)^2
                            pos++;
                            unary();
                            emit(Expression::Op::Pow);
                        }
                        return;
                    }
                    power();
                    emit(Expression::Op::Func, 0, i);
                    return;
                }
            }
            if (s.compare(pos, 2, "pi") == 0) {
                pos += 2;
                emit(Expression::Op::Number, M_PI);
                return;
            }
            if (c == 'x') {
                pos++;
                emit(Expression::Op::X);
                return;
            }
            if (c == 'e') {
                pos++;
                emit(Expression::Op::Number, M_E);
                return;
            }
            fail(_("Unknown name"));
        }
        if (c == '\0') {
            fail(_("The expression is incomplete"));
        }
        fail(_("Unexpected symbol"));
    }

    void number() {
        std::string digits;
        bool sep = false;
        while (pos < s.size()) {
            char c = s[pos];
            if (c >= '0' && c <= '9') {
                digits += c;
            } else if ((c == '.' || c == ',') && !sep && pos + 1 < s.size() && s[pos + 1] >= '0' &&
                       s[pos + 1] <= '9') {
                digits += '.';
                sep = true;
            } else if ((c == '.' || c == ',') && !sep && !digits.empty()) {
                sep = true;  // "2." is 2
            } else {
                break;
            }
            pos++;
        }
        if (digits.empty()) {
            fail(_("Unexpected symbol"));
        }
        emit(Expression::Op::Number, std::strtod(digits.c_str(), nullptr));
    }
};

}  // namespace

auto Expression::parse(const std::string& text, std::string& error) -> std::optional<Expression> {
    Expression e;
    Parser p(text);
    if (!p.run(e.rpn, error)) {
        return std::nullopt;
    }
    if (e.rpn.empty()) {
        error = _("The expression is empty");
        return std::nullopt;
    }
    return e;
}

auto Expression::eval(double x) const -> double {
    double stack[64];
    int top = 0;
    for (const auto& t: rpn) {
        if (top >= 63) {
            return NAN;
        }
        switch (t.op) {
            case Op::Number:
                stack[top++] = t.value;
                break;
            case Op::X:
                stack[top++] = x;
                break;
            case Op::Neg:
                stack[top - 1] = -stack[top - 1];
                break;
            case Op::Func:
                stack[top - 1] = FUNCS[t.func].f(stack[top - 1]);
                break;
            default: {
                const double b = stack[--top];
                double& a = stack[top - 1];
                switch (t.op) {
                    case Op::Add:
                        a += b;
                        break;
                    case Op::Sub:
                        a -= b;
                        break;
                    case Op::Mul:
                        a *= b;
                        break;
                    case Op::Div:
                        a = b == 0 ? NAN : a / b;
                        break;
                    case Op::Pow:
                        a = std::pow(a, b);
                        break;
                    default:
                        break;
                }
            }
        }
    }
    return top == 1 ? stack[0] : NAN;
}

auto Expression::usesX() const -> bool {
    for (const auto& t: rpn) {
        if (t.op == Op::X) {
            return true;
        }
    }
    return false;
}

auto parseConstant(const std::string& text) -> std::optional<double> {
    std::string error;
    auto e = Expression::parse(text, error);
    if (!e || e->usesX()) {
        return std::nullopt;
    }
    double v = e->eval(0);
    if (!std::isfinite(v)) {
        return std::nullopt;
    }
    return v;
}

}  // namespace xoj::aula
