/*
 * Xournal++
 *
 * The grain of chalk on a board: a mask that leaves small irregular gaps in a stroke and roughens its edges.
 * The texture is fixed to the page (like the surface of a real board), so it does not move when scrolling or
 * zooming, and a stroke always looks the same.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cairo.h>

namespace xoj::view {

/// A new mask pattern in page coordinates (to be used with cairo_mask and destroyed by the caller)
auto createChalkMask() -> cairo_pattern_t*;

/// Size of a pixel of the texture, in points
constexpr double CHALK_GRAIN = 0.35;

}  // namespace xoj::view
