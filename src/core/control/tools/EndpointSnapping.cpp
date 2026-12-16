#include "EndpointSnapping.h"

#include <algorithm>  // for clamp
#include <cmath>      // for hypot

#include <glib.h>  // for GKeyFile

#include "model/Element.h"  // for ELEMENT_STROKE
#include "model/Layer.h"    // for Layer
#include "model/Stroke.h"   // for Stroke
#include "util/PathUtil.h"     // for getConfigFile
#include "util/StringUtils.h"  // for char_cast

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

/// Nearest point to p on the segment [a, b]
auto nearestOnSegment(const Point& a, const Point& b, const Point& p) -> Point {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double len2 = dx * dx + dy * dy;
    if (len2 <= 0) {
        return a;
    }
    const double t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.0, 1.0);
    return Point(a.x + t * dx, a.y + t * dy);
}

auto distance(const Point& a, const Point& b) -> double { return std::hypot(a.x - b.x, a.y - b.y); }

/// Whether p may be within radius of the stroke (cheap bounding box test)
auto isNear(const Stroke& s, const Point& p, double radius) -> bool {
    const auto& box = s.getBoundingBox();
    return p.x >= box.x - radius && p.x <= box.x + box.width + radius && p.y >= box.y - radius &&
           p.y <= box.y + box.height + radius;
}
}  // namespace

auto EndpointSnapSettings::defaultFile() -> fs::path { return Util::getConfigFile("endpoint-snapping.ini"); }

void EndpointSnapSettings::load(const fs::path& file) {
    GKeyFile* kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, char_cast(file.u8string().c_str()), G_KEY_FILE_NONE, nullptr)) {
        enabled = readBool(kf, "enabled", enabled);
        snapToLines = readBool(kf, "snapToLines", snapToLines);
        radiusPx = std::clamp(readDouble(kf, "radiusPx", radiusPx), MIN_RADIUS, MAX_RADIUS);
    }
    g_key_file_free(kf);
}

void EndpointSnapSettings::save(const fs::path& file) const {
    GKeyFile* kf = g_key_file_new();
    g_key_file_set_boolean(kf, GROUP, "enabled", enabled);
    g_key_file_set_boolean(kf, GROUP, "snapToLines", snapToLines);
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

auto findSnapPoint(const std::vector<const Stroke*>& strokes, const Point& p, double radius, bool snapToLines)
        -> std::optional<Point> {
    std::optional<Point> bestCorner;
    double bestCornerDist = radius;
    std::optional<Point> bestLine;
    double bestLineDist = radius;

    for (const Stroke* s: strokes) {
        const auto& pts = s->getPointVector();
        if (pts.empty() || !isNear(*s, p, radius)) {
            continue;
        }
        auto tryCorner = [&](const Point& c) {
            const double d = distance(c, p);
            if (d <= bestCornerDist) {
                bestCornerDist = d;
                bestCorner = Point(c.x, c.y);
            }
        };
        if (pts.size() <= MAX_SHAPE_POINTS) {
            for (const auto& c: pts) {
                tryCorner(c);
            }
        } else {
            tryCorner(pts.front());
            tryCorner(pts.back());
        }
        if (snapToLines && !bestCorner) {
            for (size_t i = 1; i < pts.size(); ++i) {
                const Point q = nearestOnSegment(pts[i - 1], pts[i], p);
                const double d = distance(q, p);
                if (d <= bestLineDist) {
                    bestLineDist = d;
                    bestLine = q;
                }
            }
        }
    }
    return bestCorner ? bestCorner : bestLine;
}

auto findSnapPoint(const Layer& layer, const Point& p, double radius, bool snapToLines) -> std::optional<Point> {
    std::vector<const Stroke*> strokes;
    for (const auto* e: layer.getElementsView()) {
        if (e->getType() == ELEMENT_STROKE) {
            strokes.push_back(static_cast<const Stroke*>(e));
        }
    }
    return findSnapPoint(strokes, p, radius, snapToLines);
}

}  // namespace xoj::snapping
