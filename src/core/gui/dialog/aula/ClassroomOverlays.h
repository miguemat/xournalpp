/*
 * Xournal++
 *
 * Presentation tools drawn over the page area:
 * - Curtain: covers the page; drag its edge to reveal the content little by little (the solution of an exercise).
 * - Spotlight: darkens everything except a circle around the pen.
 * - Magnifier: a round lens around the pen that enlarges what is under it.
 *
 * They are children of the overlay around the page area, so the page underneath keeps working: the spotlight and the
 * magnifier let the pen through, the curtain only takes the part it covers.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <gtk/gtk.h>

class Control;

namespace xoj::aula {

class ClassroomOverlays {
public:
    /// The overlays of the main window (created on first use)
    static auto get(Control* ctrl) -> ClassroomOverlays&;

    void setCurtain(bool on);
    void setSpotlight(bool on);
    void setMagnifier(bool on);

private:
    explicit ClassroomOverlays(Control* ctrl);

    void ensureTimer();
    void tick();
    void updateControls();
    /// Pointer position in overlay coordinates; false if the pointer is outside the page area
    auto pointer(double& x, double& y) const -> bool;

    static auto drawCurtain(GtkWidget* w, cairo_t* cr, ClassroomOverlays* self) -> gboolean;
    static auto drawSpotlight(GtkWidget* w, cairo_t* cr, ClassroomOverlays* self) -> gboolean;
    static auto drawMagnifier(GtkWidget* w, cairo_t* cr, ClassroomOverlays* self) -> gboolean;

private:
    Control* ctrl;
    GtkOverlay* overlay;
    GtkWidget* canvas;

    GtkWidget* curtain = nullptr;
    GtkWidget* spotlight = nullptr;
    GtkWidget* magnifier = nullptr;
    GtkWidget* controls = nullptr;  ///< floating bar with the sizes of the spotlight and the magnifier
    GtkWidget* spotBox = nullptr;
    GtkWidget* magBox = nullptr;
    GtkLabel* magLabel = nullptr;

    int curtainHeight = 0;  ///< height covered by the curtain, in pixels
    double dragStartY = 0;
    int dragStartHeight = 0;
    bool dragging = false;

    double spotRadius = 150;
    double magRadius = 120;
    double magZoom = 2;

    double px = -1, py = -1;  ///< last pointer position
    guint timer = 0;
};

}  // namespace xoj::aula
