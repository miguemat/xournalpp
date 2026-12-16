/*
 * Xournal++
 *
 * Snapping to strokes ("magnet"), in the spirit of the object snaps of CAD programs and of PowerPoint:
 * while drawing lines and shapes, a point near a notable point of an existing stroke is attracted to it, so that
 * lines join without a gap or an overlap.
 *
 * Notable points: ends and corners, midpoints of straight segments, centers of closed shapes, and, for a line that
 * starts at a known point, the points where it touches a curve as a tangent. A line that starts on a stroke can also
 * be aligned with the stroke's tangent there, or with the perpendicular (the normal). Lastly, a point near a stroke
 * can be attracted to the stroke itself.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional
#include <string>    // for string
#include <vector>    // for vector

#include "model/Point.h"  // for Point

#include "filesystem.h"  // for path

class Layer;
class Stroke;

namespace xoj::snapping {

struct EndpointSnapSettings {
    /// Attract to the notable points of strokes
    bool enabled = true;
    /// Also attract to midpoints of straight segments and to centers of closed shapes
    bool midpointsAndCenters = true;
    /// Tangents (from a point to a curve, or along a curve) and perpendiculars, for lines and arrows
    bool tangents = true;
    /// Also attract to the nearest point on the line of a stroke
    bool snapToLines = true;
    /// Show the notable points near the pen, and the name of the one in use
    bool showMarkers = true;
    /// Also snap the ends of the straight lines made by the shape recognizer (freehand)
    bool recognizedLines = true;
    /// Attract to the crossing points of strokes
    bool intersections = true;
    /// Show the length and angle of lines, and the size of shapes, while drawing (works without the magnet too)
    bool showMeasurements = true;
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

enum class SnapKind {
    Endpoint,       ///< End of a line or corner of a shape
    Midpoint,       ///< Middle of a straight segment
    Center,         ///< Center of a closed shape (circle, ellipse, rectangle...)
    Intersection,   ///< Crossing point of two strokes
    Tangent,        ///< Point where a line from the start point touches a curve as a tangent
    TangentLine,    ///< On the tangent of the stroke at the start point
    Extension,      ///< On the extension of the straight line that ends at the start point
    Perpendicular,  ///< On the perpendicular to the stroke at the start point
    OnLine,         ///< On the stroke itself
};

/// Translated name of a kind of point, shown next to its marker
auto snapKindName(SnapKind kind) -> const char*;

struct SnapPoint {
    Point p;
    SnapKind kind = SnapKind::Endpoint;
    /// Unit direction of the stroke at that point, or (0, 0) if there is none (a corner, a center)
    Point dir{0, 0};
    /// Whether the stroke at that point is a curve (a tangent makes sense) rather than a straight segment
    bool onCurve = false;
    /// At the end of a stroke: unit direction from the end into the stroke, to measure the angle with a new line
    Point away{0, 0};
};

struct SnapQuery {
    /// The input point, in page coordinates
    Point p;
    /// Attraction radius, in page coordinates
    double radius = 10;
    bool midpointsAndCenters = true;
    bool snapToLines = true;
    bool intersections = true;
    /// Start point of the line being drawn, for tangents and perpendiculars (nothing for a shape or a start point)
    std::optional<SnapPoint> from;
    bool tangents = true;
    /// Notable points within this distance of p are listed in SnapResult::nearby (0: none)
    double showRadius = 0;
    size_t maxShown = 12;
};

struct SnapResult {
    /// The point that the input point is attracted to, if any
    std::optional<SnapPoint> snap;
    /// Notable points near the input point, nearest first, to be shown as markers
    std::vector<SnapPoint> nearby;
};

/// Strokes with at most this many points are treated as shapes made of straight segments
constexpr size_t MAX_SHAPE_POINTS = 8;

/**
 * Find the point an input point is attracted to.
 * Notable points win over guide lines (tangent, extension, perpendicular), which win over the strokes themselves.
 * Among notable points, the nearest wins, with a small advantage for ends and corners.
 */
auto findSnap(const std::vector<const Stroke*>& strokes, const SnapQuery& q) -> SnapResult;
/// Same for the strokes of a layer
auto findSnap(const Layer& layer, const SnapQuery& q) -> SnapResult;

/// Length of a segment in centimeters (page coordinates are typographic points)
auto lengthCm(const Point& a, const Point& b) -> double;
/// Angle of the direction from a to b, in degrees, counterclockwise from the right, in [0, 360)
auto angleDeg(const Point& a, const Point& b) -> double;
/// Angle between two directions, in degrees, in [0, 180]
auto angleBetweenDeg(const Point& u, const Point& v) -> double;
/// A number with one decimal and the decimal separator of the user's language
auto formatNumber(double value, int decimals = 1) -> std::string;

/// Shorthand: only ends, corners and lines (kept for simple uses and tests)
auto findSnapPoint(const std::vector<const Stroke*>& strokes, const Point& p, double radius, bool snapToLines)
        -> std::optional<Point>;

}  // namespace xoj::snapping
