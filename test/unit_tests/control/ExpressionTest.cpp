#include <cmath>
#include <string>

#include <gtest/gtest.h>

#include "control/aula/Expression.h"

using xoj::aula::Expression;
using xoj::aula::parseConstant;

namespace {
auto ev(const std::string& text, double x) -> double {
    std::string error;
    auto e = Expression::parse(text, error);
    EXPECT_TRUE(e.has_value()) << text << ": " << error;
    return e ? e->eval(x) : NAN;
}
}  // namespace

TEST(Expression, arithmeticAndPrecedence) {
    EXPECT_DOUBLE_EQ(ev("1+2*3", 0), 7);
    EXPECT_DOUBLE_EQ(ev("(1+2)*3", 0), 9);
    EXPECT_DOUBLE_EQ(ev("2^3^2", 0), 512);
    EXPECT_DOUBLE_EQ(ev("-x^2", 3), -9);
    EXPECT_DOUBLE_EQ(ev("10/4", 0), 2.5);
    EXPECT_DOUBLE_EQ(ev("2**3", 0), 8);
}

TEST(Expression, implicitProducts) {
    EXPECT_DOUBLE_EQ(ev("2x", 3), 6);
    EXPECT_DOUBLE_EQ(ev("2x^2", 3), 18);
    EXPECT_DOUBLE_EQ(ev("3(x+1)", 1), 6);
    EXPECT_DOUBLE_EQ(ev("(x+1)(x-1)", 3), 8);
    EXPECT_NEAR(ev("2sin(x)", M_PI / 2), 2, 1e-12);
    EXPECT_NEAR(ev("2pi", 0), 2 * M_PI, 1e-12);
}

TEST(Expression, functionsAndSymbols) {
    EXPECT_NEAR(ev("sen(x)", M_PI / 6), 0.5, 1e-12);
    EXPECT_NEAR(ev("sin(x)^2 + cos(x)^2", 0.7), 1, 1e-12);
    EXPECT_NEAR(ev("√x", 9), 3, 1e-12);
    EXPECT_NEAR(ev("√(x+7)", 9), 4, 1e-12);
    EXPECT_NEAR(ev("x²", 4), 16, 1e-12);
    EXPECT_NEAR(ev("3·x", 2), 6, 1e-12);
    EXPECT_NEAR(ev("|x-5|", 2), 3, 1e-12);
    EXPECT_NEAR(ev("ln(e)", 0), 1, 1e-12);
    EXPECT_NEAR(ev("log(1000)", 0), 3, 1e-12);
    EXPECT_NEAR(ev("Sin(PI)", 0), 0, 1e-12);
    EXPECT_NEAR(ev("sinh(0)+cosh(0)", 0), 1, 1e-12);
    EXPECT_NEAR(ev("exp(2x)", 0.5), M_E, 1e-12);
}

TEST(Expression, decimalComma) {
    EXPECT_DOUBLE_EQ(ev("2,5x", 2), 5);
    EXPECT_DOUBLE_EQ(ev("0.5 + 0,25", 0), 0.75);
}

TEST(Expression, undefinedValues) {
    EXPECT_TRUE(std::isnan(ev("1/x", 0)));
    EXPECT_TRUE(std::isnan(ev("sqrt(x)", -1)));
}

TEST(Expression, errors) {
    std::string error;
    EXPECT_FALSE(Expression::parse("2+", error).has_value());
    EXPECT_FALSE(error.empty());
    EXPECT_FALSE(Expression::parse("sin(x", error).has_value());
    EXPECT_FALSE(Expression::parse("foo(x)", error).has_value());
    EXPECT_FALSE(Expression::parse("", error).has_value());
    EXPECT_FALSE(Expression::parse("2 $ 3", error).has_value());
}

TEST(Expression, constants) {
    EXPECT_NEAR(parseConstant("-2pi").value(), -2 * M_PI, 1e-12);
    EXPECT_NEAR(parseConstant("3,5").value(), 3.5, 1e-12);
    EXPECT_FALSE(parseConstant("x+1").has_value());
    EXPECT_FALSE(parseConstant("abc").has_value());
}

#include "control/aula/GraphBuilder.h"

using xoj::aula::buildGraph;
using xoj::aula::GraphSpec;

TEST(GraphBuilder, niceStepsAndPiLabels) {
    EXPECT_DOUBLE_EQ(xoj::aula::niceStep(10, 10), 1);
    EXPECT_DOUBLE_EQ(xoj::aula::niceStep(10, 4), 2);
    EXPECT_DOUBLE_EQ(xoj::aula::niceStep(0.7, 8), 0.1);
    EXPECT_EQ(xoj::aula::piLabel(1), "π/2");
    EXPECT_EQ(xoj::aula::piLabel(2), "π");
    EXPECT_EQ(xoj::aula::piLabel(-3), "-3π/2");
    EXPECT_EQ(xoj::aula::piLabel(4), "2π");
}

TEST(GraphBuilder, curveStaysInsideTheWindow) {
    GraphSpec s;
    s.functions = {"tan(x)"};
    s.xMin = -3;
    s.xMax = 3;
    s.yMin = -4;
    s.yMax = 4;
    std::string error;
    auto d = buildGraph(s, error);
    ASSERT_TRUE(d.has_value()) << error;
    // tan has asymptotes at ±π/2: at least three separate pieces, none crossing the window from top to bottom
    int pieces = 0;
    const double margin = 0.03 * d->height;
    for (const auto& l: d->lines) {
        if (l.color == xoj::aula::curveColor(0) && l.width > 1.5) {
            pieces++;
            for (const auto& p: l.points) {
                EXPECT_GE(p.y, -margin);
                EXPECT_LE(p.y, d->height + margin);
            }
        }
    }
    EXPECT_GE(pieces, 3);
}

TEST(GraphBuilder, errorsAreReported) {
    GraphSpec s;
    s.functions = {"2x +"};
    std::string error;
    EXPECT_FALSE(buildGraph(s, error).has_value());
    EXPECT_FALSE(error.empty());
    s.functions = {"x"};
    s.xMin = 3;
    s.xMax = 1;
    EXPECT_FALSE(buildGraph(s, error).has_value());
}

TEST(GraphBuilder, acceptsEquations) {
    GraphSpec s;
    s.functions = {"y = 2x + 1", "f(x) = x^2", ""};
    std::string error;
    auto d = buildGraph(s, error);
    ASSERT_TRUE(d.has_value()) << error;
}
