/*
 * Xournal++
 *
 * A small mathematical expression parser for the function plotter: f(x) = 2x^2 - 3sin(x) + √x ...
 *
 * Accepts + - * / ^ (also ** and ·, ×, ÷), parentheses, implicit products (2x, 3(x+1), (x+1)(x-1), 2sin(x)),
 * the constants pi (π) and e, decimal points or commas (2,5), and the functions
 * sin cos tan asin acos atan sinh cosh tanh sqrt (√) cbrt abs ln log (base 10) log2 exp floor ceil sign.
 * Spanish names also work: sen, tg, arcsen, arccos, arctg, raiz.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional
#include <string>    // for string
#include <vector>    // for vector

namespace xoj::aula {

class Expression {
public:
    /**
     * Parse an expression of the variable x
     * @param error the reason why the text could not be parsed (translated), if it could not
     */
    static auto parse(const std::string& text, std::string& error) -> std::optional<Expression>;

    /// Value of the expression for this x (NaN where it is not defined)
    auto eval(double x) const -> double;

    /// Whether the expression uses the variable x
    auto usesX() const -> bool;

    enum class Op { Number, X, Add, Sub, Mul, Div, Pow, Neg, Func };
    struct Token {
        Op op;
        double value = 0;  ///< for Number
        int func = 0;      ///< for Func
    };

private:
    std::vector<Token> rpn;  ///< the expression in reverse Polish notation
};

/// Parse a constant expression ("2pi", "-3,5"), as used in the range fields
auto parseConstant(const std::string& text) -> std::optional<double>;

}  // namespace xoj::aula
