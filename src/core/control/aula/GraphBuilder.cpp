#include "GraphBuilder.h"

#include <algorithm>  // for sort, min, max
#include <cmath>      // for floor, ceil, isfinite
#include <cstdio>     // for snprintf
#include <memory>     // for make_unique

#include "control/aula/Expression.h"          // for Expression
#include "control/tools/EndpointSnapping.h"   // for formatNumber
#include "model/Font.h"                       // for XojFont
#include "model/Stroke.h"                     // for Stroke
#include "model/Text.h"                       // for Text
#include "util/i18n.h"                        // for _

namespace xoj::aula {

namespace {
constexpr Color AXIS_COLOR = Color(0xff202020U);
constexpr Color GRID_COLOR = Color(0xffcfd6deU);
constexpr Color NUMBER_COLOR = Color(0xff404040U);
constexpr double CM = 72.0 / 2.54;

/// Number for an axis: no needless decimals, decimal separator of the language
auto tickText(double v, double step) -> std::string {
    int decimals = 0;
    for (double s = step; decimals < 6 && std::abs(s - std::round(s)) > 1e-9 * std::max(1.0, std::abs(s));
         s *= 10) {
        decimals++;
    }
    return xoj::snapping::formatNumber(v, decimals);
}
}  // namespace

auto curveColor(size_t index) -> Color {
    static const Color colors[] = {Color(0xff1f6fd1U), Color(0xffd62728U), Color(0xff2ca02cU), Color(0xffff7f0eU),
                                   Color(0xff9467bdU), Color(0xff8c564bU)};
    return colors[index % std::size(colors)];
}

auto niceStep(double range, int target) -> double {
    if (!(range > 0) || target < 1) {
        return 1;
    }
    const double raw = range / target;
    const double mag = std::pow(10, std::floor(std::log10(raw)));
    const double r = raw / mag;
    const double nice = r < 1.5 ? 1 : (r < 3.5 ? 2 : (r < 7.5 ? 5 : 10));
    return nice * mag;
}

auto piLabel(int halfTurns) -> std::string {
    if (halfTurns == 0) {
        return "0";
    }
    const std::string sign = halfTurns < 0 ? "-" : "";
    const int h = std::abs(halfTurns);
    if (h % 2 == 0) {
        const int n = h / 2;
        return sign + (n == 1 ? "" : std::to_string(n)) + "π";
    }
    return sign + (h == 1 ? "" : std::to_string(h)) + "π/2";
}

auto buildGraph(const GraphSpec& spec, std::string& error) -> std::optional<GraphDrawing> {
    if (!(spec.xMax > spec.xMin)) {
        error = _("The end of the x range must be greater than its start");
        return std::nullopt;
    }
    std::vector<Expression> exprs;
    std::vector<std::string> texts;
    for (const auto& f: spec.functions) {
        std::string t = f;
        // Accept "y = ...", "f(x) = ..."
        if (auto eq = t.find('='); eq != std::string::npos) {
            t = t.substr(eq + 1);
        }
        if (t.find_first_not_of(" \t") == std::string::npos) {
            continue;
        }
        std::string err;
        auto e = Expression::parse(t, err);
        if (!e) {
            error = f + ": " + err;
            return std::nullopt;
        }
        exprs.push_back(*e);
        texts.push_back(t);
    }
    if (exprs.empty()) {
        error = _("Write at least one function, for example 2x + 1 or sin(x)");
        return std::nullopt;
    }

    constexpr int SAMPLES = 800;
    const double dx = (spec.xMax - spec.xMin) / SAMPLES;
    std::vector<std::vector<double>> values(exprs.size(), std::vector<double>(SAMPLES + 1));
    for (size_t k = 0; k < exprs.size(); ++k) {
        for (int i = 0; i <= SAMPLES; ++i) {
            values[k][static_cast<size_t>(i)] = exprs[k].eval(spec.xMin + i * dx);
        }
    }

    // Automatic y range: the middle 96% of the values (so that asymptotes do not flatten everything), with a margin
    double yMin, yMax;
    if (spec.yMin && spec.yMax) {
        yMin = *spec.yMin;
        yMax = *spec.yMax;
    } else {
        std::vector<double> all;
        for (const auto& v: values) {
            for (double y: v) {
                if (std::isfinite(y)) {
                    all.push_back(y);
                }
            }
        }
        double lo = -1, hi = 1;
        if (!all.empty()) {
            std::sort(all.begin(), all.end());
            lo = all[all.size() * 2 / 100];
            hi = all[std::min(all.size() - 1, all.size() * 98 / 100)];
            if (hi - lo < 1e-9) {
                lo -= 1;
                hi += 1;
            }
            const double pad = 0.08 * (hi - lo);
            lo -= pad;
            hi += pad;
            // Show the x axis if it is close
            if (lo > 0 && lo < 0.25 * (hi - lo)) {
                lo = 0;
            }
            if (hi < 0 && -hi < 0.25 * (hi - lo)) {
                hi = 0;
            }
        }
        yMin = spec.yMin.value_or(lo);
        yMax = spec.yMax.value_or(hi);
    }
    if (!(yMax > yMin)) {
        error = _("The end of the y range must be greater than its start");
        return std::nullopt;
    }

    GraphDrawing d;
    d.width = std::max(spec.widthCm, 2.0) * CM;
    d.height = std::max(spec.heightCm, 2.0) * CM;
    const double W = d.width, H = d.height;
    d.xMin = spec.xMin;
    d.xMax = spec.xMax;
    d.yMin = yMin;
    d.yMax = yMax;
    auto px = [&](double x) { return (x - spec.xMin) / (spec.xMax - spec.xMin) * W; };
    auto py = [&](double y) { return H - (y - yMin) / (yMax - yMin) * H; };

    // Where the axes go: through 0 if 0 is in the range, otherwise along the edge
    const double axisY = (yMin <= 0 && yMax >= 0) ? py(0) : (yMax < 0 ? 0 : H);
    const double axisX = (spec.xMin <= 0 && spec.xMax >= 0) ? px(0) : (spec.xMax < 0 ? W : 0);

    // Ticks
    struct Tick {
        double pos;
        std::string text;
    };
    std::vector<Tick> xTicks, yTicks;
    if (spec.piTicks) {
        const double half = M_PI / 2;
        int stepHalves = std::max(1, static_cast<int>(std::ceil((spec.xMax - spec.xMin) / half / 12)));
        for (int h = static_cast<int>(std::ceil(spec.xMin / half)); h * half <= spec.xMax + 1e-9; ++h) {
            if (h % stepHalves == 0) {
                xTicks.push_back({px(h * half), piLabel(h)});
            }
        }
    } else {
        const double sx = niceStep(spec.xMax - spec.xMin, std::max(4, static_cast<int>(spec.widthCm)));
        for (double v = std::ceil(spec.xMin / sx) * sx; v <= spec.xMax + 1e-9 * sx; v += sx) {
            xTicks.push_back({px(v), tickText(std::abs(v) < 1e-12 ? 0 : v, sx)});
        }
    }
    const double sy = niceStep(yMax - yMin, std::max(4, static_cast<int>(spec.heightCm)));
    for (double v = std::ceil(yMin / sy) * sy; v <= yMax + 1e-9 * sy; v += sy) {
        yTicks.push_back({py(v), tickText(std::abs(v) < 1e-12 ? 0 : v, sy)});
    }

    if (spec.grid) {
        for (const auto& t: xTicks) {
            d.lines.push_back({{Point(t.pos, 0), Point(t.pos, H)}, GRID_COLOR, 0.4});
        }
        for (const auto& t: yTicks) {
            d.lines.push_back({{Point(0, t.pos), Point(W, t.pos)}, GRID_COLOR, 0.4});
        }
    }

    // Curves, cut where the function is undefined, jumps (tan, 1/x) or leaves the window
    for (size_t k = 0; k < exprs.size(); ++k) {
        std::vector<Point> samples;
        samples.reserve(SAMPLES + 1);
        for (int i = 0; i <= SAMPLES; ++i) {
            const double y = values[k][static_cast<size_t>(i)];
            samples.emplace_back(px(spec.xMin + i * dx), std::isfinite(y) ? py(y) : NAN);
        }
        for (auto& piece: clipCurve(samples, H)) {
            d.lines.push_back({std::move(piece), curveColor(k), 1.6});
        }
    }

    // Axes with arrows
    const double arrow = 6;
    d.lines.push_back({{Point(0, axisY), Point(W + 8, axisY)}, AXIS_COLOR, 1.1});
    d.lines.push_back({{Point(W + 8 - arrow, axisY - arrow / 2), Point(W + 8, axisY),
                        Point(W + 8 - arrow, axisY + arrow / 2)},
                       AXIS_COLOR,
                       1.1});
    d.lines.push_back({{Point(axisX, H), Point(axisX, -8)}, AXIS_COLOR, 1.1});
    d.lines.push_back(
            {{Point(axisX - arrow / 2, -8 + arrow), Point(axisX, -8), Point(axisX + arrow / 2, -8 + arrow)},
             AXIS_COLOR,
             1.1});
    d.labels.push_back({spec.xName, Point(W + 12, axisY), 11, AXIS_COLOR, 0, 0.5});
    d.labels.push_back({spec.yName, Point(axisX + 6, -10), 11, AXIS_COLOR, 0, 1});

    // Tick marks and numbers (the 0 once, at the origin)
    const double tick = 3;
    for (const auto& t: xTicks) {
        if (std::abs(t.pos - axisX) < 1e-6 && t.text == "0") {
            if (spec.numbers) {
                d.labels.push_back({"0", Point(axisX - 3, axisY + 3), 8, NUMBER_COLOR, 1, 0});
            }
            continue;
        }
        d.lines.push_back({{Point(t.pos, axisY - tick), Point(t.pos, axisY + tick)}, AXIS_COLOR, 0.8});
        if (spec.numbers) {
            d.labels.push_back({t.text, Point(t.pos, axisY + 4), 8, NUMBER_COLOR, 0.5, 0});
        }
    }
    for (const auto& t: yTicks) {
        if (std::abs(t.pos - axisY) < 1e-6) {
            continue;
        }
        d.lines.push_back({{Point(axisX - tick, t.pos), Point(axisX + tick, t.pos)}, AXIS_COLOR, 0.8});
        if (spec.numbers) {
            d.labels.push_back({t.text, Point(axisX - 5, t.pos), 8, NUMBER_COLOR, 1, 0.5});
        }
    }

    if (spec.showEquations) {
        double y = 4;
        for (size_t k = 0; k < texts.size(); ++k) {
            std::string t = texts[k];
            t.erase(0, t.find_first_not_of(" \t"));
            d.labels.push_back({"y = " + t, Point(W - 4, y), 10, curveColor(k), 1, 0});
            y += 14;
        }
    }
    return d;
}

auto clipCurve(const std::vector<Point>& samples, double H) -> std::vector<std::vector<Point>> {
    std::vector<std::vector<Point>> out;
    std::vector<Point> cur;
    auto flush = [&] {
        if (cur.size() >= 2) {
            out.push_back(cur);
        }
        cur.clear();
    };
    const double margin = 0.02 * H;
    const double lo = -margin, hi = H + margin;
    std::optional<Point> prev;  // previous defined sample
    for (const Point& P: samples) {
        if (!std::isfinite(P.y)) {
            flush();
            prev.reset();
            continue;
        }
        if (!prev) {
            if (P.y >= lo && P.y <= hi) {
                cur.push_back(P);
            }
            prev = P;
            continue;
        }
        const Point A0 = *prev;
        prev = P;
        // An asymptote (tan, 1/x): a jump from one side of the window to the other
        if ((A0.y < lo && P.y > hi) || (A0.y > hi && P.y < lo)) {
            flush();
            continue;
        }
        // Keep the part of the segment inside the window
        const double dyv = P.y - A0.y;
        double tmin = 0, tmax = 1;
        if (std::abs(dyv) < 1e-12) {
            if (A0.y < lo || A0.y > hi) {
                flush();
                continue;
            }
        } else {
            const double ta = (lo - A0.y) / dyv;
            const double tb = (hi - A0.y) / dyv;
            tmin = std::max(0.0, std::min(ta, tb));
            tmax = std::min(1.0, std::max(ta, tb));
            if (tmin > tmax) {
                flush();
                continue;
            }
        }
        auto lerp = [&](double t) { return Point(A0.x + t * (P.x - A0.x), A0.y + t * dyv); };
        if (cur.empty()) {
            cur.push_back(lerp(tmin));
        }
        cur.push_back(lerp(tmax));
        if (tmax < 1) {
            flush();  // the curve leaves the window
        }
    }
    flush();
    return out;
}

auto toElements(const GraphDrawing& drawing, const Point& origin) -> std::vector<ElementPtr> {
    std::vector<ElementPtr> out;
    for (const auto& l: drawing.lines) {
        auto s = std::make_unique<Stroke>();
        s->setColor(l.color);
        s->setWidth(l.width);
        s->setFill(l.fill);
        for (const auto& p: l.points) {
            s->addPoint(Point(p.x + origin.x, p.y + origin.y));
        }
        out.push_back(std::move(s));
    }
    for (const auto& lb: drawing.labels) {
        auto t = std::make_unique<Text>();
        t->setText(lb.text);
        t->setFont(XojFont("Sans", lb.size));
        t->setColor(lb.color);
        const auto box = t->getBoundingBox();
        const double x = origin.x + lb.pos.x - lb.alignX * box.width;
        const double y = origin.y + lb.pos.y - lb.alignY * box.height;
        t->move(x - box.x, y - box.y);
        out.push_back(std::move(t));
    }
    return out;
}

}  // namespace xoj::aula
