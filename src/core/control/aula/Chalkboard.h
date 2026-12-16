/*
 * Xournal++
 *
 * Aula de ciencias: chalkboard paper backgrounds.
 *
 * A chalkboard is an ordinary background (plain, graph, ruled...) whose config has the key "board" with the color
 * of the board, for example "board=1f4a32". When such a background is chosen, the page also gets that paper color.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional

#include "model/PageType.h"  // for PageType
#include "util/Color.h"      // for Color

namespace xoj::aula::board {

/// The board color of a chalkboard background, or nothing for other backgrounds
auto boardColor(const PageType& pt) -> std::optional<Color>;

/**
 * The paper color of a page whose background changes from `from` to `to`, or nothing if the color stays as it is:
 * the color of the new board, or white when the page stops being a board.
 */
auto paperColorAfterChange(const PageType& from, const PageType& to) -> std::optional<Color>;

}  // namespace xoj::aula::board
