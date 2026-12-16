#include "ScienceBackgroundViews.h"

#include <algorithm>  // for max, min
#include <cmath>      // for floor, ceil, log10, sqrt, M_PI
#include <string>     // for to_string

#include "model/BackgroundConfig.h"  // for BackgroundConfig
#include "util/Color.h"              // for cairo_set_source_rgbi

using namespace background_config_strings;
using namespace xoj::view;

namespace {
constexpr Color LINE_COLOR = Colors::xopp_silver;
constexpr Color ALT_LINE_COLOR = Colors::xopp_darkslategray;
constexpr double LINE_WIDTH = 0.5;
/// Bold lines are this many times thicker than the thin ones
constexpr double BOLD_FACTOR = 2.4;

/// Small gray numbers, scaled with the page
void drawLabel(cairo_t* cr, const std::string& text, double x, double y, double size, double alignX) {
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, text.c_str(), &ext);
    cairo_move_to(cr, x - alignX * ext.x_advance, y + ext.height / 2);
    cairo_show_text(cr, text.c_str());
}
}  // namespace

PolarBackgroundView::PolarBackgroundView(double pageWidth, double pageHeight, Color backgroundColor,
                                         const BackgroundConfig& config):
        OneColorBackgroundView(pageWidth, pageHeight, backgroundColor, config, LINE_WIDTH, LINE_COLOR,
                               ALT_LINE_COLOR) {
    config.loadValue(CFG_RASTER, ringSpacing);
    config.loadValue(CFG_BOLD_LINE_INTERVAL, boldRingInterval);
    config.loadValue("pa", angleStep);
    ringSpacing = std::max(ringSpacing, 2.0);
    angleStep = std::clamp(angleStep, 1.0, 90.0);
}

void PolarBackgroundView::draw(cairo_t* cr) const {
    PlainBackgroundView::draw(cr);
    cairo_save(cr);
    Util::cairo_set_source_rgbi(cr, foregroundColor);

    const double cx = pageWidth / 2;
    const double cy = pageHeight / 2;
    const double maxR = std::min(pageWidth, pageHeight) / 2 - 1.2 * ringSpacing;
    const int rings = static_cast<int>(std::floor(maxR / ringSpacing));
    const double outer = rings * ringSpacing;

    for (int k = 1; k <= rings; ++k) {
        const bool bold = boldRingInterval > 0 && k % boldRingInterval == 0;
        cairo_set_line_width(cr, bold ? lineWidth * BOLD_FACTOR : lineWidth);
        cairo_new_sub_path(cr);
        cairo_arc(cr, cx, cy, k * ringSpacing, 0, 2 * M_PI);
        cairo_stroke(cr);
    }
    const int rays = static_cast<int>(std::round(360.0 / angleStep));
    for (int k = 0; k < rays; ++k) {
        const double deg = k * angleStep;
        const double a = deg * M_PI / 180;
        const bool axis = std::fmod(deg, 90.0) < 1e-9;
        cairo_set_line_width(cr, axis ? lineWidth * BOLD_FACTOR : lineWidth);
        // Rays start at the first ring, so that the center stays readable
        const double r0 = axis ? 0 : ringSpacing;
        cairo_move_to(cr, cx + r0 * std::cos(a), cy - r0 * std::sin(a));
        cairo_line_to(cr, cx + outer * std::cos(a), cy - outer * std::sin(a));
        cairo_stroke(cr);
        if (std::fmod(deg, 30.0) < 1e-9) {
            const double rl = outer + 0.55 * ringSpacing;
            drawLabel(cr, std::to_string(static_cast<int>(std::round(deg))) + "°", cx + rl * std::cos(a),
                      cy - rl * std::sin(a), 8, 0.5 - 0.5 * std::cos(a));
        }
    }
    cairo_restore(cr);
}

LogBackgroundView::LogBackgroundView(double pageWidth, double pageHeight, Color backgroundColor,
                                     const BackgroundConfig& config, bool logX):
        OneColorBackgroundView(pageWidth, pageHeight, backgroundColor, config, LINE_WIDTH, LINE_COLOR,
                               ALT_LINE_COLOR),
        logX(logX) {
    config.loadValue(CFG_MARGIN, margin);
    config.loadValue("dh", decadeSize);
    config.loadValue(CFG_RASTER, linearSpacing);
    config.loadValue(CFG_BOLD_LINE_INTERVAL, boldLinearInterval);
    decadeSize = std::max(decadeSize, 20.0);
    linearSpacing = std::max(linearSpacing, 2.0);
}

void LogBackgroundView::draw(cairo_t* cr) const {
    PlainBackgroundView::draw(cr);
    cairo_save(cr);
    Util::cairo_set_source_rgbi(cr, foregroundColor);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_SQUARE);

    // The grid fills whole decades (and whole linear cells), bottom-left aligned
    const int decadesY = std::max(1, static_cast<int>(std::floor((pageHeight - 2 * margin) / decadeSize)));
    const double top = pageHeight - margin - decadesY * decadeSize;
    const double bottom = pageHeight - margin;
    const double left = margin;
    double right;
    int decadesX = 0;
    int cellsX = 0;
    if (logX) {
        decadesX = std::max(1, static_cast<int>(std::floor((pageWidth - 2 * margin) / decadeSize)));
        right = left + decadesX * decadeSize;
    } else {
        cellsX = std::max(1, static_cast<int>(std::floor((pageWidth - 2 * margin) / linearSpacing)));
        right = left + cellsX * linearSpacing;
    }

    auto hLine = [&](double y, bool bold) {
        cairo_set_line_width(cr, bold ? lineWidth * BOLD_FACTOR : lineWidth);
        cairo_move_to(cr, left, y);
        cairo_line_to(cr, right, y);
        cairo_stroke(cr);
    };
    auto vLine = [&](double x, bool bold) {
        cairo_set_line_width(cr, bold ? lineWidth * BOLD_FACTOR : lineWidth);
        cairo_move_to(cr, x, top);
        cairo_line_to(cr, x, bottom);
        cairo_stroke(cr);
    };

    // Vertical axis: logarithmic, 1 to 10 in each decade, from the bottom up
    for (int d = 0; d < decadesY; ++d) {
        const double base = bottom - d * decadeSize;
        for (int k = 1; k <= 9; ++k) {
            const double y = base - std::log10(k) * decadeSize;
            hLine(y, k == 1);
            drawLabel(cr, std::to_string(k), left - 4, y, 6.5, 1.0);
        }
    }
    hLine(top, true);

    if (logX) {
        for (int d = 0; d < decadesX; ++d) {
            const double base = left + d * decadeSize;
            for (int k = 1; k <= 9; ++k) {
                const double x = base + std::log10(k) * decadeSize;
                vLine(x, k == 1);
                drawLabel(cr, std::to_string(k), x, bottom + 7, 6.5, 0.5);
            }
        }
        vLine(right, true);
    } else {
        for (int i = 0; i <= cellsX; ++i) {
            vLine(left + i * linearSpacing, boldLinearInterval > 0 && i % boldLinearInterval == 0);
        }
    }
    cairo_restore(cr);
}

HexagonalBackgroundView::HexagonalBackgroundView(double pageWidth, double pageHeight, Color backgroundColor,
                                                 const BackgroundConfig& config):
        OneColorBackgroundView(pageWidth, pageHeight, backgroundColor, config, LINE_WIDTH, LINE_COLOR,
                               ALT_LINE_COLOR) {
    config.loadValue(CFG_RASTER, side);
    side = std::max(side, 3.0);
}

void HexagonalBackgroundView::draw(cairo_t* cr) const {
    PlainBackgroundView::draw(cr);

    double minX, minY, maxX, maxY;
    cairo_clip_extents(cr, &minX, &minY, &maxX, &maxY);

    cairo_save(cr);
    Util::cairo_set_source_rgbi(cr, foregroundColor);
    cairo_set_line_width(cr, lineWidth);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

    // Flat-top hexagons: columns 1.5 sides apart, rows √3 sides apart, odd columns shifted by half a row
    const double h = std::sqrt(3.0) * side;
    const int iMin = std::max(0, static_cast<int>(std::floor((minX - side) / (1.5 * side))));
    const int iMax = static_cast<int>(std::ceil((std::min(maxX, pageWidth) + side) / (1.5 * side)));
    const int jMin = std::max(0, static_cast<int>(std::floor((minY - h) / h)));
    const int jMax = static_cast<int>(std::ceil((std::min(maxY, pageHeight) + h) / h));
    for (int i = iMin; i <= iMax; ++i) {
        const double cx = i * 1.5 * side;
        for (int j = jMin; j <= jMax; ++j) {
            const double cy = j * h + (i % 2 ? h / 2 : 0);
            for (int k = 0; k <= 6; ++k) {
                const double a = k * M_PI / 3;
                const double x = cx + side * std::cos(a);
                const double y = cy + side * std::sin(a);
                if (k == 0) {
                    cairo_move_to(cr, x, y);
                } else {
                    cairo_line_to(cr, x, y);
                }
            }
        }
        cairo_stroke(cr);
    }
    cairo_restore(cr);
}
