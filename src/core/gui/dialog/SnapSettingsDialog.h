/*
 * Xournal++
 *
 * Options of the snapping to strokes ("magnet")
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <gtk/gtk.h>

#include "util/raii/GtkWindowUPtr.h"

class GladeSearchpath;

namespace xoj::snapping {

/// Built in code (no .glade file), so that this feature stays self-contained
class SnapSettingsDialog {
public:
    explicit SnapSettingsDialog(GladeSearchpath* gladeSearchPath);

    inline GtkWindow* getWindow() const { return window.get(); }

private:
    void apply();

private:
    xoj::util::GtkWindowUPtr window;

    GtkCheckButton* midpointsCheck;
    GtkCheckButton* tangentsCheck;
    GtkCheckButton* linesCheck;
    GtkCheckButton* intersectionsCheck;
    GtkCheckButton* measuresCheck;
    GtkCheckButton* markersCheck;
    GtkCheckButton* recognizedCheck;
    GtkSpinButton* radiusSpin;
};

}  // namespace xoj::snapping
