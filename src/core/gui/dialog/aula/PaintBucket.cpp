#include "PaintBucket.h"

#include <cmath>   // for M_PI
#include <memory>  // for make_unique

#include "control/Control.h"                 // for Control
#include "control/actions/ActionDatabase.h"  // for ActionDatabase
#include "enums/Action.enum.h"               // for Action
#include "gui/Layout.h"                      // for Layout
#include "gui/MainWindow.h"                  // for MainWindow
#include "gui/PageView.h"                    // for XojPageView
#include "gui/XournalView.h"                 // for XournalView
#include "gui/widgets/XournalWidget.h"       // for GtkXournal
#include "model/Document.h"                  // for Document
#include "model/Layer.h"                     // for Layer
#include "model/Stroke.h"                    // for Stroke
#include "model/XojPage.h"                   // for XojPage
#include "undo/AddUndoAction.h"              // for AddUndoAction
#include "undo/UndoRedoHandler.h"            // for UndoRedoHandler
#include "util/gtk4_helper.h"                // for gtk_box_append
#include "util/i18n.h"                       // for _

namespace xoj::aula {

namespace {
PaintBucket* instance = nullptr;

/// A cursor with a paint bucket pouring a drop of the fill color; the hot spot is the tip of the drop
auto makeCursor(GtkWidget* w, Color color) -> GdkCursor* {
    const int size = 32;
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    cairo_t* cr = cairo_create(s);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    // The bucket, tilted
    cairo_translate(cr, 17, 14);
    cairo_rotate(cr, -0.6);
    cairo_rectangle(cr, -7, -6, 14, 13);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.15, 0.15, 0.15);
    cairo_set_line_width(cr, 1.6);
    cairo_stroke(cr);
    cairo_arc(cr, 0, -6, 7, M_PI, 2 * M_PI);  // handle
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    cairo_identity_matrix(cr);
    // The drop, whose tip is the point that is filled
    cairo_move_to(cr, 4, 30);
    cairo_curve_to(cr, 0, 25, 3, 21, 7, 17);
    cairo_curve_to(cr, 9, 22, 10, 26, 4, 30);
    Util::cairo_set_source_rgbi(cr, color);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.15, 0.15, 0.15);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_destroy(cr);
    GdkCursor* c = gdk_cursor_new_from_surface(gtk_widget_get_display(w), s, 4, 30);
    cairo_surface_destroy(s);
    return c;
}
}  // namespace

auto PaintBucket::get(Control* ctrl) -> PaintBucket& {
    if (!instance) {
        instance = new PaintBucket(ctrl);  // lives as long as the main window
    }
    return *instance;
}

PaintBucket::PaintBucket(Control* ctrl): ctrl(ctrl) {
    overlay = ctrl->getWindow()->getCanvasOverlay();
    style.load(fill::FillStyle::defaultFile());

    // The options bar, at the top of the page area
    bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(bar, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(bar, GTK_ALIGN_START);
    gtk_widget_set_margin_top(bar, 6);
    gtk_widget_add_css_class(bar, "osd");
    gtk_widget_add_css_class(bar, "toolbar");

    gtk_box_append(GTK_BOX(bar), gtk_label_new(_("Paint bucket")));
    patternCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    for (int i = 0; i < fill::PATTERN_COUNT; ++i) {
        gtk_combo_box_text_append_text(patternCombo, fill::patternName(static_cast<fill::Pattern>(i)));
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(patternCombo), static_cast<int>(style.pattern));
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(patternCombo));

    colorButton = GTK_COLOR_BUTTON(gtk_color_button_new());
    GdkRGBA rgba = Util::rgb_to_GdkRGBA(style.color);
    gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(colorButton), &rgba);
    gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(colorButton), false);
    gtk_widget_set_tooltip_text(GTK_WIDGET(colorButton), _("Color of the fill"));
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(colorButton));

    gtk_box_append(GTK_BOX(bar), gtk_label_new(_("Opacity")));
    opacityScale = GTK_RANGE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 5, 100, 5));
    gtk_range_set_value(opacityScale, style.opacity * 100);
    gtk_scale_set_value_pos(GTK_SCALE(opacityScale), GTK_POS_RIGHT);
    gtk_scale_set_digits(GTK_SCALE(opacityScale), 0);
    gtk_widget_set_size_request(GTK_WIDGET(opacityScale), 110, -1);
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(opacityScale));

    gtk_box_append(GTK_BOX(bar), gtk_label_new(_("Spacing (mm)")));
    spacingSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(0.5, 15, 0.5));
    gtk_spin_button_set_value(spacingSpin, style.spacing * 25.4 / 72);
    gtk_widget_set_tooltip_text(GTK_WIDGET(spacingSpin), _("Distance between the lines or the dots of the pattern"));
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(spacingSpin));

    mixCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Mix like paint")));
    gtk_check_button_set_active(mixCheck, style.mix);
    gtk_widget_set_tooltip_text(GTK_WIDGET(mixCheck),
                                _("Colors laid on top of each other mix like paint (yellow + cyan = green) instead of "
                                  "covering each other"));
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(mixCheck));

    gtk_box_append(GTK_BOX(bar), gtk_label_new(_("Close gaps")));
    gapSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(0, 20, 1));
    gtk_spin_button_set_value(gapSpin, style.gapPx);
    gtk_widget_set_tooltip_text(GTK_WIDGET(gapSpin),
                                _("Openings in the outline up to this size (screen pixels) count as closed"));
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(gapSpin));

    GtkWidget* close = gtk_button_new_with_label("✕");
    gtk_button_set_relief(GTK_BUTTON(close), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(close, _("Leave the paint bucket (Esc)"));
    gtk_box_append(GTK_BOX(bar), close);

    message = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_halign(GTK_WIDGET(message), GTK_ALIGN_CENTER);

    GtkWidget* column = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_box_append(GTK_BOX(column), bar);
    gtk_box_append(GTK_BOX(column), GTK_WIDGET(message));
    gtk_widget_set_halign(column, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(column, GTK_ALIGN_START);
    bar = column;  // the whole thing is shown and hidden together
    gtk_overlay_add_overlay(overlay, bar);
    gtk_widget_show_all(bar);
    gtk_widget_hide(bar);

    auto onChange = +[](GtkWidget*, PaintBucket* self) {
        self->readControls();
        self->updateCursor();
    };
    g_signal_connect(patternCombo, "changed", G_CALLBACK(onChange), this);
    g_signal_connect(colorButton, "color-set", G_CALLBACK(onChange), this);
    g_signal_connect(opacityScale, "value-changed", G_CALLBACK(onChange), this);
    g_signal_connect(spacingSpin, "value-changed", G_CALLBACK(onChange), this);
    g_signal_connect(gapSpin, "value-changed", G_CALLBACK(onChange), this);
    g_signal_connect(mixCheck, "toggled", G_CALLBACK(onChange), this);
    g_signal_connect_swapped(close, "clicked", G_CALLBACK(+[](PaintBucket* self) {
                                 self->ctrl->getActionDatabase()->fireChangeActionState(Action::PAINT_BUCKET, false);
                             }),
                             this);
}

void PaintBucket::readControls() {
    style.pattern = static_cast<fill::Pattern>(std::max(0, gtk_combo_box_get_active(GTK_COMBO_BOX(patternCombo))));
    GdkRGBA rgba;
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(colorButton), &rgba);
    style.color = Util::GdkRGBA_to_argb(rgba);
    style.opacity = gtk_range_get_value(opacityScale) / 100;
    style.spacing = gtk_spin_button_get_value(spacingSpin) * 72 / 25.4;
    style.gapPx = gtk_spin_button_get_value(gapSpin);
    style.mix = gtk_check_button_get_active(mixCheck);
    gtk_widget_set_sensitive(GTK_WIDGET(spacingSpin), style.pattern != fill::Pattern::Solid);
    style.save(fill::FillStyle::defaultFile());
}

void PaintBucket::setMessage(const char* text, bool error) {
    gchar* esc = g_markup_escape_text(text, -1);
    gchar* markup = g_strdup_printf("<span background='%s' foreground='white'> %s </span>",
                                    error ? "#b3261e" : "#2b2f36", esc);
    gtk_label_set_markup(message, markup);
    g_free(markup);
    g_free(esc);
}

void PaintBucket::updateCursor() {
    if (capture && gtk_widget_get_window(capture)) {
        GdkCursor* c = makeCursor(capture, style.color);
        gdk_window_set_cursor(gtk_widget_get_window(capture), c);
        g_object_unref(c);
    }
}

void PaintBucket::setActive(bool on) {
    if (on == (capture != nullptr)) {
        return;
    }
    if (!on) {
        gtk_widget_destroy(capture);
        capture = nullptr;
        gtk_widget_hide(bar);
        return;
    }
    // Leave a text box or a selection being edited, so that the fill goes in the page
    ctrl->getWindow()->getXournal()->clearSelection();

    capture = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(capture), false);
    gtk_widget_set_can_focus(capture, true);
    gtk_widget_add_events(capture, GDK_BUTTON_PRESS_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK |
                                           GDK_KEY_PRESS_MASK);
    g_signal_connect(capture, "button-press-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventButton* ev, PaintBucket* self) -> gboolean {
                         if (ev->type == GDK_BUTTON_PRESS && ev->button == 1) {
                             self->fillAt(ev->x, ev->y);
                         }
                         return true;
                     }),
                     this);
    g_signal_connect(capture, "scroll-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventScroll* ev, PaintBucket* self) -> gboolean {
                         self->scroll(ev);
                         return true;
                     }),
                     this);
    g_signal_connect(capture, "key-press-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventKey* ev, PaintBucket* self) -> gboolean {
                         if (ev->keyval == GDK_KEY_Escape) {
                             self->ctrl->getActionDatabase()->fireChangeActionState(Action::PAINT_BUCKET, false);
                             return true;
                         }
                         return false;
                     }),
                     this);
    g_signal_connect_swapped(capture, "realize", G_CALLBACK(+[](PaintBucket* self) { self->updateCursor(); }), this);
    gtk_overlay_add_overlay(overlay, capture);
    gtk_widget_show(capture);

    gtk_widget_show_all(bar);
    gtk_overlay_reorder_overlay(overlay, bar, -1);
    readControls();
    setMessage(_("Click inside a closed region to fill it · Ctrl+Z undoes · Esc leaves"));
    gtk_widget_grab_focus(capture);
}

void PaintBucket::scroll(GdkEventScroll* ev) {
    // The page keeps scrolling under the bucket
    auto* xournal = GTK_XOURNAL(ctrl->getWindow()->getXournal()->getWidget());
    GtkAdjustment* v = xournal->vadjustment;
    GtkAdjustment* h = xournal->hadjustment;
    double dx = 0, dy = 0;
    switch (ev->direction) {
        case GDK_SCROLL_UP:
            dy = -1;
            break;
        case GDK_SCROLL_DOWN:
            dy = 1;
            break;
        case GDK_SCROLL_LEFT:
            dx = -1;
            break;
        case GDK_SCROLL_RIGHT:
            dx = 1;
            break;
        case GDK_SCROLL_SMOOTH:
            dx = ev->delta_x;
            dy = ev->delta_y;
            break;
        default:
            break;
    }
    if (ev->state & GDK_SHIFT_MASK) {
        std::swap(dx, dy);
    }
    gtk_adjustment_set_value(v, gtk_adjustment_get_value(v) + dy * 60);
    gtk_adjustment_set_value(h, gtk_adjustment_get_value(h) + dx * 60);
}

void PaintBucket::fillAt(double x, double y) {
    gtk_widget_grab_focus(capture);
    XournalView* xv = ctrl->getWindow()->getXournal();
    GtkWidget* xw = xv->getWidget();
    int wx = 0, wy = 0;
    if (!gtk_widget_translate_coordinates(capture, xw, static_cast<int>(x), static_cast<int>(y), &wx, &wy)) {
        return;
    }
    auto* gx = GTK_XOURNAL(xw);
    const int rx = wx + static_cast<int>(gtk_adjustment_get_value(gx->hadjustment));
    const int ry = wy + static_cast<int>(gtk_adjustment_get_value(gx->vadjustment));
    XojPageView* view = xv->getLayout()->getPageViewAt(rx, ry);
    if (!view) {
        setMessage(_("Click on a page"), true);
        return;
    }
    const auto pos = view->getPixelPosition();
    const double zoom = view->getZoom();
    const Point p((rx - pos.x) / zoom, (ry - pos.y) / zoom);

    PageRef page = view->getPage();
    Document* doc = ctrl->getDocument();
    doc->lock();
    std::vector<const Stroke*> walls;
    for (const auto* layer: page->getLayersView()) {
        if (!layer->isVisible()) {
            continue;
        }
        for (const auto* e: layer->getElementsView()) {
            if (e->getType() == ELEMENT_STROKE) {
                walls.push_back(static_cast<const Stroke*>(e));
            }
        }
    }
    fill::RegionError err;
    auto region = fill::findRegion(walls, page->getWidth(), page->getHeight(), p, style.gapPx / zoom, err);
    doc->unlock();

    if (!region) {
        setMessage(err == fill::RegionError::OnLine ? _("That is a line: click inside the region") :
                                                       _("There is no region to fill there"),
                   true);
        return;
    }

    // Below the other elements of the layer, so that the lines stay on top
    ElementPtr element = fill::makeFill(*region, style);
    Element* raw = element.get();
    doc->lock();
    Layer* layer = page->getSelectedLayer();
    // Above the earlier fills (and pictures at the bottom), below the lines
    Element::Index insertAt = 0;
    for (const auto* e: layer->getElementsView()) {
        const bool isFill = e->getType() == ELEMENT_IMAGE ||
                            (e->getType() == ELEMENT_STROKE && fill::isBucketFill(*static_cast<const Stroke*>(e)));
        if (!isFill) {
            break;
        }
        insertAt++;
    }
    auto undo = std::make_unique<AddUndoAction>(page, false);
    undo->addElement(layer, raw, insertAt);
    layer->insertElement(std::move(element), insertAt);
    doc->unlock();
    ctrl->getUndoRedoHandler()->addUndoAction(std::move(undo));
    Range rg(raw->getBoundingBox());
    page->fireRangeChanged(rg);
    setMessage(_("Filled · click another region, Ctrl+Z to undo, Esc to leave"));
}

}  // namespace xoj::aula
