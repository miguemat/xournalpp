#include "EndpointSnapping.h"

#include <algorithm>  // for clamp, sort, any_of
#include <cmath>      // for hypot
#include <limits>     // for numeric_limits

#include <glib.h>  // for GKeyFile

#include "model/Element.h"  // for ELEMENT_STROKE
#include "model/Layer.h"    // for Layer
#include "model/Stroke.h"   // for Stroke
#include "util/PathUtil.h"     // for getConfigFile
#include "util/StringUtils.h"  // for char_cast
#include "util/i18n.h"         // for _

namespace xoj::snapping {

namespace {
constexpr auto GROUP = "EndpointSnapping";

auto readBool(GKeyFile* kf, const char* key, bool def) -> bool {
    GError* err = nullptr;
    bool value = g_key_file_get_boolean(kf, GROUP, key, &err);
    if (err) {
        g_error_free(err);
        return def;
    }
    return value;
}

auto readDouble(GKeyFile* kf, const char* key, double def) -> double {
    GError* err = nullptr;
    double value = g_key_file_get_double(kf, GROUP, key, &err);
    if (err) {
        g_error_free(err);
        return def;
    }
    return value;
}

auto sub(const Point& a, const Point& b) -> Point { return Point(a.x - b.x, a.y - b.y); }
auto add(const Point& a, const Point& b) -> Point { return Point(a.x + b.x, a.y + b.y); }
auto mul(const Point& a, double f) -> Point { return Point(a.x * f, a.y * f); }
auto dot(const Point& a, const Point& b) -> double { return a.x * b.x + a.y * b.y; }
auto cross(const Point& a, const Point& b) -> double { return a.x * b.y - a.y * b.x; }
auto norm(const Point& a) -> double { return std::hypot(a.x, a.y); }
auto distance(const Point& a, const Point& b) -> double { return std::hypot(a.x - b.x, a.y - b.y); }
auto unit(const Point& a) -> Point {
    const double n = norm(a);
    return n > 1e-9 ? Point(a.x / n, a.y / n) : Point(0, 0);
}
auto plain(const Point& a) -> Point { return Point(a.x, a.y); }  // drop the pressure

/// Nearest point to p on the segment [a, b]
auto nearestOnSegment(const Point& a, const Point& b, const Point& p) -> Point {
    const Point d = sub(b, a);
    const double len2 = dot(d, d);
    if (len2 <= 0) {
        return plain(a);
    }
    const double t = std::clamp(dot(sub(p, a), d) / len2, 0.0, 1.0);
    return add(plain(a), mul(d, t));
}

/// Whether p may be within radius of the stroke (cheap bounding box test)
auto isNear(const Stroke& s, const Point& p, double radius) -> bool {
    const auto& box = s.getBoundingBox();
    return p.x >= box.x - radius && p.x <= box.x + box.width + radius && p.y >= box.y - radius &&
           p.y <= box.y + box.height + radius;
}

/// A polyline, with the helpers needed to find its notable points
struct Polyline {
    const std::vector<Point>& pts;
    size_t n;  ///< number of distinct points (the repeated last point of a closed stroke is left out)
    bool closed;
    bool curve;
    double minX, minY, maxX, maxY;

    explicit Polyline(const std::vector<Point>& points): pts(points), n(points.size()) {
        minX = maxX = pts[0].x;
        minY = maxY = pts[0].y;
        for (const auto& q: pts) {
            minX = std::min(minX, q.x);
            maxX = std::max(maxX, q.x);
            minY = std::min(minY, q.y);
            maxY = std::max(maxY, q.y);
        }
        const double diag = std::hypot(maxX - minX, maxY - minY);
        closed = n >= 4 && distance(pts.front(), pts.back()) <= std::max(1.0, 0.08 * diag);
        if (closed && distance(pts.front(), pts.back()) < 1e-6) {
            n--;
        }
        curve = points.size() > MAX_SHAPE_POINTS;
    }

    auto at(long i) const -> const Point& {
        if (closed) {
            const long m = static_cast<long>(n);
            return pts[static_cast<size_t>(((i % m) + m) % m)];
        }
        return pts[static_cast<size_t>(std::clamp(i, 0L, static_cast<long>(n) - 1))];
    }

    /// Unit direction at point i (smoothed over a few points, since hand-drawn curves are noisy)
    auto tangentAt(long i) const -> Point {
        const long k = curve ? 2 : 1;
        return unit(sub(at(i + k), at(i - k)));
    }

    auto segmentCount() const -> size_t { return closed ? n : n - 1; }
    auto center() const -> Point { return Point((minX + maxX) / 2, (minY + maxY) / 2); }
};

void addPointCandidates(const Polyline& line, const SnapQuery& q, std::vector<SnapPoint>& out) {
    const bool tangents = q.tangents && q.from && line.curve;
    if (!line.curve) {
        // A shape made of straight segments: corners, midpoints, center
        for (size_t i = 0; i < line.n; ++i) {
            SnapPoint sp{plain(line.pts[i]), SnapKind::Endpoint};
            if (line.n == 2) {
                sp.dir = unit(sub(line.pts[1], line.pts[0]));
            }
            out.push_back(sp);
        }
        if (q.midpointsAndCenters) {
            for (size_t i = 0; i < line.segmentCount(); ++i) {
                const Point& a = line.at(static_cast<long>(i));
                const Point& b = line.at(static_cast<long>(i) + 1);
                if (distance(a, b) > 1e-6) {
                    out.push_back({mul(add(a, b), 0.5), SnapKind::Midpoint, unit(sub(b, a))});
                }
            }
            if (line.closed && line.n >= 3) {
                out.push_back({line.center(), SnapKind::Center});
            }
        }
    } else {
        // A curve: its ends (or its center if it is closed) and the points of tangency
        if (line.closed) {
            if (q.midpointsAndCenters) {
                out.push_back({line.center(), SnapKind::Center});
            }
        } else {
            out.push_back({plain(line.pts.front()), SnapKind::Endpoint, line.tangentAt(0), true});
            out.push_back({plain(line.pts[line.n - 1]), SnapKind::Endpoint, line.tangentAt(static_cast<long>(line.n) - 1),
                           true});
        }
    }

    if (tangents) {
        const Point& s = q.from->p;
        auto f = [&](long i) { return cross(sub(line.at(i), s), line.tangentAt(i)); };
        double fi = f(0);
        for (size_t i = 0; i < line.segmentCount(); ++i) {
            const long j = static_cast<long>(i) + 1;
            const double fj = f(j);
            if (fi == 0 || fi * fj < 0) {
                const Point& a = line.at(static_cast<long>(i));
                const Point& b = line.at(j);
                const double t = fi == 0 ? 0 : fi / (fi - fj);
                const Point tp = add(plain(a), mul(sub(b, a), t));
                // A line that starts on the curve itself has a trivial "tangent point" at its start
                if (distance(tp, s) > 1.5 * q.radius) {
                    out.push_back({tp, SnapKind::Tangent, line.tangentAt(static_cast<long>(i)), true});
                }
            }
            fi = fj;
        }
    }
}

/// The nearest point on the stroke, if within the radius
auto nearestOnLine(const Polyline& line, const Point& p, double radius) -> std::optional<SnapPoint> {
    std::optional<SnapPoint> best;
    double bestDist = radius;
    for (size_t i = 0; i < line.segmentCount(); ++i) {
        const Point& a = line.at(static_cast<long>(i));
        const Point& b = line.at(static_cast<long>(i) + 1);
        const Point q = nearestOnSegment(a, b, p);
        const double d = distance(q, p);
        if (d <= bestDist) {
            bestDist = d;
            best = SnapPoint{q, SnapKind::OnLine, line.curve ? line.tangentAt(static_cast<long>(i)) : unit(sub(b, a)),
                             line.curve};
        }
    }
    return best;
}

/// Tangent, extension or perpendicular through the start point, if p is near one of them
auto guideLine(const SnapQuery& q) -> std::optional<SnapPoint> {
    if (!q.tangents || !q.from || norm(q.from->dir) < 0.5) {
        return std::nullopt;
    }
    const Point& s = q.from->p;
    const Point v = sub(q.p, s);
    if (norm(v) < 3 * q.radius) {
        return std::nullopt;  // too close to the start to know the direction
    }
    const Point d = q.from->dir;
    const Point nrm(-d.y, d.x);

    std::optional<SnapPoint> best;
    double bestDist = q.radius;
    auto tryDir = [&](const Point& dir, SnapKind kind) {
        const Point proj = add(s, mul(dir, dot(v, dir)));
        const double dist = distance(proj, q.p);
        if (dist <= bestDist) {
            bestDist = dist;
            best = SnapPoint{proj, kind, dir, false};
        }
    };
    // Along a straight segment from its middle, the line would just cover the segment: no guide
    if (q.from->onCurve || q.from->kind == SnapKind::Endpoint) {
        tryDir(d, q.from->onCurve ? SnapKind::TangentLine : SnapKind::Extension);
    }
    tryDir(nrm, SnapKind::Perpendicular);
    return best;
}
}  // namespace

auto EndpointSnapSettings::defaultFile() -> fs::path { return Util::getConfigFile("endpoint-snapping.ini"); }

void EndpointSnapSettings::load(const fs::path& file) {
    GKeyFile* kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, char_cast(file.u8string().c_str()), G_KEY_FILE_NONE, nullptr)) {
        enabled = readBool(kf, "enabled", enabled);
        snapToLines = readBool(kf, "snapToLines", snapToLines);
        midpointsAndCenters = readBool(kf, "midpointsAndCenters", midpointsAndCenters);
        tangents = readBool(kf, "tangents", tangents);
        showMarkers = readBool(kf, "showMarkers", showMarkers);
        recognizedLines = readBool(kf, "recognizedLines", recognizedLines);
        radiusPx = std::clamp(readDouble(kf, "radiusPx", radiusPx), MIN_RADIUS, MAX_RADIUS);
    }
    g_key_file_free(kf);
}

void EndpointSnapSettings::save(const fs::path& file) const {
    GKeyFile* kf = g_key_file_new();
    g_key_file_set_boolean(kf, GROUP, "enabled", enabled);
    g_key_file_set_boolean(kf, GROUP, "snapToLines", snapToLines);
    g_key_file_set_boolean(kf, GROUP, "midpointsAndCenters", midpointsAndCenters);
    g_key_file_set_boolean(kf, GROUP, "tangents", tangents);
    g_key_file_set_boolean(kf, GROUP, "showMarkers", showMarkers);
    g_key_file_set_boolean(kf, GROUP, "recognizedLines", recognizedLines);
    g_key_file_set_double(kf, GROUP, "radiusPx", radiusPx);
    GError* err = nullptr;
    if (!g_key_file_save_to_file(kf, char_cast(file.u8string().c_str()), &err)) {
        g_warning("Could not save the endpoint snapping settings: %s", err->message);
        g_error_free(err);
    }
    g_key_file_free(kf);
}

auto EndpointSnapSettings::instance() -> EndpointSnapSettings& {
    static EndpointSnapSettings settings = [] {
        EndpointSnapSettings s;
        s.load(defaultFile());
        return s;
    }();
    return settings;
}

void EndpointSnapSettings::saveInstance() { instance().save(defaultFile()); }

auto snapKindName(SnapKind kind) -> const char* {
    switch (kind) {
        case SnapKind::Endpoint:
            return _("End");
        case SnapKind::Midpoint:
            return _("Midpoint");
        case SnapKind::Center:
            return _("Center");
        case SnapKind::Tangent:
            return _("Tangent");
        case SnapKind::TangentLine:
            return _("Tangent");
        case SnapKind::Extension:
            return _("Extension");
        case SnapKind::Perpendicular:
            return _("Perpendicular");
        case SnapKind::OnLine:
            return _("On the line");
    }
    return "";
}

auto findSnap(const std::vector<const Stroke*>& strokes, const SnapQuery& q) -> SnapResult {
    SnapResult result;
    const double lookRadius = std::max(q.radius, q.showRadius);

    std::vector<SnapPoint> candidates;
    std::optional<SnapPoint> onLine;
    double onLineDist = q.radius;

    for (const Stroke* stroke: strokes) {
        const auto& pts = stroke->getPointVector();
        if (pts.size() < 2 || !isNear(*stroke, q.p, lookRadius)) {
            continue;
        }
        const Polyline line(pts);
        addPointCandidates(line, q, candidates);
        if (q.snapToLines) {
            if (auto nl = nearestOnLine(line, q.p, onLineDist)) {
                onLineDist = distance(nl->p, q.p);
                onLine = nl;
            }
        }
    }

    // Notable points: the nearest wins, ends and corners have a small advantage
    double bestScore = std::numeric_limits<double>::max();
    for (const auto& c: candidates) {
        const double d = distance(c.p, q.p);
        if (d > q.radius) {
            continue;
        }
        const double score = c.kind == SnapKind::Endpoint ? 0.8 * d : d;
        if (score < bestScore) {
            bestScore = score;
            result.snap = c;
        }
    }
    if (!result.snap) {
        result.snap = guideLine(q);
    }
    if (!result.snap) {
        result.snap = onLine;
    }

    if (q.showRadius > 0) {
        std::sort(candidates.begin(), candidates.end(), [&](const SnapPoint& a, const SnapPoint& b) {
            return distance(a.p, q.p) < distance(b.p, q.p);
        });
        for (const auto& c: candidates) {
            if (result.nearby.size() >= q.maxShown || distance(c.p, q.p) > q.showRadius) {
                break;
            }
            const bool duplicate = std::any_of(result.nearby.begin(), result.nearby.end(), [&](const SnapPoint& o) {
                return distance(o.p, c.p) < 0.5;
            });
            if (!duplicate) {
                result.nearby.push_back(c);
            }
        }
    }
    return result;
}

auto findSnap(const Layer& layer, const SnapQuery& q) -> SnapResult {
    std::vector<const Stroke*> strokes;
    for (const auto* e: layer.getElementsView()) {
        if (e->getType() == ELEMENT_STROKE) {
            strokes.push_back(static_cast<const Stroke*>(e));
        }
    }
    return findSnap(strokes, q);
}

auto findSnapPoint(const std::vector<const Stroke*>& strokes, const Point& p, double radius, bool snapToLines)
        -> std::optional<Point> {
    SnapQuery q;
    q.p = p;
    q.radius = radius;
    q.snapToLines = snapToLines;
    q.midpointsAndCenters = false;
    q.tangents = false;
    auto r = findSnap(strokes, q);
    if (r.snap) {
        return r.snap->p;
    }
    return std::nullopt;
}

}  // namespace xoj::snapping
