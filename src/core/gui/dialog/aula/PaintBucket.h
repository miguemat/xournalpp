/*
 * Xournal++
 *
 * Paint bucket mode: while it is on, a click (or a tap of the pen) inside a region enclosed by strokes fills it,
 * with the style chosen in the bar at the top of the page (solid, hatching, dots; color; opacity; spacing; gap
 * closing). Each fill is one undo step, and it goes below the other elements of the layer.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <gtk/gtk.h>

#include "control/aula/RegionFill.h"  // for FillStyle

class Control;

namespace xoj::aula {

class PaintBucket {
public:
    static auto get(Control* ctrl) -> PaintBucket&;
    void setActive(bool on);

private:
    explicit PaintBucket(Control* ctrl);
    void fillAt(double x, double y);  ///< overlay coordinates
    void readControls();
    void setMessage(const char* text, bool error = false);
    void updateCursor();
    void scroll(GdkEventScroll* ev);

private:
    Control* ctrl;
    GtkOverlay* overlay;
    GtkWidget* capture = nullptr;  ///< transparent layer that takes the clicks while the bucket is on
    GtkWidget* bar = nullptr;
    GtkComboBoxText* patternCombo;
    GtkColorButton* colorButton;
    GtkRange* opacityScale;
    GtkSpinButton* spacingSpin;
    GtkSpinButton* gapSpin;
    GtkCheckButton* mixCheck;
    GtkLabel* message;

    fill::FillStyle style;
};

}  // namespace xoj::aula
