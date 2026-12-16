/*
 * Xournal++
 *
 * Draws a GraphDrawing (graph of functions, with the overlays of the calculus animations) in a widget, centered and
 * scaled to fit.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cairo.h>

#include "control/aula/GraphBuilder.h"  // for GraphDrawing

namespace xoj::aula {

/// Draw on a white background of the given size, leaving `margin` pixels around the graph for the labels
void drawGraphDrawing(cairo_t* cr, const GraphDrawing& d, double areaWidth, double areaHeight, double margin = 34);

}  // namespace xoj::aula
