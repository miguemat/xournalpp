/*
 * Xournal++
 *
 * Animations of calculus over the graph of a function:
 * - Derivative: the tangent line moving along the curve (optionally drawing the graph of f'), or the secant line
 *   turning into the tangent when h → 0.
 * - Integral: the area under the curve growing from a to b, or Riemann sums with more and more rectangles.
 * Any moment can be inserted in the page as strokes and texts.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional

#include <gtk/gtk.h>

#include "control/aula/Calculus.h"      // for Overlay
#include "control/aula/Expression.h"    // for Expression
#include "control/aula/GraphBuilder.h"  // for GraphSpec, GraphDrawing

class Control;

namespace xoj::aula {

class CalculusWindow {
public:
    /// Open a window for the first function of the spec
    static void show(Control* ctrl, const GraphSpec& spec);

    ~CalculusWindow();

private:
    CalculusWindow(Control* ctrl, const GraphSpec& spec);

    void rebuild();  ///< read the function and the ranges, rebuild the graph
    auto overlay() const -> calculus::Overlay;
    void setPlaying(bool play);
    void setT(double t);  ///< move the animation to t ∈ [0, 1]
    void tick(double dt);
    void insert();

    enum class Mode { Tangent, Secant, Area, Riemann };
    auto mode() const -> Mode;

private:
    Control* ctrl;
    GtkWindow* window;
    GtkEntry* functionEntry;
    GtkEntry* xMinEntry;
    GtkEntry* xMaxEntry;
    GtkEntry* yMinEntry;
    GtkEntry* yMaxEntry;
    GtkStack* stack;
    GtkToggleButton* tangentRadio;
    GtkToggleButton* secantRadio;
    GtkCheckButton* traceCheck;
    GtkEntry* x0Entry;
    GtkEntry* aEntry;
    GtkEntry* bEntry;
    GtkToggleButton* areaRadio;
    GtkToggleButton* riemannRadio;
    GtkComboBoxText* methodCombo;
    GtkWidget* area;
    GtkLabel* errorLabel;
    GtkWidget* playButton;
    GtkRange* slider;
    gulong sliderHandler = 0;
    GtkComboBoxText* speedCombo;

    GraphSpec spec;
    std::optional<Expression> f;
    std::optional<GraphDrawing> base;
    double x0 = 1;
    double a = 0, b = 1;

    double t = 0;
    bool playing = false;
    guint timer = 0;
    gint64 lastTick = 0;
};

}  // namespace xoj::aula
