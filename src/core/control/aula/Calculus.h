/*
 * Xournal++
 *
 * Calculus for the animations of the function plotter: numerical derivative and integral, Riemann sums, and the
 * drawings that go over a graph (tangent line, secant line, the graph of f', the area under the curve, the
 * rectangles of a Riemann sum), in the same graph coordinates as GraphDrawing, so that a moment of the animation can
 * be inserted in the page as strokes.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <vector>  // for vector

#include "control/aula/Expression.h"    // for Expression
#include "control/aula/GraphBuilder.h"  // for GraphDrawing, GraphLine, GraphLabel

namespace xoj::aula::calculus {

/// f'(x) by central differences; NaN where f is not differentiable (or not defined) there
auto derivative(const Expression& f, double x) -> double;

/// ∫_a^b f(x) dx by Simpson's rule with n intervals (n is rounded up to an even number); NaN if f is undefined
auto integral(const Expression& f, double a, double b, int n = 2000) -> double;

enum class RiemannMethod { Left, Right, Midpoint, Trapezoid };
auto riemannSum(const Expression& f, double a, double b, int n, RiemannMethod method) -> double;

/// The number of rectangles shown at a moment t ∈ [0, 1] of the Riemann animation: 1, 2, 3, 4, 5, 6, 8, ... 100
auto riemannCountAt(double t) -> int;

struct Overlay {
    std::vector<GraphLine> lines;
    std::vector<GraphLabel> labels;
};

/// Point P(x0, f(x0)) with its tangent line; optionally the graph of f' from the left edge up to x0
auto tangentOverlay(const GraphDrawing& d, const Expression& f, double x0, bool traceDerivative) -> Overlay;

/// Secant line through x0 and x0 + h, with the slope of the secant next to f'(x0)
auto secantOverlay(const GraphDrawing& d, const Expression& f, double x0, double h) -> Overlay;

/// The area between the curve and the x axis from a to x, with the value of the integral
auto areaOverlay(const GraphDrawing& d, const Expression& f, double a, double x) -> Overlay;

/// The n rectangles (or trapezoids) of a Riemann sum over [a, b], with the sum and the integral
auto riemannOverlay(const GraphDrawing& d, const Expression& f, double a, double b, int n, RiemannMethod method)
        -> Overlay;

/// The drawing with an overlay on top
auto compose(const GraphDrawing& base, const Overlay& overlay) -> GraphDrawing;

}  // namespace xoj::aula::calculus
