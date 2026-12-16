/*
 * Xournal++
 *
 * Backgrounds for science classes: polar paper, logarithmic papers (semi-log and log-log) and hexagonal paper.
 * Millimetre paper is the graph background with a 1 mm raster and a bold line every 10 (see pagetemplates.ini).
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cairo.h>  // for cairo_t

#include "util/Color.h"  // for Color

#include "OneColorBackgroundView.h"  // for OneColorBackgroundView

class BackgroundConfig;

namespace xoj::view {

/// Concentric circles every centimetre and rays every 15°, around the center of the page, with the angles written
class PolarBackgroundView: public OneColorBackgroundView {
public:
    PolarBackgroundView(double pageWidth, double pageHeight, Color backgroundColor, const BackgroundConfig& config);
    void draw(cairo_t* cr) const override;

private:
    double ringSpacing = 28.3465;  // 1 cm
    int boldRingInterval = 5;
    double angleStep = 15;  // degrees
};

/// Logarithmic decades on the vertical axis (semi-log), or on both axes (log-log)
class LogBackgroundView: public OneColorBackgroundView {
public:
    LogBackgroundView(double pageWidth, double pageHeight, Color backgroundColor, const BackgroundConfig& config,
                      bool logX);
    void draw(cairo_t* cr) const override;

private:
    bool logX;
    double margin = 42.52;         // 1.5 cm
    double decadeSize = 141.732;   // 5 cm
    double linearSpacing = 14.17;  // 5 mm, for the linear axis
    int boldLinearInterval = 2;
};

/// Hexagons (flat side up), as used to draw structural formulas in organic chemistry
class HexagonalBackgroundView: public OneColorBackgroundView {
public:
    HexagonalBackgroundView(double pageWidth, double pageHeight, Color backgroundColor,
                            const BackgroundConfig& config);
    void draw(cairo_t* cr) const override;

private:
    double side = 14.17;  // 5 mm
};

}  // namespace xoj::view
