#include "Calculus.h"

#include <algorithm>  // for clamp, min, max
#include <cmath>      // for isfinite, abs

#include "control/tools/EndpointSnapping.h"  // for formatNumber
#include "util/i18n.h"                       // for _

namespace xoj::aula::calculus {

namespace {
constexpr Color TANGENT_COLOR = Color(0xffe0218aU);  // magenta
constexpr Color POINT_COLOR = Color(0xff202020U);
constexpr Color DERIVATIVE_COLOR = Color(0xff2ca02cU);  // green: the graph of f'
constexpr Color SECANT_COLOR = Color(0xffff7f0eU);      // orange
constexpr Color AREA_COLOR = Color(0xff1f6fd1U);
constexpr Color NEGATIVE_COLOR = Color(0xffd62728U);
constexpr Color RIEMANN_COLOR = Color(0xffff7f0eU);
constexpr Color INFO_COLOR = Color(0xff202020U);

auto fmt(double v, int decimals = 2) -> std::string {
    return std::isfinite(v) ? xoj::snapping::formatNumber(v, decimals) : std::string("—");
}

/// "+ 1,25" or "− 1,25"
auto signedTerm(double v) -> std::string { return (v < 0 ? "− " : "+ ") + fmt(std::abs(v)); }

/// The segment of the line through (x0, y0) with slope m that is inside the graph window (graph coordinates)
auto lineThrough(const GraphDrawing& d, double x0, double y0, double m) -> std::vector<Point> {
    const double xa = d.xMin, xb = d.xMax;
    const double ya = y0 + m * (xa - x0), yb = y0 + m * (xb - x0);
    const double dy = yb - ya;
    double t0 = 0, t1 = 1;
    if (std::abs(dy) < 1e-15) {
        if (ya < d.yMin || ya > d.yMax) {
            return {};
        }
    } else {
        const double ta = (d.yMin - ya) / dy;
        const double tb = (d.yMax - ya) / dy;
        t0 = std::max(0.0, std::min(ta, tb));
        t1 = std::min(1.0, std::max(ta, tb));
        if (t0 > t1) {
            return {};
        }
    }
    auto at = [&](double t) { return Point(d.toX(xa + t * (xb - xa)), d.toY(ya + t * dy)); };
    return {at(t0), at(t1)};
}

auto dot(double x, double y, double r, Color c) -> GraphLine {
    std::vector<Point> pts;
    for (int i = 0; i <= 24; ++i) {
        const double a = i * 2 * M_PI / 24;
        pts.emplace_back(x + r * std::cos(a), y + r * std::sin(a));
    }
    return {pts, c, 0.8, 255};
}

auto clampY(const GraphDrawing& d, double y) -> double { return std::clamp(y, 0.0, d.height); }

/// The box of text at the top-left corner of the graph
auto info(const std::string& text) -> GraphLabel { return {text, Point(6, 4), 9, INFO_COLOR, 0, 0}; }
}  // namespace

auto derivative(const Expression& f, double x) -> double {
    const double h = 1e-5 * std::max(1.0, std::abs(x));
    const double a = f.eval(x - h);
    const double b = f.eval(x + h);
    const double c = f.eval(x);
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c)) {
        return NAN;
    }
    const double left = (c - a) / h;
    const double right = (b - c) / h;
    // A corner (|x| at 0): the side derivatives disagree
    if (std::abs(left - right) > 1e-2 * std::max(1.0, std::abs(left) + std::abs(right))) {
        return NAN;
    }
    return (b - a) / (2 * h);
}

auto integral(const Expression& f, double a, double b, int n) -> double {
    if (a == b) {
        return 0;
    }
    n = std::max(2, n + (n % 2));
    const double h = (b - a) / n;
    double sum = 0;
    for (int i = 0; i <= n; ++i) {
        const double y = f.eval(a + i * h);
        if (!std::isfinite(y)) {
            return NAN;
        }
        sum += y * (i == 0 || i == n ? 1 : (i % 2 ? 4 : 2));
    }
    return sum * h / 3;
}

auto riemannSum(const Expression& f, double a, double b, int n, RiemannMethod method) -> double {
    n = std::max(1, n);
    const double w = (b - a) / n;
    double sum = 0;
    for (int i = 0; i < n; ++i) {
        const double x0 = a + i * w;
        double y;
        switch (method) {
            case RiemannMethod::Left:
                y = f.eval(x0);
                break;
            case RiemannMethod::Right:
                y = f.eval(x0 + w);
                break;
            case RiemannMethod::Midpoint:
                y = f.eval(x0 + w / 2);
                break;
            case RiemannMethod::Trapezoid:
            default:
                y = (f.eval(x0) + f.eval(x0 + w)) / 2;
                break;
        }
        if (!std::isfinite(y)) {
            return NAN;
        }
        sum += y * w;
    }
    return sum;
}

auto riemannCountAt(double t) -> int {
    static const int counts[] = {1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 25, 32, 40, 50, 64, 80, 100};
    const int n = static_cast<int>(std::size(counts));
    const int i = std::clamp(static_cast<int>(t * n), 0, n - 1);
    return counts[i];
}

auto tangentOverlay(const GraphDrawing& d, const Expression& f, double x0, bool traceDerivative) -> Overlay {
    Overlay o;
    if (traceDerivative) {
        // The graph of f' from the left edge to x0: each point of it is the slope of the tangent
        std::vector<Point> samples;
        const int n = 400;
        for (int i = 0; i <= n; ++i) {
            const double x = d.xMin + (x0 - d.xMin) * i / n;
            const double m = derivative(f, x);
            samples.emplace_back(d.toX(x), std::isfinite(m) ? d.toY(m) : NAN);
        }
        for (auto& piece: clipCurve(samples, d.height)) {
            o.lines.push_back({std::move(piece), DERIVATIVE_COLOR, 1.4});
        }
        const double m0 = derivative(f, x0);
        if (std::isfinite(m0) && m0 >= d.yMin && m0 <= d.yMax) {
            // From the point of f to the point of f': both have the same x
            o.lines.push_back({{Point(d.toX(x0), d.toY(m0)), Point(d.toX(x0), clampY(d, d.toY(f.eval(x0))))},
                               DERIVATIVE_COLOR,
                               0.5});
            o.lines.push_back(dot(d.toX(x0), d.toY(m0), 2.2, DERIVATIVE_COLOR));
        }
    }

    const double y0 = f.eval(x0);
    const double m = derivative(f, x0);
    std::string text = "x = " + fmt(x0) + "\n" + "f(x) = " + fmt(y0);
    if (std::isfinite(y0) && std::isfinite(m)) {
        auto seg = lineThrough(d, x0, y0, m);
        if (seg.size() == 2) {
            o.lines.push_back({seg, TANGENT_COLOR, 1.4});
        }
        text += "\nf′(x) = " + fmt(m) + "   " + _("(slope of the tangent)");
        text += "\n" + std::string(_("Tangent:")) + " y = " + fmt(m) + "x " + signedTerm(y0 - m * x0);
    } else {
        text += "\nf′(x): " + std::string(_("not defined here"));
    }
    if (std::isfinite(y0) && y0 >= d.yMin && y0 <= d.yMax) {
        o.lines.push_back(dot(d.toX(x0), d.toY(y0), 2.6, POINT_COLOR));
    }
    o.labels.push_back(info(text));
    return o;
}

auto secantOverlay(const GraphDrawing& d, const Expression& f, double x0, double h) -> Overlay {
    Overlay o;
    const double y0 = f.eval(x0);
    const double y1 = f.eval(x0 + h);
    const double m = derivative(f, x0);
    std::string text = "x = " + fmt(x0) + "      h = " + fmt(h, 3);
    if (std::isfinite(y0) && std::isfinite(y1) && h != 0) {
        const double ms = (y1 - y0) / h;
        auto seg = lineThrough(d, x0, y0, ms);
        if (seg.size() == 2) {
            o.lines.push_back({seg, SECANT_COLOR, 1.4});
        }
        // The increments Δx = h and Δy, as a right triangle
        if (y1 >= d.yMin && y1 <= d.yMax && y0 >= d.yMin && y0 <= d.yMax) {
            o.lines.push_back({{Point(d.toX(x0), d.toY(y0)), Point(d.toX(x0 + h), d.toY(y0)),
                                Point(d.toX(x0 + h), d.toY(y1))},
                               SECANT_COLOR,
                               0.6});
            o.lines.push_back(dot(d.toX(x0 + h), d.toY(y1), 2.2, SECANT_COLOR));
        }
        text += "\n" + std::string(_("Secant slope")) + " = (f(x+h) − f(x)) / h = " + fmt(ms, 3);
    }
    if (std::isfinite(m)) {
        auto seg = lineThrough(d, x0, y0, m);
        if (seg.size() == 2) {
            o.lines.push_back({seg, TANGENT_COLOR, 0.8});
        }
        text += "\nf′(x) = " + fmt(m, 3) + "   " + _("(the limit when h → 0)");
    }
    if (std::isfinite(y0) && y0 >= d.yMin && y0 <= d.yMax) {
        o.lines.push_back(dot(d.toX(x0), d.toY(y0), 2.6, POINT_COLOR));
    }
    o.labels.push_back(info(text));
    return o;
}

auto areaOverlay(const GraphDrawing& d, const Expression& f, double a, double x) -> Overlay {
    Overlay o;
    const double axis = clampY(d, d.toY(0));
    if (x != a) {
        // The region between the curve and the x axis: blue where f > 0, red where f < 0 (it counts as negative)
        const int n = std::max(2, static_cast<int>(std::abs(d.toX(x) - d.toX(a)) / 2));
        std::vector<double> ys;
        bool ok = true;
        for (int i = 0; i <= n && ok; ++i) {
            const double y = f.eval(a + (x - a) * i / n);
            ok = std::isfinite(y);
            ys.push_back(y);
        }
        if (ok) {
            for (int sign: {1, -1}) {
                std::vector<Point> pts;
                pts.emplace_back(d.toX(a), axis);
                bool any = false;
                for (int i = 0; i <= n; ++i) {
                    const double y = sign > 0 ? std::max(ys[static_cast<size_t>(i)], 0.0) :
                                                std::min(ys[static_cast<size_t>(i)], 0.0);
                    any |= y != 0;
                    pts.emplace_back(d.toX(a + (x - a) * i / n), clampY(d, d.toY(y)));
                }
                pts.emplace_back(d.toX(x), axis);
                pts.push_back(pts.front());
                if (any) {
                    o.lines.push_back({pts, sign > 0 ? AREA_COLOR : NEGATIVE_COLOR, 0.6, 70});
                }
            }
        }
        // The moving edge
        const double yx = f.eval(x);
        if (std::isfinite(yx)) {
            o.lines.push_back({{Point(d.toX(x), axis), Point(d.toX(x), clampY(d, d.toY(yx)))}, AREA_COLOR, 1.2});
        }
    }
    const double value = integral(f, a, x);
    o.labels.push_back(info("∫ " + std::string(_("from")) + " " + fmt(a) + " " + _("to") + " " + fmt(x) +
                            " " + _("of") + " f(x) dx = " + fmt(value, 3) + "\n" +
                            _("(area above the x axis minus area below it)")));
    return o;
}

auto riemannOverlay(const GraphDrawing& d, const Expression& f, double a, double b, int n, RiemannMethod method)
        -> Overlay {
    Overlay o;
    n = std::max(1, n);
    const double w = (b - a) / n;
    const double axis = clampY(d, d.toY(0));
    for (int i = 0; i < n; ++i) {
        const double x0 = a + i * w;
        const double x1 = x0 + w;
        std::vector<Point> shape;
        if (method == RiemannMethod::Trapezoid) {
            const double ya = f.eval(x0), yb = f.eval(x1);
            if (!std::isfinite(ya) || !std::isfinite(yb)) {
                continue;
            }
            shape = {Point(d.toX(x0), axis), Point(d.toX(x0), clampY(d, d.toY(ya))),
                     Point(d.toX(x1), clampY(d, d.toY(yb))), Point(d.toX(x1), axis)};
        } else {
            const double xs = method == RiemannMethod::Left ? x0 : (method == RiemannMethod::Right ? x1 : x0 + w / 2);
            const double y = f.eval(xs);
            if (!std::isfinite(y)) {
                continue;
            }
            const double top = clampY(d, d.toY(y));
            shape = {Point(d.toX(x0), axis), Point(d.toX(x0), top), Point(d.toX(x1), top), Point(d.toX(x1), axis)};
        }
        shape.push_back(shape.front());
        o.lines.push_back({shape, RIEMANN_COLOR, n > 40 ? 0.3 : 0.6, 60});
    }
    const char* names[] = {N_("left"), N_("right"), N_("midpoint"), N_("trapezoids")};
    const double s = riemannSum(f, a, b, n, method);
    const double exact = integral(f, a, b);
    std::string text = "n = " + std::to_string(n) + "   (" + _(names[static_cast<int>(method)]) + ")   Δx = " +
                       fmt(w, 3) + "\n" + _("Sum of the areas") + " = " + fmt(s, 4) + "\n∫ " + _("from") + " " +
                       fmt(a) + " " + _("to") + " " + fmt(b) + " = " + fmt(exact, 4) + "\n" + _("Difference") + " = " +
                       fmt(s - exact, 4);
    o.labels.push_back(info(text));
    return o;
}

auto compose(const GraphDrawing& base, const Overlay& overlay) -> GraphDrawing {
    GraphDrawing d = base;
    d.lines.insert(d.lines.end(), overlay.lines.begin(), overlay.lines.end());
    d.labels.insert(d.labels.end(), overlay.labels.begin(), overlay.labels.end());
    return d;
}

}  // namespace xoj::aula::calculus
