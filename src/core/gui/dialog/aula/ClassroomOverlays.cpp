#include "ClassroomOverlays.h"

#include <algorithm>  // for clamp
#include <cmath>      // for M_PI
#include <cstdio>     // for snprintf
#include <string>     // for string

#include <pango/pangocairo.h>  // for pango_cairo_show_layout

#include "control/Control.h"                  // for Control
#include "control/actions/ActionDatabase.h"   // for ActionDatabase
#include "enums/Action.enum.h"                // for Action
#include "gui/MainWindow.h"                   // for MainWindow
#include "util/gtk4_helper.h"                 // for gtk_box_append
#include "util/i18n.h"                        // for _

namespace xoj::aula {

namespace {
/// Height of the grip at the top of the curtain
constexpr int GRIP = 34;
ClassroomOverlays* instance = nullptr;

void roundedRect(cairo_t* cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

auto smallButton(const char* text, const char* tooltip) -> GtkWidget* {
    GtkWidget* b = gtk_button_new_with_label(text);
    gtk_widget_set_tooltip_text(b, tooltip);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    return b;
}
}  // namespace

auto ClassroomOverlays::get(Control* ctrl) -> ClassroomOverlays& {
    if (!instance) {
        instance = new ClassroomOverlays(ctrl);  // lives as long as the main window
    }
    return *instance;
}

ClassroomOverlays::ClassroomOverlays(Control* ctrl): ctrl(ctrl) {
    overlay = ctrl->getWindow()->getCanvasOverlay();
    canvas = ctrl->getWindow()->getCanvasWidget();

    // Floating bar for the spotlight and the magnifier
    controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_set_halign(controls, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(controls, GTK_ALIGN_START);
    gtk_widget_set_margin_top(controls, 6);
    gtk_widget_add_css_class(controls, "osd");
    gtk_widget_add_css_class(controls, "toolbar");

    spotBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_append(GTK_BOX(spotBox), gtk_label_new(_("Spotlight")));
    GtkWidget* spotLess = smallButton("−", _("Smaller"));
    GtkWidget* spotMore = smallButton("+", _("Larger"));
    GtkWidget* spotClose = smallButton("✕", _("Close the spotlight"));
    gtk_box_append(GTK_BOX(spotBox), spotLess);
    gtk_box_append(GTK_BOX(spotBox), spotMore);
    gtk_box_append(GTK_BOX(spotBox), spotClose);
    gtk_box_append(GTK_BOX(controls), spotBox);

    magBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    magLabel = GTK_LABEL(gtk_label_new(""));
    gtk_box_append(GTK_BOX(magBox), GTK_WIDGET(magLabel));
    GtkWidget* magLess = smallButton("−", _("Less zoom"));
    GtkWidget* magMore = smallButton("+", _("More zoom"));
    GtkWidget* magClose = smallButton("✕", _("Close the magnifier"));
    gtk_box_append(GTK_BOX(magBox), magLess);
    gtk_box_append(GTK_BOX(magBox), magMore);
    gtk_box_append(GTK_BOX(magBox), magClose);
    gtk_box_append(GTK_BOX(controls), magBox);

    g_signal_connect_swapped(spotLess, "clicked", G_CALLBACK(+[](ClassroomOverlays* self) {
                                 self->spotRadius = std::max(60.0, self->spotRadius / 1.2);
                                 gtk_widget_queue_draw(self->spotlight);
                             }),
                             this);
    g_signal_connect_swapped(spotMore, "clicked", G_CALLBACK(+[](ClassroomOverlays* self) {
                                 self->spotRadius = std::min(600.0, self->spotRadius * 1.2);
                                 gtk_widget_queue_draw(self->spotlight);
                             }),
                             this);
    g_signal_connect_swapped(spotClose, "clicked", G_CALLBACK(+[](ClassroomOverlays* self) {
                                 self->ctrl->getActionDatabase()->fireChangeActionState(Action::SPOTLIGHT, false);
                             }),
                             this);
    g_signal_connect_swapped(magLess, "clicked", G_CALLBACK(+[](ClassroomOverlays* self) {
                                 self->magZoom = std::max(1.5, self->magZoom - 0.5);
                                 self->updateControls();
                             }),
                             this);
    g_signal_connect_swapped(magMore, "clicked", G_CALLBACK(+[](ClassroomOverlays* self) {
                                 self->magZoom = std::min(5.0, self->magZoom + 0.5);
                                 self->updateControls();
                             }),
                             this);
    g_signal_connect_swapped(magClose, "clicked", G_CALLBACK(+[](ClassroomOverlays* self) {
                                 self->ctrl->getActionDatabase()->fireChangeActionState(Action::MAGNIFIER, false);
                             }),
                             this);
    gtk_overlay_add_overlay(overlay, controls);
    gtk_widget_show_all(controls);
    gtk_widget_hide(controls);
}

void ClassroomOverlays::ensureTimer() {
    const bool needed = spotlight || magnifier;
    if (needed && !timer) {
        timer = g_timeout_add(30, +[](gpointer d) -> gboolean {
            static_cast<ClassroomOverlays*>(d)->tick();
            return G_SOURCE_CONTINUE;
        },
                              this);
    } else if (!needed && timer) {
        g_source_remove(timer);
        timer = 0;
    }
}

auto ClassroomOverlays::pointer(double& x, double& y) const -> bool {
    GdkWindow* win = gtk_widget_get_window(GTK_WIDGET(overlay));
    if (!win) {
        return false;
    }
    GdkDevice* dev = gdk_seat_get_pointer(gdk_display_get_default_seat(gtk_widget_get_display(GTK_WIDGET(overlay))));
    double dx = 0, dy = 0;
    gdk_window_get_device_position_double(win, dev, &dx, &dy, nullptr);
    if (!gtk_widget_get_has_window(GTK_WIDGET(overlay))) {
        GtkAllocation a;
        gtk_widget_get_allocation(GTK_WIDGET(overlay), &a);
        dx -= a.x;
        dy -= a.y;
    }
    x = dx;
    y = dy;
    const int w = gtk_widget_get_allocated_width(GTK_WIDGET(overlay));
    const int h = gtk_widget_get_allocated_height(GTK_WIDGET(overlay));
    return x >= 0 && y >= 0 && x < w && y < h;
}

void ClassroomOverlays::tick() {
    double x, y;
    if (!pointer(x, y)) {
        return;  // keep the last position while the pen is outside
    }
    const bool moved = std::abs(x - px) > 0.5 || std::abs(y - py) > 0.5;
    px = x;
    py = y;
    if (spotlight && moved) {
        gtk_widget_queue_draw(spotlight);
    }
    if (magnifier) {
        gtk_widget_queue_draw(magnifier);  // also when only the page changes (writing under the lens)
    }
}

void ClassroomOverlays::updateControls() {
    gtk_widget_set_visible(spotBox, spotlight != nullptr);
    gtk_widget_set_visible(magBox, magnifier != nullptr);
    gtk_widget_set_visible(controls, spotlight != nullptr || magnifier != nullptr);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s ×%.1f", _("Magnifier"), magZoom);
    gtk_label_set_text(magLabel, buf);
    // The bar stays on top of the other overlays
    if (gtk_widget_get_visible(controls)) {
        gtk_overlay_reorder_overlay(overlay, controls, -1);
    }
}

// ------------------------------------------------------------------------------------------------ Curtain

void ClassroomOverlays::setCurtain(bool on) {
    if (on == (curtain != nullptr)) {
        return;
    }
    if (!on) {
        gtk_widget_destroy(curtain);
        curtain = nullptr;
        return;
    }
    curtain = gtk_drawing_area_new();
    gtk_widget_set_halign(curtain, GTK_ALIGN_FILL);
    gtk_widget_set_valign(curtain, GTK_ALIGN_END);
    // At first it covers the whole page area: drag its top edge down to reveal
    curtainHeight = std::max(GRIP, gtk_widget_get_allocated_height(GTK_WIDGET(overlay)));
    gtk_widget_set_size_request(curtain, -1, curtainHeight);
    gtk_widget_add_events(curtain, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK |
                                           GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    gtk_widget_set_tooltip_text(curtain, _("Drag to reveal or cover. Double click: open or close completely."));
    g_signal_connect(curtain, "draw", G_CALLBACK(drawCurtain), this);

    g_signal_connect(curtain, "button-press-event",
                     G_CALLBACK(+[](GtkWidget* w, GdkEventButton* ev, ClassroomOverlays* self) -> gboolean {
                         const int width = gtk_widget_get_allocated_width(w);
                         if (ev->button == 1 && ev->y < GRIP && ev->x > width - GRIP - 6) {
                             // the ✕ of the grip
                             self->ctrl->getActionDatabase()->fireChangeActionState(Action::SCREEN_SHADE, false);
                             return true;
                         }
                         const int full = gtk_widget_get_allocated_height(GTK_WIDGET(self->overlay));
                         if (ev->type == GDK_2BUTTON_PRESS) {
                             self->curtainHeight = self->curtainHeight > GRIP ? GRIP : full;
                             gtk_widget_set_size_request(w, -1, self->curtainHeight);
                             return true;
                         }
                         self->dragging = true;
                         self->dragStartY = ev->y_root;
                         self->dragStartHeight = self->curtainHeight;
                         return true;
                     }),
                     this);
    g_signal_connect(curtain, "motion-notify-event",
                     G_CALLBACK(+[](GtkWidget* w, GdkEventMotion* ev, ClassroomOverlays* self) -> gboolean {
                         if (!self->dragging) {
                             return false;
                         }
                         const int full = gtk_widget_get_allocated_height(GTK_WIDGET(self->overlay));
                         self->curtainHeight = std::clamp(
                                 self->dragStartHeight - static_cast<int>(ev->y_root - self->dragStartY), GRIP, full);
                         gtk_widget_set_size_request(w, -1, self->curtainHeight);
                         return true;
                     }),
                     this);
    g_signal_connect(curtain, "button-release-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventButton*, ClassroomOverlays* self) -> gboolean {
                         self->dragging = false;
                         return true;
                     }),
                     this);
    // The mouse wheel also moves it, one line at a time
    g_signal_connect(curtain, "scroll-event",
                     G_CALLBACK(+[](GtkWidget* w, GdkEventScroll* ev, ClassroomOverlays* self) -> gboolean {
                         double dy = 0;
                         if (ev->direction == GDK_SCROLL_DOWN) {
                             dy = 1;
                         } else if (ev->direction == GDK_SCROLL_UP) {
                             dy = -1;
                         } else if (ev->direction == GDK_SCROLL_SMOOTH) {
                             dy = ev->delta_y;
                         }
                         const int full = gtk_widget_get_allocated_height(GTK_WIDGET(self->overlay));
                         self->curtainHeight =
                                 std::clamp(self->curtainHeight - static_cast<int>(dy * 40), GRIP, full);
                         gtk_widget_set_size_request(w, -1, self->curtainHeight);
                         return true;
                     }),
                     this);

    gtk_overlay_add_overlay(overlay, curtain);
    gtk_widget_show(curtain);
    updateControls();
}

auto ClassroomOverlays::drawCurtain(GtkWidget* w, cairo_t* cr, ClassroomOverlays*) -> gboolean {
    const double W = gtk_widget_get_allocated_width(w);
    const double H = gtk_widget_get_allocated_height(w);
    // The cloth
    cairo_pattern_t* grad = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(grad, 0, 0.20, 0.24, 0.30);
    cairo_pattern_add_color_stop_rgb(grad, 1, 0.13, 0.15, 0.19);
    cairo_set_source(cr, grad);
    cairo_paint(cr);
    cairo_pattern_destroy(grad);
    // The grip at the top edge
    cairo_set_source_rgb(cr, 0.95, 0.62, 0.15);
    cairo_rectangle(cr, 0, 0, W, 4);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.55);
    for (int i = -1; i <= 1; ++i) {
        roundedRect(cr, W / 2 - 22, 13 + i * 5, 44, 2.4, 1.2);
        cairo_fill(cr);
    }
    // The text and the ✕
    PangoLayout* layout = gtk_widget_create_pango_layout(w, _("Curtain · drag to reveal"));
    int tw, th;
    pango_layout_get_pixel_size(layout, &tw, &th);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.7);
    cairo_move_to(cr, 12, (GRIP - th) / 2.0 + 2);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.85);
    cairo_set_line_width(cr, 2);
    const double cx = W - GRIP / 2.0 - 4;
    const double cy = GRIP / 2.0 + 2;
    cairo_move_to(cr, cx - 6, cy - 6);
    cairo_line_to(cr, cx + 6, cy + 6);
    cairo_move_to(cr, cx + 6, cy - 6);
    cairo_line_to(cr, cx - 6, cy + 6);
    cairo_stroke(cr);
    return true;
}

// ------------------------------------------------------------------------------------------------ Spotlight

void ClassroomOverlays::setSpotlight(bool on) {
    if (on == (spotlight != nullptr)) {
        return;
    }
    if (!on) {
        gtk_widget_destroy(spotlight);
        spotlight = nullptr;
    } else {
        spotlight = gtk_drawing_area_new();
        g_signal_connect(spotlight, "draw", G_CALLBACK(drawSpotlight), this);
        gtk_overlay_add_overlay(overlay, spotlight);
        gtk_overlay_set_overlay_pass_through(overlay, spotlight, true);  // the pen writes through it
        gtk_widget_show(spotlight);
        pointer(px, py);
    }
    ensureTimer();
    updateControls();
}

auto ClassroomOverlays::drawSpotlight(GtkWidget*, cairo_t* cr, ClassroomOverlays* self) -> gboolean {
    cairo_push_group(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.78);
    cairo_paint(cr);
    if (self->px >= 0) {
        // A soft-edged hole around the pen
        const double r = self->spotRadius;
        cairo_pattern_t* hole = cairo_pattern_create_radial(self->px, self->py, r * 0.82, self->px, self->py, r);
        cairo_pattern_add_color_stop_rgba(hole, 0, 0, 0, 0, 1);
        cairo_pattern_add_color_stop_rgba(hole, 1, 0, 0, 0, 0);
        cairo_set_operator(cr, CAIRO_OPERATOR_DEST_OUT);
        cairo_set_source(cr, hole);
        cairo_arc(cr, self->px, self->py, r, 0, 2 * M_PI);
        cairo_fill(cr);
        cairo_pattern_destroy(hole);
    }
    cairo_pop_group_to_source(cr);
    cairo_paint(cr);
    return true;
}

// ------------------------------------------------------------------------------------------------ Magnifier

void ClassroomOverlays::setMagnifier(bool on) {
    if (on == (magnifier != nullptr)) {
        return;
    }
    if (!on) {
        gtk_widget_destroy(magnifier);
        magnifier = nullptr;
    } else {
        magnifier = gtk_drawing_area_new();
        g_signal_connect(magnifier, "draw", G_CALLBACK(drawMagnifier), this);
        gtk_overlay_add_overlay(overlay, magnifier);
        gtk_overlay_set_overlay_pass_through(overlay, magnifier, true);
        gtk_widget_show(magnifier);
        pointer(px, py);
    }
    ensureTimer();
    updateControls();
}

auto ClassroomOverlays::drawMagnifier(GtkWidget*, cairo_t* cr, ClassroomOverlays* self) -> gboolean {
    if (self->px < 0) {
        return true;
    }
    const double r = self->magRadius;
    const double z = self->magZoom;
    // The lens sits above-right of the pen, so that the hand does not hide it, but shows what is under the pen
    const double cx = self->px + r * 0.75;
    const double cy = self->py - r * 0.75;

    cairo_save(cr);
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    cairo_clip(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    // Page content around the pen, enlarged: the pen position goes to the center of the lens
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, z, z);
    cairo_translate(cr, -self->px, -self->py);
    gtk_widget_draw(self->canvas, cr);
    cairo_restore(cr);

    // Frame and a small cross at the center
    cairo_set_line_width(cr, 4);
    cairo_set_source_rgba(cr, 0.15, 0.15, 0.18, 0.9);
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1.5);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.9);
    cairo_arc(cr, cx, cy, r - 3, 0, 2 * M_PI);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 0.85, 0.15, 0.15, 0.7);
    cairo_set_line_width(cr, 1);
    cairo_move_to(cr, cx - 6, cy);
    cairo_line_to(cr, cx + 6, cy);
    cairo_move_to(cr, cx, cy - 6);
    cairo_line_to(cr, cx, cy + 6);
    cairo_stroke(cr);
    return true;
}

}  // namespace xoj::aula
