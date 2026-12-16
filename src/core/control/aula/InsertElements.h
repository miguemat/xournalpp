/*
 * Xournal++
 *
 * Insert new elements (a graph, a figure of the library, a formula...) in the current page, as one undo step, and
 * leave them selected so that they can be moved and resized at once.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <vector>  // for vector

#include "model/Element.h"  // for ElementPtr

class Control;

namespace xoj::aula {

/**
 * Insert the elements centered on the paste target (the center of the visible part of the current page, or where
 * the pen last was), keeping their relative positions.
 * @return false if there is no page to insert into
 */
auto insertAsSelection(Control* ctrl, std::vector<ElementPtr> elements) -> bool;

}  // namespace xoj::aula
