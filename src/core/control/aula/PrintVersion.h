/*
 * Xournal++
 *
 * Aula de ciencias: "print version" of a page written on a dark board (chalk on green or black paper).
 *
 * The export can turn the page into one for white paper: the paper becomes white, chalk becomes a plain line and
 * light ink becomes a darker ink of the same hue, so that it can be read on paper. Images, LaTeX, highlighters and
 * fills of the paint bucket keep their colors. The document itself is never changed: the export works on a copy.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <memory>  // for unique_ptr

#include "util/Color.h"  // for Color

class Document;
class DocumentHandler;
class XojPage;

namespace xoj::aula::print {

/// Contrast between a color and white paper (1 = invisible, 21 = black), as defined by WCAG
auto contrastOnWhite(Color c) -> double;

/// A color that can be read on white paper with the same hue. Colors that already read well are returned unchanged.
auto inkForWhitePaper(Color c) -> Color;

/// Turns a page into its version for white paper (see the description of this file)
void convertPage(XojPage& page);

/// A copy of the document converted for white paper. The pages are copies: the original is not touched.
/// The copy uses `handler`, which must live longer than the copy.
auto makePrintVersion(Document& doc, DocumentHandler* handler) -> std::unique_ptr<Document>;

}  // namespace xoj::aula::print
