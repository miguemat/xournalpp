/*
 * Xournal++
 *
 * Symbols and formulas for science classes, without LaTeX: a formula typed as H2SO4 or x^2 is written as H₂SO₄ or
 * x², and symbols (Greek letters, arrows, units, constants) are inserted with a click. The text goes into the text
 * box being edited, or into a new text in the page.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>  // for string

class Control;

namespace xoj::aula {

void showSymbols(Control* ctrl);

/// Insert text in the text box being edited, or as a new text element in the page
void insertTextInPage(Control* ctrl, const std::string& text);

}  // namespace xoj::aula
