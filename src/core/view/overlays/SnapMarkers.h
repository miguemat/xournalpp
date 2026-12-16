/*
 * Xournal++
 *
 * Markers of the snapping to strokes ("magnet"): the notable points near the pen, the one in use with its name,
 * and the guide line of tangents, extensions and perpendiculars.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional

#include <cairo.h>  // for cairo_t

#include "control/tools/EndpointSnapping.h"  // for SnapResult
#include "model/Point.h"                     // for Point

namespace xoj::view {

/**
 * Draw the markers on a context in page coordinates. They keep the same size on screen at any zoom.
 * @param start the start point of the shape being drawn
 * @param startSnap how the start point was attracted to a stroke, if it was
 */
void drawSnapMarkers(cairo_t* cr, const xoj::snapping::SnapResult& info,
                     const std::optional<xoj::snapping::SnapPoint>& startSnap, const Point& start);

}  // namespace xoj::view
