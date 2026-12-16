#include <cmath>
#include <string>

#include <gtest/gtest.h>

#include "control/aula/Calculus.h"

using namespace xoj::aula;
using namespace xoj::aula::calculus;

namespace {
auto expr(const char* s) -> Expression {
    std::string error;
    auto e = Expression::parse(s, error);
    EXPECT_TRUE(e) << error;
    return *e;
}

auto graph(const char* f, double x0, double x1) -> GraphDrawing {
    GraphSpec spec;
    spec.functions = {f};
    spec.xMin = x0;
    spec.xMax = x1;
    std::string error;
    auto d = buildGraph(spec, error);
    EXPECT_TRUE(d) << error;
    return *d;
}
}  // namespace

TEST(Calculus, derivative) {
    EXPECT_NEAR(derivative(expr("x^2"), 3), 6, 1e-5);
    EXPECT_NEAR(derivative(expr("sin(x)"), 0), 1, 1e-6);
    EXPECT_NEAR(derivative(expr("e^x"), 1), M_E, 1e-5);
    EXPECT_TRUE(std::isnan(derivative(expr("|x|"), 0)));      // a corner
    EXPECT_TRUE(std::isnan(derivative(expr("sqrt(x)"), -1)));  // not defined
}

TEST(Calculus, integral) {
    EXPECT_NEAR(integral(expr("x^2"), 0, 3), 9, 1e-9);
    EXPECT_NEAR(integral(expr("sin(x)"), 0, M_PI), 2, 1e-9);
    EXPECT_NEAR(integral(expr("x"), -1, 1), 0, 1e-12);  // area above minus area below
    EXPECT_NEAR(integral(expr("x^2"), 3, 0), -9, 1e-9);
    EXPECT_TRUE(std::isnan(integral(expr("1/x"), -1, 1)));
}

TEST(Calculus, riemannSums) {
    const auto f = expr("x");
    EXPECT_NEAR(riemannSum(f, 0, 1, 2, RiemannMethod::Left), 0.25, 1e-12);
    EXPECT_NEAR(riemannSum(f, 0, 1, 2, RiemannMethod::Right), 0.75, 1e-12);
    EXPECT_NEAR(riemannSum(f, 0, 1, 2, RiemannMethod::Midpoint), 0.5, 1e-12);
    EXPECT_NEAR(riemannSum(f, 0, 1, 2, RiemannMethod::Trapezoid), 0.5, 1e-12);
    // more rectangles, closer to the integral
    const auto g = expr("x^2");
    EXPECT_LT(std::abs(riemannSum(g, 0, 3, 100, RiemannMethod::Left) - 9),
              std::abs(riemannSum(g, 0, 3, 10, RiemannMethod::Left) - 9));
    EXPECT_EQ(riemannCountAt(0), 1);
    EXPECT_EQ(riemannCountAt(1), 100);
    EXPECT_LE(riemannCountAt(0.5), riemannCountAt(0.6));
}

TEST(Calculus, overlaysStayInsideTheGraph) {
    const auto d = graph("x^2", -3, 3);
    const auto f = expr("x^2");
    auto check = [&](const Overlay& o) {
        ASSERT_FALSE(o.labels.empty());
        for (const auto& l: o.lines) {
            for (const auto& p: l.points) {
                EXPECT_GE(p.x, -5);
                EXPECT_LE(p.x, d.width + 5);
                EXPECT_GE(p.y, -0.05 * d.height);
                EXPECT_LE(p.y, 1.05 * d.height);
            }
        }
    };
    check(tangentOverlay(d, f, 1.5, true));
    check(secantOverlay(d, f, 1, 0.5));
    check(areaOverlay(d, f, -1, 2));
    check(riemannOverlay(d, f, -1, 2, 16, RiemannMethod::Midpoint));

    // The tangent at x = 1 is y = 2x - 1: it is drawn and its equation is written
    auto t = tangentOverlay(d, f, 1, false);
    EXPECT_NE(t.labels[0].text.find("y = 2"), std::string::npos) << t.labels[0].text;
    // The area is a filled shape
    auto a = areaOverlay(d, f, 0, 2);
    bool filled = false;
    for (const auto& l: a.lines) {
        filled |= l.fill > 0;
    }
    EXPECT_TRUE(filled);
    // 16 rectangles
    EXPECT_GE(riemannOverlay(d, f, 0, 2, 16, RiemannMethod::Left).lines.size(), 16U);
}
