/*
 * Xournal++
 *
 * "Hand with pen" cursor drawn from an SVG (or PNG) image, which the user can replace by their own drawing
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <memory>    // for unique_ptr
#include <optional>  // for optional
#include <string>    // for string

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include "util/Color.h"                  // for Color
#include "util/Point.h"                  // for Point
#include "util/raii/CairoWrappers.h"     // for CairoSurfaceSPtr
#include "util/raii/GObjectSPtr.h"       // for GObjectSPtr

#include "filesystem.h"  // for path

namespace xoj::handcursor {

/// The tool held by the hand
enum class HandKind { PEN = 0, HIGHLIGHTER = 1, ERASER = 2 };

/// File name of the default hand of each tool, in resources/cursors
auto defaultHandFileName(HandKind kind) -> const char*;

/**
 * Settings of the hand cursor, kept in their own file (cursor-mano.ini in the configuration folder).
 */
struct HandCursorSettings {
    /// Image of the hand (SVG or PNG). Empty: the default hand shipped with Xournal++
    fs::path file;
    /// Width of the cursor in pixels
    int size = 150;
    /// Paint the body of the pen (class "cuerpo" in the SVG) with the color of the tool
    bool colorBody = true;
    /// Position of the pen tip, as a fraction of the image width and height. When not set, the element with
    /// id="hotspot" of the SVG is used (and the center of the image for pictures without it).
    std::optional<xoj::util::Point<double>> tip;
    /// Show the hand only while writing (pen touching, or mouse button pressed). Otherwise, the usual cursor of
    /// Xournal++ is shown.
    bool onlyWhileWriting = true;
    /// Show a hand holding a highlighter with the highlighter tool
    bool handForHighlighter = true;
    /// Show a hand erasing with the eraser tool
    bool handForEraser = true;

    static constexpr int MIN_SIZE = 48;
    static constexpr int MAX_SIZE = 256;

    void load(const fs::path& iniFile);
    void save(const fs::path& iniFile) const;
    static auto defaultFile() -> fs::path;
};

/**
 * A loaded hand image.
 *
 * In an SVG, these marks are recognized:
 *   class="punta", class="punta-oscura"    painted with the tool color (dark variant for the second one)
 *   class="cuerpo", class="cuerpo-oscuro"  same, if HandCursorSettings::colorBody is set
 *   id="hotspot"                           its center is the point where the ink comes out
 * For pictures (PNG, JPEG), a small dot of the tool color is painted at the tip instead.
 */
class HandImage {
public:
    /// Load an SVG or a picture. Returns nullptr and sets `error` on failure.
    static auto load(const fs::path& file, std::string& error) -> std::unique_ptr<HandImage>;

    auto isSvg() const -> bool { return !svgData.empty(); }
    auto getWidth() const -> double { return width; }
    auto getHeight() const -> double { return height; }
    /// Pen tip declared in the SVG (id="hotspot"), as a fraction of the size of the image
    auto getDeclaredTip() const -> std::optional<xoj::util::Point<double>> { return declaredTip; }

    struct Rendered {
        xoj::util::CairoSurfaceSPtr surface;
        int width = 0;
        int height = 0;
        double tipX = 0;  ///< Pen tip, in pixels of the surface
        double tipY = 0;
    };

    /**
     * Render the hand `targetWidth` pixels wide.
     * @param tip Pen tip as a fraction of the image size (overrides the declared one)
     * @param mirror Draw the mirror image (left hand)
     */
    auto render(int targetWidth, Color toolColor, bool colorBody, std::optional<xoj::util::Point<double>> tip,
                bool mirror) const -> Rendered;

    /// CSS used to paint the marked parts of an SVG (exposed for tests)
    static auto makeStylesheet(Color toolColor, bool colorBody) -> std::string;

private:
    HandImage() = default;

    std::string svgData;
    xoj::util::GObjectSPtr<GdkPixbuf> pixbuf;
    double width = 0;
    double height = 0;
    std::optional<xoj::util::Point<double>> declaredTip;
};

}  // namespace xoj::handcursor
