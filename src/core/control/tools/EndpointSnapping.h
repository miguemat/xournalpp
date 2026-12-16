/*
 * Xournal++
 *
 * Endpoint snapping ("magnet"): while drawing lines and shapes, a point near the end or the corner of an existing
 * stroke is attracted to it, so that lines join without a gap or an overlap. A point near the line of a stroke is
 * attracted to that line (for instance to start a segment exactly on a circle).
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional
#include <vector>    // for vector

#include "model/Point.h"  // for Point

#include "filesystem.h"  // for path

class Layer;
class Stroke;

namespace xoj::snapping {

struct EndpointSnapSettings {
    /// Attract to the ends and corners of strokes
    bool enabled = true;
    /// Also attract to the nearest point on the line of a stroke
    bool snapToLines = true;
    /// Attraction radius, in screen pixels (it does not depend on the zoom)
    double radiusPx = 12;

    static constexpr double MIN_RADIUS = 4;
    static constexpr double MAX_RADIUS = 40;

    void load(const fs::path& file);
    void save(const fs::path& file) const;
    static auto defaultFile() -> fs::path;

    /// Settings shared by the application, loaded on first use
    static auto instance() -> EndpointSnapSettings&;
    /// Save instance() to defaultFile()
    static void saveInstance();
};

/// Strokes with at most this many points are treated as shapes: all their points are corners
constexpr size_t MAX_SHAPE_POINTS = 8;

/**
 * Find the point an input point is attracted to.
 * Ends and corners win over lines, and the nearest one wins.
 * @param strokes the strokes to look at
 * @param p the input point, in page coordinates
 * @param radius the attraction radius, in page coordinates
 * @param snapToLines whether to also look at the nearest points on the strokes' lines
 * @return the attracting point, or nothing if no stroke is near enough
 */
auto findSnapPoint(const std::vector<const Stroke*>& strokes, const Point& p, double radius, bool snapToLines)
        -> std::optional<Point>;

/// Same for the strokes of a layer
auto findSnapPoint(const Layer& layer, const Point& p, double radius, bool snapToLines) -> std::optional<Point>;

}  // namespace xoj::snapping
