/*
 * Xournal++
 *
 * Dialog to choose the "hand with pen" cursor: default or own image, pen tip position, size and colors
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <memory>  // for unique_ptr

#include <gtk/gtk.h>

#include "gui/handcursor/HandCursor.h"  // for HandCursorSettings, HandImage
#include "util/raii/GtkWindowUPtr.h"

class Control;
class GladeSearchpath;

namespace xoj::handcursor {

class HandCursorDialog {
public:
    HandCursorDialog(GladeSearchpath* gladeSearchPath, Control* control);

    inline GtkWindow* getWindow() const { return window.get(); }

private:
    void loadImage();
    void updateWidgets();
    void apply();
    auto isLeftHand() const -> bool;

    /// Geometry of the hand in the preview area
    struct PreviewLayout {
        double x, y, width, height;
    };
    auto previewLayout(int areaWidth, int areaHeight) const -> PreviewLayout;
    void drawPreview(cairo_t* cr, int width, int height);
    void onPreviewClicked(double x, double y);

private:
    Control* control;
    HandCursorSettings settings;
    std::unique_ptr<HandImage> image;

    xoj::util::GtkWindowUPtr window;
    GtkFileChooser* fileChooser;
    GtkLabel* fileLabel;
    GtkWidget* preview;
    GtkWidget* declaredTipButton;
    GtkCheckButton* bodyCheck;
    GtkCheckButton* writingCheck;
    GtkCheckButton* highlighterCheck;
    GtkCheckButton* eraserCheck;
    GtkSpinButton* sizeSpin;
    GtkColorChooser* testColor;
    GtkLabel* statusLabel;
};

}  // namespace xoj::handcursor
