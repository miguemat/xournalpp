/*
 * Xournal++
 *
 * Function plotter: builds the drawing of the graph of one or more functions (axes, ticks, numbers, grid, curves),
 * first as plain lines and labels (for the preview), then as strokes and texts to insert in the page.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional
#include <string>    // for string
#include <vector>    // for vector

#include "model/Element.h"  // for ElementPtr
#include "model/Point.h"    // for Point
#include "util/Color.h"     // for Color

namespace xoj::aula {

struct GraphSpec {
    std::vector<std::string> functions;  ///< one expression of x each
    double xMin = -5;
    double xMax = 5;
    std::optional<double> yMin;  ///< nothing: automatic
    std::optional<double> yMax;
    double widthCm = 12;
    double heightCm = 8;
    bool grid = true;
    bool numbers = true;
    bool piTicks = false;  ///< ticks of the x axis at multiples of π/2
    bool showEquations = true;
    std::string xName = "x";
    std::string yName = "y";
};

struct GraphLine {
    std::vector<Point> points;
    Color color;
    double width;
    int fill = -1;  ///< filled shape: alpha 0 to 255; -1: not filled
};

struct GraphLabel {
    std::string text;
    Point pos;         ///< anchor, in page units relative to the top-left corner of the graph
    double size;       ///< font size in points
    Color color;
    double alignX;     ///< 0: left of the text at pos, 0.5: centered, 1: right
    double alignY;     ///< 0: top at pos, 0.5: centered, 1: bottom
};

struct GraphDrawing {
    std::vector<GraphLine> lines;
    std::vector<GraphLabel> labels;
    double width = 0;   ///< page units
    double height = 0;
    /// The ranges actually shown (the automatic y range is resolved)
    double xMin = 0, xMax = 1, yMin = 0, yMax = 1;

    /// Graph coordinates (page units from the top-left corner) of a point of the plane
    auto toX(double x) const -> double { return (x - xMin) / (xMax - xMin) * width; }
    auto toY(double y) const -> double { return height - (y - yMin) / (yMax - yMin) * height; }
};

/// Colors of the curves, in order
auto curveColor(size_t index) -> Color;

/// Build the drawing. Returns nothing and sets error (translated) if an expression or a range is wrong.
auto buildGraph(const GraphSpec& spec, std::string& error) -> std::optional<GraphDrawing>;

/// A "nice" step (1, 2 or 5 times a power of ten) giving about `target` intervals over `range`
auto niceStep(double range, int target) -> double;

/// Label of a multiple of π/2: "π/2", "π", "3π/2", "-2π"...
auto piLabel(int halfTurns) -> std::string;

/**
 * Cut a sampled curve (graph coordinates; a NaN y means "undefined there") into the pieces that are inside the
 * window [0, height] (with a small margin): leaves the window at its edges and breaks at asymptotes.
 */
auto clipCurve(const std::vector<Point>& samples, double height) -> std::vector<std::vector<Point>>;

/// Strokes and texts of the drawing, with the top-left corner of the graph at `origin`
auto toElements(const GraphDrawing& drawing, const Point& origin) -> std::vector<ElementPtr>;

}  // namespace xoj::aula
