#include "InkReplayWindow.h"

#include <algorithm>  // for min, max
#include <cmath>      // for hypot

#include "control/Control.h"     // for Control
#include "model/Document.h"      // for Document
#include "model/Layer.h"         // for Layer
#include "model/Stroke.h"        // for Stroke
#include "model/XojPage.h"       // for XojPage
#include "util/ElementRange.h"   // for LayerRangeVector
#include "util/gtk4_helper.h"    // for gtk_box_append
#include "util/i18n.h"           // for _
#include "view/DocumentView.h"   // for DocumentView
#include "view/View.h"           // for ElementView, Context

namespace xoj::aula {

namespace {
/// Writing speed at 1×, in points per second (a hand writes some 5 to 8 cm per second)
constexpr double SPEED = 220;
constexpr double PAUSE_BETWEEN_STROKES = 0.06;
constexpr double PAUSE_AFTER_BLOCK = 0.35;  ///< after a text, an image or a formula

auto strokeLength(const Stroke& s) -> double {
    const auto& pts = s.getPointVector();
    double l = 0;
    for (size_t i = 1; i < pts.size(); ++i) {
        l += std::hypot(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y);
    }
    return l;
}

void drawElement(cairo_t* cr, const Element& e, cairo_operator_t highlighter) {
    xoj::view::Context ctx{cr, xoj::view::NORMAL_NON_AUDIO, xoj::view::SHOW_CURRENT_EDITING, xoj::view::NORMAL_COLOR,
                           highlighter};
    xoj::view::ElementView::createFromElement(&e)->draw(ctx);
}

/// The beginning of a stroke, up to the given length
auto partialStroke(const Stroke& s, double length) -> std::unique_ptr<Stroke> {
    auto copy = std::unique_ptr<Stroke>(static_cast<Stroke*>(s.clone().release()));
    const auto& pts = s.getPointVector();
    std::vector<Point> part;
    part.reserve(pts.size());
    double l = 0;
    part.push_back(pts.front());
    for (size_t i = 1; i < pts.size(); ++i) {
        const double seg = std::hypot(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y);
        if (l + seg >= length) {
            const double t = seg > 0 ? (length - l) / seg : 0;
            Point p = pts[i - 1];
            p.x += t * (pts[i].x - pts[i - 1].x);
            p.y += t * (pts[i].y - pts[i - 1].y);
            part.push_back(p);
            break;
        }
        l += seg;
        part.push_back(pts[i]);
    }
    if (part.size() < 2) {
        part.push_back(part.front());
    }
    copy->setPointVector(std::move(part));
    return copy;
}
}  // namespace

auto InkReplayWindow::strokeDuration(double lengthPt) -> double { return lengthPt / SPEED; }

void InkReplayWindow::show(Control* ctrl) {
    PageRef page = ctrl->getCurrentPage();
    if (!page) {
        return;
    }
    new InkReplayWindow(ctrl, page);  // deletes itself when closed
}

InkReplayWindow::InkReplayWindow(Control* ctrl, PageRef p): page(std::move(p)) {
    // Copy the elements, so that the replay does not depend on later changes of the page
    Document* doc = ctrl->getDocument();
    doc->lock();
    for (const auto* layer: page->getLayersView()) {
        if (!layer->isVisible()) {
            continue;
        }
        for (const auto* e: layer->getElementsView()) {
            elements.push_back(e->clone());
            lengths.push_back(e->getType() == ELEMENT_STROKE ? strokeLength(*static_cast<const Stroke*>(e)) : 0);
        }
    }
    doc->unlock();

    window = GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL));
    gtk_window_set_title(window, _("Replay the writing"));
    gtk_window_set_transient_for(window, ctrl->getGtkWindow());
    gtk_window_set_default_size(window, 900, 700);
    g_signal_connect_swapped(window, "destroy", G_CALLBACK(+[](InkReplayWindow* self) { delete self; }), this);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window), box);

    area = gtk_drawing_area_new();
    gtk_widget_set_vexpand(area, true);
    g_signal_connect(area, "draw", G_CALLBACK(+[](GtkWidget* w, cairo_t* cr, InkReplayWindow* self) -> gboolean {
                         self->draw(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w));
                         return true;
                     }),
                     this);
    g_signal_connect_swapped(area, "size-allocate", G_CALLBACK(+[](InkReplayWindow* self) { self->invalidateCache(); }),
                             this);
    gtk_box_append(GTK_BOX(box), area);

    GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(bar), 8);
    playButton = gtk_button_new_with_label(_("Pause"));
    gtk_widget_add_css_class(playButton, "suggested-action");
    GtkWidget* restartButton = gtk_button_new_with_label(_("From the start"));
    progress = GTK_RANGE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, std::max<size_t>(elements.size(), 1), 1));
    gtk_scale_set_draw_value(GTK_SCALE(progress), false);
    gtk_widget_set_hexpand(GTK_WIDGET(progress), true);
    gtk_widget_set_tooltip_text(GTK_WIDGET(progress), _("Drag to go to any moment of the writing"));
    speedCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    for (const char* s: {"0.5", "1", "2", "4", "8"}) {
        gtk_combo_box_text_append(speedCombo, s, (std::string(s) + "×").c_str());
    }
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(speedCombo), "1");
    GtkWidget* fullscreen = gtk_button_new_with_label(_("Full screen"));
    gtk_box_append(GTK_BOX(bar), playButton);
    gtk_box_append(GTK_BOX(bar), restartButton);
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(progress));
    gtk_box_append(GTK_BOX(bar), gtk_label_new(_("Speed")));
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(speedCombo));
    gtk_box_append(GTK_BOX(bar), fullscreen);
    gtk_box_append(GTK_BOX(box), bar);

    g_signal_connect_swapped(playButton, "clicked",
                             G_CALLBACK(+[](InkReplayWindow* self) { self->setPlaying(!self->playing); }), this);
    g_signal_connect_swapped(restartButton, "clicked", G_CALLBACK(+[](InkReplayWindow* self) { self->restart(); }),
                             this);
    progressHandler = g_signal_connect_swapped(progress, "value-changed", G_CALLBACK(+[](InkReplayWindow* self) {
                                                   self->seek(static_cast<size_t>(gtk_range_get_value(self->progress)));
                                               }),
                                               this);
    g_signal_connect_swapped(fullscreen, "clicked", G_CALLBACK(+[](InkReplayWindow* self) {
                                 GdkWindow* w = gtk_widget_get_window(GTK_WIDGET(self->window));
                                 if (w && (gdk_window_get_state(w) & GDK_WINDOW_STATE_FULLSCREEN)) {
                                     gtk_window_unfullscreen(self->window);
                                 } else {
                                     gtk_window_fullscreen(self->window);
                                 }
                             }),
                             this);
    // Space: play / pause; Escape: leave full screen or close
    g_signal_connect(window, "key-press-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventKey* ev, InkReplayWindow* self) -> gboolean {
                         if (ev->keyval == GDK_KEY_space) {
                             self->setPlaying(!self->playing);
                             return true;
                         }
                         if (ev->keyval == GDK_KEY_Escape) {
                             GdkWindow* w = gtk_widget_get_window(GTK_WIDGET(self->window));
                             if (w && (gdk_window_get_state(w) & GDK_WINDOW_STATE_FULLSCREEN)) {
                                 gtk_window_unfullscreen(self->window);
                             } else {
                                 gtk_widget_destroy(GTK_WIDGET(self->window));
                             }
                             return true;
                         }
                         return false;
                     }),
                     this);

    gtk_widget_show_all(GTK_WIDGET(window));
    setPlaying(true);
}

InkReplayWindow::~InkReplayWindow() {
    if (timer) {
        g_source_remove(timer);
    }
    if (cache) {
        cairo_surface_destroy(cache);
    }
}

void InkReplayWindow::setPlaying(bool play) {
    if (play && done >= elements.size()) {
        restart();  // at the end, play starts again
    }
    playing = play;
    gtk_button_set_label(GTK_BUTTON(playButton), playing ? _("Pause") : _("Play"));
    if (playing && !timer) {
        lastTick = g_get_monotonic_time();
        timer = g_timeout_add(16, +[](gpointer d) -> gboolean {
            auto* self = static_cast<InkReplayWindow*>(d);
            const gint64 now = g_get_monotonic_time();
            const double dt = static_cast<double>(now - self->lastTick) / G_USEC_PER_SEC;
            self->lastTick = now;
            self->tick(dt);
            if (!self->playing) {
                self->timer = 0;
                return G_SOURCE_REMOVE;
            }
            return G_SOURCE_CONTINUE;
        },
                              this);
    }
}

void InkReplayWindow::restart() {
    seek(0);
}

void InkReplayWindow::seek(size_t elementIndex) {
    done = std::min(elementIndex, elements.size());
    partial = 0;
    pause = 0;
    if (done < cacheDone) {
        invalidateCache();
    }
    updateProgress();
    gtk_widget_queue_draw(area);
}

void InkReplayWindow::invalidateCache() {
    if (cache) {
        cairo_surface_destroy(cache);
        cache = nullptr;
    }
    cacheDone = 0;
}

void InkReplayWindow::updateProgress() {
    g_signal_handler_block(progress, progressHandler);
    gtk_range_set_value(progress, static_cast<double>(done));
    g_signal_handler_unblock(progress, progressHandler);
}

void InkReplayWindow::tick(double dt) {
    const gchar* id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(speedCombo));
    const double speed = id ? g_ascii_strtod(id, nullptr) : 1;
    double budget = dt * speed;  // seconds of "writing" to spend in this frame
    const size_t before = done;
    while (budget > 0 && done < elements.size()) {
        if (pause > 0) {
            const double used = std::min(pause, budget);
            pause -= used;
            budget -= used;
            continue;
        }
        const double len = lengths[done];
        if (len <= 0) {
            // a text, an image or a dot: it appears at once
            done++;
            pause = elements[done - 1]->getType() == ELEMENT_STROKE ? PAUSE_BETWEEN_STROKES : PAUSE_AFTER_BLOCK;
            continue;
        }
        const double remaining = strokeDuration(len - partial);
        if (remaining <= budget) {
            budget -= remaining;
            done++;
            partial = 0;
            pause = PAUSE_BETWEEN_STROKES;
        } else {
            partial += budget * SPEED;
            budget = 0;
        }
    }
    if (done >= elements.size()) {
        playing = false;
        gtk_button_set_label(GTK_BUTTON(playButton), _("Play again"));
    }
    if (done != before) {
        updateProgress();
    }
    gtk_widget_queue_draw(area);
}

void InkReplayWindow::draw(cairo_t* cr, int width, int height) {
    const double pw = page->getWidth();
    const double ph = page->getHeight();
    if (!cache || cacheW != width || cacheH != height) {
        invalidateCache();
        cacheW = width;
        cacheH = height;
        cache = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
        scale = std::min((width - 20) / pw, (height - 20) / ph);
        offX = (width - pw * scale) / 2;
        offY = (height - ph * scale) / 2;
        cairo_t* c = cairo_create(cache);
        cairo_set_source_rgb(c, 0.25, 0.25, 0.27);
        cairo_paint(c);
        cairo_translate(c, offX, offY);
        cairo_scale(c, scale, scale);
        DocumentView view;
        view.drawLayersOfPage(LayerRangeVector{}, page, c, true);  // only the background
        cairo_destroy(c);
    }
    // Add the elements finished since the cache was made
    if (cacheDone < done) {
        cairo_t* c = cairo_create(cache);
        cairo_translate(c, offX, offY);
        cairo_scale(c, scale, scale);
        for (size_t i = cacheDone; i < done; ++i) {
            drawElement(c, *elements[i], page->getHighlighterOperator());
        }
        cairo_destroy(c);
        cacheDone = done;
    }
    cairo_set_source_surface(cr, cache, 0, 0);
    cairo_paint(cr);

    // The stroke being drawn
    if (done < elements.size() && partial > 0 && elements[done]->getType() == ELEMENT_STROKE) {
        cairo_save(cr);
        cairo_translate(cr, offX, offY);
        cairo_scale(cr, scale, scale);
        auto part = partialStroke(*static_cast<const Stroke*>(elements[done].get()), partial);
        drawElement(cr, *part, page->getHighlighterOperator());
        cairo_restore(cr);
    }
}

}  // namespace xoj::aula
