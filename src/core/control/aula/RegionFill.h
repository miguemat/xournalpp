/*
 * Xournal++
 *
 * Paint bucket: fills the region of the page enclosed by strokes around a point, with a solid color or a hatching
 * pattern (lines, cross-hatching, grid, dots), with transparency.
 *
 * How: the strokes are drawn as walls on a bitmap of the page (thickened to close small gaps), the region around the
 * point is flood-filled, its edges (the outer one and those of the holes) are traced and simplified, and the result
 * becomes a filled stroke (solid color, vector) or a picture clipped to the region (patterns). The fill reaches a
 * little under the lines and goes below them, so that no white seam is left between the fill and its outline.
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
#include "util/Range.h"     // for Range

#include "filesystem.h"  // for path

class Stroke;

namespace xoj::aula::fill {

enum class Pattern {
    Solid,
    DiagonalUp,
    DiagonalDown,
    CrossHatch,
    Horizontal,
    Vertical,
    Grid,
    Dots,
    // Hand-made looks, a little irregular, as on a real board or notebook
    HandHatch,       ///< hatching by hand, wavy and uneven
    HandCrossHatch,  ///< cross-hatching by hand
    ColoredPencil,   ///< back-and-forth strokes with the grain of the paper
    Crayon,          ///< wide grainy strokes (wax crayon, or chalk on a dark board)
    Marker,          ///< wide translucent strokes, darker where they overlap
    Watercolor,      ///< soft uneven color with darker edges
    Stipple          ///< dots by hand, irregular
};
constexpr int PATTERN_COUNT = 15;

/// Whether a pattern is one of the hand-made looks
auto isHandMade(Pattern p) -> bool;

/// Translated name of a pattern
auto patternName(Pattern p) -> const char*;

struct FillStyle {
    Pattern pattern = Pattern::Solid;
    Color color = Color(0xff1f6fd1U);
    double opacity = 0.35;   ///< 0 to 1
    double spacing = 6;      ///< between the lines or the dots of a pattern, in points
    double lineWidth = 0.8;  ///< of the lines of a pattern, in points
    bool tint = true;        ///< a light background of the same color under a pattern
    double gapPx = 4;        ///< gaps in the outline up to this size (screen pixels) are closed
    /// Mix with the colors below like paint (yellow + cyan = green), as the highlighter does, instead of covering
    bool mix = false;

    void load(const fs::path& file);
    void save(const fs::path& file) const;
    static auto defaultFile() -> fs::path;
};

struct Region {
    /// Closed loops in page coordinates: the outer edge first, then the edges of the holes
    std::vector<std::vector<Point>> loops;
    Range bounds;
};

enum class RegionError { None, OnLine, TooSmall };

/**
 * The region around `seed` enclosed by the strokes (or by the edges of the page)
 * @param gap gaps up to this size, in points, are closed
 */
auto findRegion(const std::vector<const Stroke*>& walls, double pageWidth, double pageHeight, const Point& seed,
                double gap, RegionError& error) -> std::optional<Region>;

/// The element that fills the region: a filled stroke (solid) or an image clipped to the region (patterns)
auto makeFill(const Region& region, const FillStyle& style) -> ElementPtr;

/// Whether a stroke is a solid fill made by the paint bucket (it is not a wall for the next fills)
auto isBucketFill(const Stroke& s) -> bool;

/// Width of the outline of a solid fill made by the paint bucket (thin enough not to be seen)
constexpr double FILL_OUTLINE_WIDTH = 0.05;

}  // namespace xoj::aula::fill
