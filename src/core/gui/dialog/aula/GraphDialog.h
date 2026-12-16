/*
 * Xournal++
 *
 * Dialog of the function plotter: functions, ranges, size and options, with a live preview
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional

#include <gtk/gtk.h>

#include "control/aula/GraphBuilder.h"  // for GraphSpec, GraphDrawing
#include "util/raii/GtkWindowUPtr.h"

class Control;
class GladeSearchpath;

namespace xoj::aula {

class GraphDialog {
public:
    GraphDialog(GladeSearchpath* gladeSearchPath, Control* ctrl);

    inline GtkWindow* getWindow() const { return window.get(); }

private:
    /// Read the fields into a spec and rebuild the preview; false if something is wrong
    auto update() -> bool;
    void insert();
    static auto drawPreview(GtkWidget* w, cairo_t* cr, GraphDialog* self) -> gboolean;

private:
    Control* ctrl;
    xoj::util::GtkWindowUPtr window;

    GtkTextView* functionsView;
    GtkEntry* xMinEntry;
    GtkEntry* xMaxEntry;
    GtkEntry* yMinEntry;
    GtkEntry* yMaxEntry;
    GtkSpinButton* widthSpin;
    GtkSpinButton* heightSpin;
    GtkCheckButton* gridCheck;
    GtkCheckButton* numbersCheck;
    GtkCheckButton* piCheck;
    GtkCheckButton* equationsCheck;
    GtkEntry* xNameEntry;
    GtkEntry* yNameEntry;
    GtkLabel* errorLabel;
    GtkWidget* preview;
    GtkWidget* insertButton;
    GtkWidget* animateButton;

    GraphSpec spec;
    std::optional<GraphDrawing> drawing;
};

}  // namespace xoj::aula
