/*
 * Xournal++
 *
 * Library of figures: drawings that the teacher saves once (a flask, a circuit, an inclined plane...) and inserts
 * again with a click, as vectors.
 *
 * Each figure is an ordinary Xournal++ file (.xopp) of one page, so that it can also be opened and edited.
 * The figures that come with the program are in resources/figures/<category>/, those of the user in the
 * configuration folder, figures/<category>/ (figures/ itself is the category "My figures").
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional
#include <string>    // for string
#include <vector>    // for vector

#include <cairo.h>  // for cairo_surface_t

#include "model/Element.h"  // for ElementPtr

#include "filesystem.h"  // for path

class GladeSearchpath;

namespace xoj::aula {

struct Figure {
    std::string name;      ///< shown under the thumbnail
    std::string category;  ///< folder name ("" for the user's root folder)
    fs::path file;
    bool builtin = false;
};

class FigureLibrary {
public:
    /// Folder of the figures that come with the program
    static auto builtinFolder(GladeSearchpath* gladePath) -> fs::path;
    /// Folder of the user's figures (created if needed)
    static auto userFolder() -> fs::path;

    /// All figures, built-in first, sorted by category and name
    static auto list(GladeSearchpath* gladePath) -> std::vector<Figure>;

    /// A copy of the elements of a figure, with the top-left corner of their bounding box at (0, 0)
    static auto loadElements(const fs::path& file) -> std::vector<ElementPtr>;

    /**
     * Save elements as a new figure of the user
     * @return the file, or nothing (and error set) if it could not be saved
     */
    static auto saveFigure(const std::vector<const Element*>& elements, const std::string& name,
                           const std::string& category, std::string& error) -> std::optional<fs::path>;

    /// Add a file (.xopp, .svg, .png, .jpg) to the user's figures; images become image elements
    static auto importFile(const fs::path& src, const std::string& category, std::string& error)
            -> std::optional<fs::path>;

    /// An image element from a picture file (SVG pictures are rendered at a high resolution), at most 8 cm wide
    static auto imageFromFile(const fs::path& src, std::string& error) -> ElementPtr;

    /// Write a figure as an SVG picture (vectors, transparent background)
    static auto exportSvg(const fs::path& figure, const fs::path& out, std::string& error) -> bool;

    /// A square thumbnail of the figure, with a transparent background (nullptr if the file cannot be read)
    static auto renderThumbnail(const fs::path& figure, int size) -> cairo_surface_t*;

    /// A file name for a figure name: letters, digits, spaces, '-' and '_' only
    static auto safeFileName(const std::string& name) -> std::string;
    /// The name shown for a file: its stem, with '_' as spaces
    static auto displayName(const fs::path& file) -> std::string;
};

}  // namespace xoj::aula
