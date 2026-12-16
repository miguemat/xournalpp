#include "RegionFill.h"

#include <algorithm>      // for max, min
#include <cmath>          // for sqrt, ceil
#include <cstdint>        // for uint8_t
#include <iterator>       // for next
#include <random>         // for mt19937
#include <unordered_map>  // for unordered_multimap

#include <cairo.h>
#include <glib.h>

#include "model/Image.h"     // for Image
#include "model/Stroke.h"    // for Stroke
#include "util/PathUtil.h"   // for getConfigFile
#include "util/StringUtils.h"  // for char_cast
#include "util/i18n.h"       // for _

namespace xoj::aula::fill {

namespace {

/// A binary image: 1 inside the region (or wall), 0 outside
struct Rgba {
    double r, g, b, a;
};

struct Grid {
    int w = 0, h = 0;
    std::vector<uint8_t> v;
    Grid(int w, int h): w(w), h(h), v(static_cast<size_t>(w) * static_cast<size_t>(h), 0) {}
    auto at(int x, int y) -> uint8_t& { return v[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)]; }
    auto get(int x, int y) const -> uint8_t {
        if (x < 0 || y < 0 || x >= w || y >= h) {
            return 0;
        }
        return v[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
    }
};

/// Walls: every stroke drawn with its width plus the gap on each side
auto drawWalls(const std::vector<const Stroke*>& walls, int w, int h, double k, double gap) -> Grid {
    cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_A8, w, h);
    cairo_t* cr = cairo_create(surf);
    cairo_scale(cr, k, k);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_NONE);
    for (const Stroke* s: walls) {
        const auto& pts = s->getPointVector();
        if (pts.empty() || isBucketFill(*s)) {
            continue;
        }
        cairo_move_to(cr, pts[0].x, pts[0].y);
        for (size_t i = 1; i < pts.size(); ++i) {
            cairo_line_to(cr, pts[i].x, pts[i].y);
        }
        if (pts.size() == 1) {
            cairo_line_to(cr, pts[0].x, pts[0].y);  // a dot
        }
        // At least one pixel, so that thin lines are not missed between pixel centers
        cairo_set_line_width(cr, std::max(s->getWidth() + 2 * gap, 1.5 / k));
        cairo_stroke(cr);
    }
    cairo_destroy(cr);
    cairo_surface_flush(surf);
    Grid g(w, h);
    const unsigned char* data = cairo_image_surface_get_data(surf);
    const int stride = cairo_image_surface_get_stride(surf);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            g.at(x, y) = data[y * stride + x] > 0 ? 1 : 0;
        }
    }
    cairo_surface_destroy(surf);
    return g;
}

/// 4-connected flood fill from (sx, sy) of the pixels that are not walls
auto flood(const Grid& walls, int sx, int sy) -> Grid {
    Grid in(walls.w, walls.h);
    std::vector<std::pair<int, int>> stack{{sx, sy}};
    while (!stack.empty()) {
        auto [x, y] = stack.back();
        stack.pop_back();
        if (x < 0 || y < 0 || x >= walls.w || y >= walls.h || in.get(x, y) || walls.get(x, y)) {
            continue;
        }
        // Fill the whole horizontal run, then look above and below it
        int x0 = x, x1 = x;
        while (x0 - 1 >= 0 && !walls.get(x0 - 1, y) && !in.get(x0 - 1, y)) {
            x0--;
        }
        while (x1 + 1 < walls.w && !walls.get(x1 + 1, y) && !in.get(x1 + 1, y)) {
            x1++;
        }
        for (int i = x0; i <= x1; ++i) {
            in.at(i, y) = 1;
            if (y > 0 && !in.get(i, y - 1) && !walls.get(i, y - 1)) {
                stack.emplace_back(i, y - 1);
            }
            if (y + 1 < walls.h && !in.get(i, y + 1) && !walls.get(i, y + 1)) {
                stack.emplace_back(i, y + 1);
            }
        }
    }
    return in;
}

/// Grow the region by r pixels into the walls (so that it reaches under the lines)
void dilateIntoWalls(Grid& in, const Grid& walls, int r) {
    for (int step = 0; step < r; ++step) {
        Grid next = in;
        for (int y = 0; y < in.h; ++y) {
            for (int x = 0; x < in.w; ++x) {
                if (!in.get(x, y) && walls.get(x, y) &&
                    (in.get(x - 1, y) || in.get(x + 1, y) || in.get(x, y - 1) || in.get(x, y + 1))) {
                    next.at(x, y) = 1;
                }
            }
        }
        in = std::move(next);
    }
}

/**
 * Trace the edges of the region along the pixel borders. Each edge has the region on the same side, so the outer
 * edge and the edges of the holes turn in opposite directions (as a filled path with holes needs).
 */
auto traceLoops(const Grid& in) -> std::vector<std::vector<Point>> {
    const long W = in.w + 1;
    auto id = [&](int x, int y) { return static_cast<long>(y) * W + x; };
    std::unordered_multimap<long, long> edges;  // from vertex → to vertex
    for (int y = 0; y < in.h; ++y) {
        for (int x = 0; x < in.w; ++x) {
            if (!in.get(x, y)) {
                continue;
            }
            if (!in.get(x, y - 1)) {
                edges.emplace(id(x, y), id(x + 1, y));
            }
            if (!in.get(x + 1, y)) {
                edges.emplace(id(x + 1, y), id(x + 1, y + 1));
            }
            if (!in.get(x, y + 1)) {
                edges.emplace(id(x + 1, y + 1), id(x, y + 1));
            }
            if (!in.get(x - 1, y)) {
                edges.emplace(id(x, y + 1), id(x, y));
            }
        }
    }
    std::vector<std::vector<Point>> loops;
    while (!edges.empty()) {
        auto it = edges.begin();
        const long start = it->first;
        long cur = it->second;
        long prev = start;
        edges.erase(it);
        std::vector<Point> loop{Point(static_cast<double>(start % W), static_cast<double>(start / W))};
        while (cur != start) {
            loop.emplace_back(static_cast<double>(cur % W), static_cast<double>(cur / W));
            auto range = edges.equal_range(cur);
            if (range.first == range.second) {
                break;  // should not happen
            }
            auto pick = range.first;
            if (std::next(range.first) != range.second) {
                // A pixel corner shared by two diagonal pixels: turn right, to keep them apart
                const long dx = cur % W - prev % W, dy = cur / W - prev / W;
                for (auto e = range.first; e != range.second; ++e) {
                    const long ex = e->second % W - cur % W, ey = e->second / W - cur / W;
                    if (dx * ey - dy * ex > 0) {  // right turn in screen coordinates (y down)
                        pick = e;
                    }
                }
            }
            prev = cur;
            cur = pick->second;
            edges.erase(pick);
        }
        if (loop.size() >= 4) {
            loops.push_back(std::move(loop));
        }
    }
    return loops;
}

auto perpendicularDistance(const Point& p, const Point& a, const Point& b) -> double {
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double len = std::hypot(dx, dy);
    if (len < 1e-12) {
        return std::hypot(p.x - a.x, p.y - a.y);
    }
    return std::abs(dy * p.x - dx * p.y + b.x * a.y - b.y * a.x) / len;
}

void douglasPeucker(const std::vector<Point>& pts, size_t a, size_t b, double tol, std::vector<bool>& keep) {
    double best = 0;
    size_t idx = a;
    for (size_t i = a + 1; i < b; ++i) {
        const double d = perpendicularDistance(pts[i], pts[a], pts[b]);
        if (d > best) {
            best = d;
            idx = i;
        }
    }
    if (best > tol) {
        keep[idx] = true;
        douglasPeucker(pts, a, idx, tol, keep);
        douglasPeucker(pts, idx, b, tol, keep);
    }
}

/// Fewer points on a closed loop, keeping its shape within `tol`
auto simplify(const std::vector<Point>& loop, double tol) -> std::vector<Point> {
    if (loop.size() < 8) {
        return loop;
    }
    // Split at the point farthest from the first one, and simplify both halves
    size_t far = 0;
    double best = -1;
    for (size_t i = 1; i < loop.size(); ++i) {
        const double d = std::hypot(loop[i].x - loop[0].x, loop[i].y - loop[0].y);
        if (d > best) {
            best = d;
            far = i;
        }
    }
    std::vector<Point> closed = loop;
    closed.push_back(loop[0]);
    std::vector<bool> keep(closed.size(), false);
    keep[0] = keep[far] = keep.back() = true;
    douglasPeucker(closed, 0, far, tol, keep);
    douglasPeucker(closed, far, closed.size() - 1, tol, keep);
    std::vector<Point> out;
    for (size_t i = 0; i + 1 < closed.size(); ++i) {
        if (keep[i]) {
            out.push_back(closed[i]);
        }
    }
    return out;
}

auto signedArea(const std::vector<Point>& loop) -> double {
    double a = 0;
    for (size_t i = 0; i < loop.size(); ++i) {
        const Point& p = loop[i];
        const Point& q = loop[(i + 1) % loop.size()];
        a += p.x * q.y - q.x * p.y;
    }
    return a / 2;
}

void pathOf(cairo_t* cr, const Region& r) {
    for (const auto& loop: r.loops) {
        cairo_move_to(cr, loop[0].x, loop[0].y);
        for (size_t i = 1; i < loop.size(); ++i) {
            cairo_line_to(cr, loop[i].x, loop[i].y);
        }
        cairo_close_path(cr);
    }
}

/// The same "random" strokes each time the same region is filled (the result does not change when redone)
auto seedOf(const Range& b) -> uint32_t {
    return static_cast<uint32_t>(std::lround(b.minX * 7.31 + b.minY * 13.7 + b.maxX * 3.1 + b.maxY * 5.9)) * 2654435761U;
}

struct Rand {
    std::mt19937 gen;
    explicit Rand(uint32_t seed): gen(seed) {}
    auto operator()(double a, double b) -> double { return std::uniform_real_distribution<double>(a, b)(gen); }
};

/**
 * Back-and-forth strokes covering the box, as when coloring by hand: a zigzag at the given angle (degrees), whose
 * turns are `step` apart and go a little beyond the box, with a small irregularity.
 */
void zigzag(cairo_t* cr, const Range& b, double angleDeg, double step, Rand& rnd) {
    const double a = angleDeg * M_PI / 180;
    const Point u(std::cos(a), std::sin(a));  // direction of the strokes
    const Point n(-u.y, u.x);                 // direction in which the zigzag advances
    const Point c((b.minX + b.maxX) / 2, (b.minY + b.maxY) / 2);
    const double half = std::hypot(b.getWidth(), b.getHeight()) / 2 + step;
    bool forward = true;
    bool first = true;
    for (double t = -half; t <= half; t += step * rnd(0.75, 1.25)) {
        const double reach = half * rnd(1.0, 1.08);
        const double s = forward ? reach : -reach;
        const double wob = rnd(-0.3, 0.3) * step;
        const double x = c.x + n.x * (t + wob) + u.x * s;
        const double y = c.y + n.y * (t + wob) + u.y * s;
        if (first) {
            cairo_move_to(cr, c.x + n.x * t - u.x * s, c.y + n.y * t - u.y * s);
            first = false;
        }
        cairo_line_to(cr, x, y);
        forward = !forward;
    }
}

/// Lines across the box at an angle, each slightly wavy, of uneven spacing, width and strength
void handLines(cairo_t* cr, const Range& b, double angleDeg, double sp, double width, Rgba color, Rand& rnd) {
    const Point c((b.minX + b.maxX) / 2, (b.minY + b.maxY) / 2);
    const double half = std::hypot(b.getWidth(), b.getHeight()) / 2 + sp;
    for (double t = -half; t <= half; t += sp * rnd(0.85, 1.15)) {
        const double a = (angleDeg + rnd(-3, 3)) * M_PI / 180;
        const Point u(std::cos(a), std::sin(a));
        const Point n(-u.y, u.x);
        const double phase = rnd(0, 2 * M_PI);
        const double amp = sp * rnd(0.04, 0.12);
        const double wave = rnd(25, 60);
        // From edge to edge of the region (the region cuts them), each a little longer or shorter
        const double start = -half * rnd(1.02, 1.12), end = half * rnd(1.02, 1.12);
        bool first = true;
        for (double s = start; s <= end; s += 3) {
            const double off = t + amp * std::sin(phase + s / wave);
            const double x = c.x + n.x * off + u.x * s;
            const double y = c.y + n.y * off + u.y * s;
            if (first) {
                cairo_move_to(cr, x, y);
                first = false;
            } else {
                cairo_line_to(cr, x, y);
            }
        }
        cairo_set_line_width(cr, width * rnd(0.75, 1.5));
        cairo_set_source_rgba(cr, color.r, color.g, color.b, color.a * rnd(0.55, 1.0));
        cairo_stroke(cr);
    }
}

/// Streaks of the paper's grain where a crayon skips: short gaps along the direction of the strokes
void grainStreaks(cairo_t* cr, const Range& b, double density, double length, double angleDeg, Rand& rnd) {
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_DEST_OUT);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    const int count = static_cast<int>(b.getWidth() * b.getHeight() * density);
    for (int i = 0; i < count; ++i) {
        const double a = (angleDeg + rnd(-8, 8)) * M_PI / 180;
        const double l = length * rnd(0.4, 1.2);
        const double x = rnd(b.minX, b.maxX), y = rnd(b.minY, b.maxY);
        cairo_move_to(cr, x, y);
        cairo_line_to(cr, x + l * std::cos(a), y + l * std::sin(a));
        cairo_set_line_width(cr, rnd(0.3, 0.9));
        cairo_set_source_rgba(cr, 0, 0, 0, rnd(0.35, 0.9));
        cairo_stroke(cr);
    }
    cairo_restore(cr);
}

/// The grain of the paper: tiny gaps where the pencil or the crayon did not touch
void grain(cairo_t* cr, const Range& b, double density, double size, Rand& rnd) {
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_DEST_OUT);
    const int count = static_cast<int>(b.getWidth() * b.getHeight() * density);
    for (int i = 0; i < count; ++i) {
        const double x = rnd(b.minX, b.maxX);
        const double y = rnd(b.minY, b.maxY);
        const double r = size * rnd(0.3, 1.0);
        cairo_new_sub_path(cr);
        cairo_arc(cr, x, y, r, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 0, 0, 0, rnd(0.25, 0.8));
        cairo_fill(cr);
    }
    cairo_restore(cr);
}

void drawHandMade(cairo_t* cr, const FillStyle& st, const Region& region, Rgba color) {
    const Range& b = region.bounds;
    Rand rnd(seedOf(b));
    const double sp = std::max(st.spacing, 1.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    switch (st.pattern) {
        case Pattern::HandHatch:
            handLines(cr, b, -50, sp, st.lineWidth, color, rnd);
            break;
        case Pattern::HandCrossHatch:
            handLines(cr, b, -50, sp, st.lineWidth, color, rnd);
            handLines(cr, b, 40, sp * 1.1, st.lineWidth, color, rnd);
            break;
        case Pattern::ColoredPencil:
            // Two layers of back-and-forth strokes at slightly different angles, then the paper grain
            for (int pass = 0; pass < 2; ++pass) {
                zigzag(cr, b, -35 + pass * 12 + rnd(-3, 3), sp * 0.32, rnd);
                cairo_set_line_width(cr, std::max(st.lineWidth * 1.4, 0.8));
                cairo_set_source_rgba(cr, color.r, color.g, color.b, color.a * (pass ? 0.3 : 0.45));
                cairo_stroke(cr);
            }
            grain(cr, b, 0.5, 0.45, rnd);
            break;
        case Pattern::Crayon: {
            // Wide waxy strokes in one direction, with the streaks where the crayon skips over the paper
            const double angle = -25 + rnd(-4, 4);
            for (int pass = 0; pass < 3; ++pass) {
                zigzag(cr, b, angle + rnd(-5, 5), sp * 0.4, rnd);
                cairo_set_line_width(cr, std::max(st.lineWidth * 3.5, 2.4));
                cairo_set_source_rgba(cr, color.r, color.g, color.b, color.a * 0.45);
                cairo_stroke(cr);
            }
            grainStreaks(cr, b, 0.35, std::max(sp, 4.0), angle, rnd);
            grain(cr, b, 0.25, 0.4, rnd);
            break;
        }
        case Pattern::Marker: {
            // Wide strokes: where two of them overlap, the ink is darker, as with a real marker
            const double w = std::max(sp * 1.1, 4.0);
            const Point c((b.minX + b.maxX) / 2, (b.minY + b.maxY) / 2);
            const double a = (-20 + rnd(-3, 3)) * M_PI / 180;
            const Point u(std::cos(a), std::sin(a));
            const Point n(-u.y, u.x);
            const double half = std::hypot(b.getWidth(), b.getHeight()) / 2 + w;
            cairo_set_line_width(cr, w);
            for (double t = -half; t <= half; t += w * rnd(0.62, 0.78)) {
                const double s0 = -half * rnd(1.0, 1.08), s1 = half * rnd(1.0, 1.08);
                const double tilt = rnd(-0.008, 0.008) * half;
                cairo_move_to(cr, c.x + n.x * t + u.x * s0, c.y + n.y * t + u.y * s0);
                cairo_line_to(cr, c.x + n.x * (t + tilt) + u.x * s1, c.y + n.y * (t + tilt) + u.y * s1);
                cairo_set_source_rgba(cr, color.r, color.g, color.b, color.a * 0.42);
                cairo_stroke(cr);
            }
            break;
        }
        case Pattern::Watercolor: {
            // An uneven wash: a light base, soft blotches, and darker edges where the pigment gathers
            cairo_set_source_rgba(cr, color.r, color.g, color.b, color.a * 0.22);
            cairo_paint(cr);
            const double side = std::max(b.getWidth(), b.getHeight());
            for (int i = 0; i < 28; ++i) {
                const double x = rnd(b.minX, b.maxX), y = rnd(b.minY, b.maxY);
                const double r = side * rnd(0.08, 0.3);
                cairo_pattern_t* p = cairo_pattern_create_radial(x, y, 0, x, y, r);
                const double alpha = color.a * rnd(0.04, 0.14);
                cairo_pattern_add_color_stop_rgba(p, 0, color.r, color.g, color.b, alpha);
                cairo_pattern_add_color_stop_rgba(p, 1, color.r, color.g, color.b, 0);
                cairo_set_source(cr, p);
                cairo_arc(cr, x, y, r, 0, 2 * M_PI);
                cairo_fill(cr);
                cairo_pattern_destroy(p);
            }
            for (double w: {9.0, 5.0, 2.5}) {
                pathOf(cr, region);
                cairo_set_line_width(cr, w);
                cairo_set_source_rgba(cr, color.r, color.g, color.b, color.a * 0.12);
                cairo_stroke(cr);
            }
            break;
        }
        case Pattern::Stipple: {
            const double step = sp * 0.7;
            const double r0 = std::max(st.lineWidth * 1.1, 0.5);
            for (double y = b.minY; y <= b.maxY + step; y += step) {
                for (double x = b.minX; x <= b.maxX + step; x += step) {
                    if (rnd(0, 1) < 0.12) {
                        continue;
                    }
                    cairo_new_sub_path(cr);
                    cairo_arc(cr, x + rnd(-0.4, 0.4) * step, y + rnd(-0.4, 0.4) * step, r0 * rnd(0.6, 1.5), 0,
                              2 * M_PI);
                }
            }
            cairo_set_source_rgba(cr, color.r, color.g, color.b, color.a * 0.85);
            cairo_fill(cr);
            break;
        }
        default:
            break;
    }
}

void drawPattern(cairo_t* cr, const FillStyle& st, const Range& b) {
    const double sp = std::max(st.spacing, 1.0);
    cairo_set_line_width(cr, st.lineWidth);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
    const double w = b.getWidth(), h = b.getHeight();
    auto diagonal = [&](bool up) {
        // Lines at 45°, `sp` apart (measured perpendicularly)
        const double step = sp * std::sqrt(2.0);
        for (double c = -h; c <= w + h; c += step) {
            if (up) {
                cairo_move_to(cr, b.minX + c, b.maxY);
                cairo_line_to(cr, b.minX + c + h, b.minY);
            } else {
                cairo_move_to(cr, b.minX + c, b.minY);
                cairo_line_to(cr, b.minX + c + h, b.maxY);
            }
        }
    };
    auto horizontal = [&] {
        for (double y = std::floor(b.minY / sp) * sp; y <= b.maxY; y += sp) {
            cairo_move_to(cr, b.minX, y);
            cairo_line_to(cr, b.maxX, y);
        }
    };
    auto vertical = [&] {
        for (double x = std::floor(b.minX / sp) * sp; x <= b.maxX; x += sp) {
            cairo_move_to(cr, x, b.minY);
            cairo_line_to(cr, x, b.maxY);
        }
    };
    switch (st.pattern) {
        case Pattern::Solid:
            return;
        case Pattern::DiagonalUp:
            diagonal(true);
            break;
        case Pattern::DiagonalDown:
            diagonal(false);
            break;
        case Pattern::CrossHatch:
            diagonal(true);
            diagonal(false);
            break;
        case Pattern::Horizontal:
            horizontal();
            break;
        case Pattern::Vertical:
            vertical();
            break;
        case Pattern::Grid:
            horizontal();
            vertical();
            break;
        default:
            return;
        case Pattern::Dots: {
            // Staggered rows, as in a printed dot screen
            const double r = std::max({st.lineWidth * 1.3, sp * 0.13, 0.5});
            int row = 0;
            for (double y = std::floor(b.minY / sp) * sp; y <= b.maxY + sp; y += sp, ++row) {
                const double off = (row % 2) * sp / 2;
                for (double x = std::floor(b.minX / sp) * sp + off; x <= b.maxX + sp; x += sp) {
                    cairo_new_sub_path(cr);
                    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
                }
            }
            cairo_fill(cr);
            return;
        }
    }
    cairo_stroke(cr);
}

auto crc32(const std::string& data, size_t from, size_t len) -> uint32_t {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t n = 0; n < 256; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1) ? 0xedb88320U ^ (c >> 1) : c >> 1;
            }
            table[n] = c;
        }
        ready = true;
    }
    uint32_t c = 0xffffffffU;
    for (size_t i = from; i < from + len; ++i) {
        c = table[(c ^ static_cast<unsigned char>(data[i])) & 0xff] ^ (c >> 8);
    }
    return c ^ 0xffffffffU;
}

/// A PNG file with a text chunk keyword = value right after the header chunk
auto withTextChunk(const std::string& png, const char* keyword, const char* value) -> std::string {
    constexpr size_t HEADER_END = 8 + 4 + 4 + 13 + 4;  // signature + IHDR chunk
    if (png.size() < HEADER_END) {
        return png;
    }
    std::string chunk = "tEXt";
    chunk += keyword;
    chunk += '\0';
    chunk += value;
    const uint32_t len = static_cast<uint32_t>(chunk.size() - 4);
    const uint32_t crc = crc32(chunk, 0, chunk.size());
    std::string out = png.substr(0, HEADER_END);
    for (int shift = 24; shift >= 0; shift -= 8) {
        out += static_cast<char>((len >> shift) & 0xff);
    }
    out += chunk;
    for (int shift = 24; shift >= 0; shift -= 8) {
        out += static_cast<char>((crc >> shift) & 0xff);
    }
    out += png.substr(HEADER_END);
    return out;
}

}  // namespace

auto patternName(Pattern p) -> const char* {
    switch (p) {
        case Pattern::Solid:
            return _("Solid");
        case Pattern::DiagonalUp:
            return _("Diagonal lines ╱");
        case Pattern::DiagonalDown:
            return _("Diagonal lines ╲");
        case Pattern::CrossHatch:
            return _("Cross-hatching ╳");
        case Pattern::Horizontal:
            return _("Horizontal lines");
        case Pattern::Vertical:
            return _("Vertical lines");
        case Pattern::Grid:
            return _("Grid");
        case Pattern::Dots:
            return _("Dots");
        case Pattern::HandHatch:
            return _("Hatching by hand");
        case Pattern::HandCrossHatch:
            return _("Cross-hatching by hand");
        case Pattern::ColoredPencil:
            return _("Colored pencil");
        case Pattern::Crayon:
            return _("Crayon / chalk");
        case Pattern::Marker:
            return _("Marker");
        case Pattern::Watercolor:
            return _("Watercolor");
        case Pattern::Stipple:
            return _("Dots by hand");
    }
    return "";
}

auto isHandMade(Pattern p) -> bool { return static_cast<int>(p) >= static_cast<int>(Pattern::HandHatch); }

auto isBucketFill(const Stroke& s) -> bool { return s.getFill() >= 0 && s.getWidth() <= FILL_OUTLINE_WIDTH + 1e-6; }

auto findRegion(const std::vector<const Stroke*>& walls, double pageWidth, double pageHeight, const Point& seed,
                double gap, RegionError& error) -> std::optional<Region> {
    error = RegionError::None;
    // About 2 pixels per point, but not more than 6 million pixels
    const double k = std::min(2.0, std::sqrt(6e6 / std::max(1.0, pageWidth * pageHeight)));
    const int w = static_cast<int>(std::ceil(pageWidth * k));
    const int h = static_cast<int>(std::ceil(pageHeight * k));
    const int sx = static_cast<int>(seed.x * k);
    const int sy = static_cast<int>(seed.y * k);
    if (sx < 0 || sy < 0 || sx >= w || sy >= h) {
        error = RegionError::TooSmall;
        return std::nullopt;
    }
    const Grid wallGrid = drawWalls(walls, w, h, k, gap);
    if (wallGrid.get(sx, sy)) {
        error = RegionError::OnLine;
        return std::nullopt;
    }
    Grid in = flood(wallGrid, sx, sy);
    // Back under the lines: the gap plus a pixel, never through a whole wall
    dilateIntoWalls(in, wallGrid, static_cast<int>(std::ceil(gap * k)) + 1);

    auto loops = traceLoops(in);
    if (loops.empty()) {
        error = RegionError::TooSmall;
        return std::nullopt;
    }
    // The outer edge is the largest one
    std::sort(loops.begin(), loops.end(), [](const auto& a, const auto& b) {
        return std::abs(signedArea(a)) > std::abs(signedArea(b));
    });
    if (std::abs(signedArea(loops[0])) < 9) {
        error = RegionError::TooSmall;
        return std::nullopt;
    }
    Region r;
    for (auto& loop: loops) {
        if (std::abs(signedArea(loop)) < 2) {
            continue;  // a stray pixel
        }
        auto s = simplify(loop, 0.6);
        for (auto& p: s) {
            p.x /= k;
            p.y /= k;
            r.bounds.addPoint(p.x, p.y);
        }
        r.loops.push_back(std::move(s));
    }
    return r;
}

auto makeFill(const Region& region, const FillStyle& st) -> ElementPtr {
    if (st.pattern == Pattern::Solid) {
        // One filled stroke: the outer edge, then each hole reached by a bridge that goes and comes back (it has no
        // area). The holes turn the other way, so they stay empty.
        auto s = std::make_unique<Stroke>();
        s->setColor(st.color);
        s->setWidth(FILL_OUTLINE_WIDTH);
        if (st.mix) {
            s->setToolType(StrokeTool::HIGHLIGHTER);  // blended like the highlighter: colors mix like paint
        }
        s->setFill(std::clamp(static_cast<int>(st.opacity * 255), 1, 255));
        const auto& outer = region.loops[0];
        for (const auto& p: outer) {
            s->addPoint(p);
        }
        s->addPoint(outer[0]);
        for (size_t i = 1; i < region.loops.size(); ++i) {
            const auto& hole = region.loops[i];
            for (const auto& p: hole) {
                s->addPoint(p);
            }
            s->addPoint(hole[0]);
            s->addPoint(outer[0]);
        }
        return s;
    }

    // A pattern: a picture of the region (transparent outside), sharp enough to be enlarged
    const Range& b = region.bounds;
    const double side = std::max(b.getWidth(), b.getHeight());
    const double k = std::clamp(2400.0 / std::max(side, 1.0), 1.0, 4.0);
    const int pw = std::max(1, static_cast<int>(std::ceil(b.getWidth() * k)));
    const int ph = std::max(1, static_cast<int>(std::ceil(b.getHeight() * k)));
    cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pw, ph);
    cairo_t* cr = cairo_create(surf);
    cairo_scale(cr, k, k);
    cairo_translate(cr, -b.minX, -b.minY);
    pathOf(cr, region);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_clip(cr);
    const double strength = std::min(1.0, 0.25 + st.opacity);
    if (isHandMade(st.pattern)) {
        const auto rgb = Util::argb_to_GdkRGBA(st.color);
        drawHandMade(cr, st, region, Rgba{rgb.red, rgb.green, rgb.blue, strength});
    } else {
        if (st.tint) {
            Util::cairo_set_source_rgbi(cr, st.color, st.opacity * 0.35);
            cairo_paint(cr);
        }
        Util::cairo_set_source_rgbi(cr, st.color, strength);
        drawPattern(cr, st, b);
    }
    cairo_destroy(cr);

    std::string png;
    cairo_surface_write_to_png_stream(
            surf,
            [](void* closure, const unsigned char* d, unsigned int len) -> cairo_status_t {
                static_cast<std::string*>(closure)->append(reinterpret_cast<const char*>(d), len);
                return CAIRO_STATUS_SUCCESS;
            },
            &png);
    cairo_surface_destroy(surf);
    if (st.mix) {
        png = withTextChunk(png, Image::BLEND_KEYWORD, Image::BLEND_HIGHLIGHTER);
    }

    auto img = std::make_unique<Image>();
    img->setImage(std::move(png));
    img->renderBuffer();
    auto natural = img->getNaturalSize();
    img->setTransformation({b.getWidth() / std::max(natural.width, 1.0), 0, 0,
                            b.getHeight() / std::max(natural.height, 1.0), {b.minX, b.minY}});
    return img;
}

// ------------------------------------------------------------------------------------------------ Settings

namespace {
constexpr auto GROUP = "Fill";
}

auto FillStyle::defaultFile() -> fs::path { return Util::getConfigFile("aula-relleno.ini"); }

void FillStyle::load(const fs::path& file) {
    GKeyFile* kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, char_cast(file.u8string().c_str()), G_KEY_FILE_NONE, nullptr)) {
        GError* err = nullptr;
        auto readD = [&](const char* key, double def) {
            double v = g_key_file_get_double(kf, GROUP, key, &err);
            if (err) {
                g_clear_error(&err);
                return def;
            }
            return v;
        };
        pattern = static_cast<Pattern>(std::clamp(static_cast<int>(readD("pattern", 0)), 0, PATTERN_COUNT - 1));
        color = Color(static_cast<uint32_t>(readD("color", static_cast<double>(uint32_t(color)))));
        opacity = std::clamp(readD("opacity", opacity), 0.05, 1.0);
        spacing = std::clamp(readD("spacing", spacing), 1.5, 40.0);
        lineWidth = std::clamp(readD("lineWidth", lineWidth), 0.2, 4.0);
        gapPx = std::clamp(readD("gapPx", gapPx), 0.0, 20.0);
        tint = readD("tint", tint ? 1 : 0) != 0;
        mix = readD("mix", mix ? 1 : 0) != 0;
    }
    g_key_file_free(kf);
}

void FillStyle::save(const fs::path& file) const {
    GKeyFile* kf = g_key_file_new();
    g_key_file_set_double(kf, GROUP, "pattern", static_cast<int>(pattern));
    g_key_file_set_double(kf, GROUP, "color", static_cast<double>(uint32_t(color)));
    g_key_file_set_double(kf, GROUP, "opacity", opacity);
    g_key_file_set_double(kf, GROUP, "spacing", spacing);
    g_key_file_set_double(kf, GROUP, "lineWidth", lineWidth);
    g_key_file_set_double(kf, GROUP, "gapPx", gapPx);
    g_key_file_set_double(kf, GROUP, "tint", tint ? 1 : 0);
    g_key_file_set_double(kf, GROUP, "mix", mix ? 1 : 0);
    g_key_file_save_to_file(kf, char_cast(file.u8string().c_str()), nullptr);
    g_key_file_free(kf);
}

}  // namespace xoj::aula::fill
