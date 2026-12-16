#include "CalculusWindow.h"

#include <algorithm>  // for clamp
#include <cmath>      // for isfinite

#include "control/Control.h"                   // for Control
#include "control/aula/InsertElements.h"       // for insertAsSelection
#include "control/tools/EndpointSnapping.h"    // for formatNumber
#include "gui/dialog/aula/GraphDrawingView.h"  // for drawGraphDrawing
#include "util/gtk4_helper.h"                  // for gtk_box_append
#include "util/i18n.h"                         // for _

namespace xoj::aula {

using calculus::RiemannMethod;

namespace {
auto label(const char* text) -> GtkWidget* {
    GtkWidget* l = gtk_label_new(text);
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    return l;
}

auto entry(const std::string& text, int width, const char* placeholder = nullptr) -> GtkEntry* {
    GtkEntry* e = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_text(e, text.c_str());
    gtk_entry_set_width_chars(e, width);
    if (placeholder) {
        gtk_entry_set_placeholder_text(e, placeholder);
    }
    return e;
}

auto number(double v) -> std::string { return xoj::snapping::formatNumber(v, std::abs(v - std::round(v)) < 1e-9 ? 0 : 2); }

/// Seconds of a whole animation at speed 1
constexpr double DURATION = 10;
}  // namespace

void CalculusWindow::show(Control* ctrl, const GraphSpec& spec) {
    new CalculusWindow(ctrl, spec);  // deletes itself when closed
}

CalculusWindow::CalculusWindow(Control* ctrl, const GraphSpec& s): ctrl(ctrl), spec(s) {
    std::string fn = "x^2";
    for (const auto& line: spec.functions) {
        std::string t = line;
        if (auto eq = t.find('='); eq != std::string::npos) {
            t = t.substr(eq + 1);
        }
        if (t.find_first_not_of(" \t") != std::string::npos) {
            fn = t.substr(t.find_first_not_of(" \t"));
            break;
        }
    }
    // Good default limits for the integral: inside the window
    a = spec.xMin + (spec.xMax - spec.xMin) * 0.5;
    b = spec.xMin + (spec.xMax - spec.xMin) * 0.9;
    x0 = spec.xMin + (spec.xMax - spec.xMin) * 0.6;

    window = GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL));
    gtk_window_set_title(window, _("Derivative and integral"));
    gtk_window_set_transient_for(window, ctrl->getGtkWindow());
    gtk_window_set_default_size(window, 980, 720);
    g_signal_connect_swapped(window, "destroy", G_CALLBACK(+[](CalculusWindow* self) { delete self; }), this);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_container_add(GTK_CONTAINER(window), box);

    // Function and window
    GtkWidget* top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_append(GTK_BOX(top), label("f(x) ="));
    functionEntry = entry(fn, 18);
    gtk_box_append(GTK_BOX(top), GTK_WIDGET(functionEntry));
    gtk_box_append(GTK_BOX(top), label(_("x from")));
    xMinEntry = entry(number(spec.xMin), 6);
    gtk_box_append(GTK_BOX(top), GTK_WIDGET(xMinEntry));
    gtk_box_append(GTK_BOX(top), label(_("to")));
    xMaxEntry = entry(number(spec.xMax), 6);
    gtk_box_append(GTK_BOX(top), GTK_WIDGET(xMaxEntry));
    gtk_box_append(GTK_BOX(top), label(_("y from")));
    yMinEntry = entry(spec.yMin ? number(*spec.yMin) : "", 6, _("auto"));
    gtk_box_append(GTK_BOX(top), GTK_WIDGET(yMinEntry));
    gtk_box_append(GTK_BOX(top), label(_("to")));
    yMaxEntry = entry(spec.yMax ? number(*spec.yMax) : "", 6, _("auto"));
    gtk_box_append(GTK_BOX(top), GTK_WIDGET(yMaxEntry));
    gtk_box_append(GTK_BOX(box), top);

    // Modes
    stack = GTK_STACK(gtk_stack_new());
    gtk_stack_set_transition_type(stack, GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    GtkWidget* switcher = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher), stack);
    gtk_widget_set_halign(switcher, GTK_ALIGN_CENTER);

    GtkWidget* der = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    tangentRadio = GTK_TOGGLE_BUTTON(gtk_radio_button_new_with_label(nullptr, _("Tangent line along the curve")));
    secantRadio = GTK_TOGGLE_BUTTON(gtk_radio_button_new_with_label_from_widget(
            GTK_RADIO_BUTTON(tangentRadio), _("From the secant to the tangent (h → 0) at x₀ =")));
    x0Entry = entry(number(x0), 5);
    traceCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Draw the graph of f′(x)")));
    gtk_check_button_set_active(traceCheck, true);
    gtk_box_append(GTK_BOX(der), GTK_WIDGET(tangentRadio));
    gtk_box_append(GTK_BOX(der), GTK_WIDGET(traceCheck));
    gtk_box_append(GTK_BOX(der), GTK_WIDGET(secantRadio));
    gtk_box_append(GTK_BOX(der), GTK_WIDGET(x0Entry));
    gtk_stack_add_titled(stack, der, "derivative", _("Derivative"));

    GtkWidget* integ = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_append(GTK_BOX(integ), label(_("from a =")));
    aEntry = entry(number(a), 5);
    gtk_box_append(GTK_BOX(integ), GTK_WIDGET(aEntry));
    gtk_box_append(GTK_BOX(integ), label(_("to b =")));
    bEntry = entry(number(b), 5);
    gtk_box_append(GTK_BOX(integ), GTK_WIDGET(bEntry));
    areaRadio = GTK_TOGGLE_BUTTON(gtk_radio_button_new_with_label(nullptr, _("Area under the curve")));
    riemannRadio = GTK_TOGGLE_BUTTON(
            gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(areaRadio), _("Riemann sums")));
    methodCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_combo_box_text_append_text(methodCombo, _("left"));
    gtk_combo_box_text_append_text(methodCombo, _("right"));
    gtk_combo_box_text_append_text(methodCombo, _("midpoint"));
    gtk_combo_box_text_append_text(methodCombo, _("trapezoids"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(methodCombo), 0);
    gtk_box_append(GTK_BOX(integ), GTK_WIDGET(areaRadio));
    gtk_box_append(GTK_BOX(integ), GTK_WIDGET(riemannRadio));
    gtk_box_append(GTK_BOX(integ), GTK_WIDGET(methodCombo));
    gtk_stack_add_titled(stack, integ, "integral", _("Integral"));

    gtk_box_append(GTK_BOX(box), switcher);
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(stack));

    area = gtk_drawing_area_new();
    gtk_widget_set_vexpand(area, true);
    gtk_widget_set_size_request(area, 600, 420);
    g_signal_connect(area, "draw", G_CALLBACK(+[](GtkWidget* w, cairo_t* cr, CalculusWindow* self) -> gboolean {
                         if (self->base) {
                             drawGraphDrawing(cr, calculus::compose(*self->base, self->overlay()),
                                              gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w));
                         } else {
                             cairo_set_source_rgb(cr, 1, 1, 1);
                             cairo_paint(cr);
                         }
                         return true;
                     }),
                     this);
    gtk_box_append(GTK_BOX(box), area);

    errorLabel = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(errorLabel), "error");
    gtk_label_set_xalign(errorLabel, 0);
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(errorLabel));

    GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    playButton = gtk_button_new_with_label(_("Play"));
    gtk_widget_add_css_class(playButton, "suggested-action");
    slider = GTK_RANGE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 1, 0.001));
    gtk_scale_set_draw_value(GTK_SCALE(slider), false);
    gtk_widget_set_hexpand(GTK_WIDGET(slider), true);
    gtk_widget_set_tooltip_text(GTK_WIDGET(slider), _("Drag to move the point, the area or the number of rectangles"));
    speedCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    for (const char* sp: {"0.25", "0.5", "1", "2"}) {
        gtk_combo_box_text_append(speedCombo, sp, (std::string(sp) + "×").c_str());
    }
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(speedCombo), "1");
    GtkWidget* insertButton = gtk_button_new_with_label(_("Insert this moment in the page"));
    gtk_box_append(GTK_BOX(bar), playButton);
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(slider));
    gtk_box_append(GTK_BOX(bar), label(_("Speed")));
    gtk_box_append(GTK_BOX(bar), GTK_WIDGET(speedCombo));
    gtk_box_append(GTK_BOX(bar), insertButton);
    gtk_box_append(GTK_BOX(box), bar);

    // Signals
    auto onRebuild = +[](GtkWidget*, CalculusWindow* self) { self->rebuild(); };
    for (GtkEntry* e: {functionEntry, xMinEntry, xMaxEntry, yMinEntry, yMaxEntry, x0Entry, aEntry, bEntry}) {
        g_signal_connect(e, "changed", G_CALLBACK(onRebuild), this);
    }
    auto onRedraw = +[](GtkWidget*, CalculusWindow* self) { gtk_widget_queue_draw(self->area); };
    for (GtkToggleButton* r: {tangentRadio, secantRadio, areaRadio, riemannRadio}) {
        g_signal_connect(r, "toggled", G_CALLBACK(onRedraw), this);
    }
    g_signal_connect(traceCheck, "toggled", G_CALLBACK(onRedraw), this);
    g_signal_connect(methodCombo, "changed", G_CALLBACK(onRedraw), this);
    g_signal_connect_swapped(stack, "notify::visible-child", G_CALLBACK(+[](CalculusWindow* self) {
                                 self->setT(0);
                             }),
                             this);
    g_signal_connect_swapped(playButton, "clicked",
                             G_CALLBACK(+[](CalculusWindow* self) { self->setPlaying(!self->playing); }), this);
    sliderHandler = g_signal_connect_swapped(slider, "value-changed", G_CALLBACK(+[](CalculusWindow* self) {
                                                 self->playing = false;
                                                 gtk_button_set_label(GTK_BUTTON(self->playButton), _("Play"));
                                                 self->t = gtk_range_get_value(self->slider);
                                                 gtk_widget_queue_draw(self->area);
                                             }),
                                             this);
    g_signal_connect_swapped(insertButton, "clicked", G_CALLBACK(+[](CalculusWindow* self) { self->insert(); }),
                             this);

    rebuild();
    gtk_widget_show_all(GTK_WIDGET(window));
    setT(0.3);
}

CalculusWindow::~CalculusWindow() {
    if (timer) {
        g_source_remove(timer);
    }
}

auto CalculusWindow::mode() const -> Mode {
    const bool derivative = std::string(gtk_stack_get_visible_child_name(stack) ?: "") != "integral";
    if (derivative) {
        return gtk_toggle_button_get_active(secantRadio) ? Mode::Secant : Mode::Tangent;
    }
    return gtk_toggle_button_get_active(riemannRadio) ? Mode::Riemann : Mode::Area;
}

void CalculusWindow::rebuild() {
    std::string error;
    auto readNumber = [&](GtkEntry* e, const char* what) -> std::optional<double> {
        const std::string text = gtk_entry_get_text(e);
        if (text.find_first_not_of(" \t") == std::string::npos) {
            return std::nullopt;
        }
        auto v = parseConstant(text);
        if (!v && error.empty()) {
            error = std::string(what) + ": " + _("write a number, such as -5, 2,5 or 2π");
        }
        return v;
    };
    GraphSpec s = spec;
    s.functions = {gtk_entry_get_text(functionEntry)};
    s.showEquations = true;
    s.xMin = readNumber(xMinEntry, _("x from")).value_or(spec.xMin);
    s.xMax = readNumber(xMaxEntry, _("x to")).value_or(spec.xMax);
    s.yMin = readNumber(yMinEntry, _("y from"));
    s.yMax = readNumber(yMaxEntry, _("y to"));
    x0 = readNumber(x0Entry, "x₀").value_or(x0);
    a = readNumber(aEntry, "a").value_or(a);
    b = readNumber(bEntry, "b").value_or(b);

    base.reset();
    f.reset();
    if (error.empty()) {
        std::string t = s.functions[0];
        if (auto eq = t.find('='); eq != std::string::npos) {
            t = t.substr(eq + 1);
        }
        std::string err;
        f = Expression::parse(t, err);
        if (!f) {
            error = err;
        } else {
            base = buildGraph(s, error);
        }
    }
    spec = s;
    gtk_label_set_text(errorLabel, error.c_str());
    gtk_widget_queue_draw(area);
}

auto CalculusWindow::overlay() const -> calculus::Overlay {
    if (!f || !base) {
        return {};
    }
    const double span = base->xMax - base->xMin;
    switch (mode()) {
        case Mode::Tangent:
            return calculus::tangentOverlay(*base, *f, base->xMin + span * (0.02 + 0.96 * t),
                                            gtk_check_button_get_active(traceCheck));
        case Mode::Secant: {
            // h shrinks from a third of the window to almost nothing
            const double h0 = span / 3;
            const double h = h0 * (1 - t) * (1 - t) + h0 * 1e-3;
            return calculus::secantOverlay(*base, *f, x0, h);
        }
        case Mode::Area:
            return calculus::areaOverlay(*base, *f, a, a + (b - a) * t);
        case Mode::Riemann:
            return calculus::riemannOverlay(
                    *base, *f, a, b, calculus::riemannCountAt(t),
                    static_cast<RiemannMethod>(std::max(0, gtk_combo_box_get_active(GTK_COMBO_BOX(methodCombo)))));
    }
    return {};
}

void CalculusWindow::setT(double value) {
    t = std::clamp(value, 0.0, 1.0);
    g_signal_handler_block(slider, sliderHandler);
    gtk_range_set_value(slider, t);
    g_signal_handler_unblock(slider, sliderHandler);
    gtk_widget_queue_draw(area);
}

void CalculusWindow::setPlaying(bool play) {
    if (play && t >= 1) {
        setT(0);
    }
    playing = play;
    gtk_button_set_label(GTK_BUTTON(playButton), playing ? _("Pause") : _("Play"));
    if (playing && !timer) {
        lastTick = g_get_monotonic_time();
        timer = g_timeout_add(30, +[](gpointer d) -> gboolean {
            auto* self = static_cast<CalculusWindow*>(d);
            const gint64 now = g_get_monotonic_time();
            self->tick(static_cast<double>(now - self->lastTick) / G_USEC_PER_SEC);
            self->lastTick = now;
            if (!self->playing) {
                self->timer = 0;
                return G_SOURCE_REMOVE;
            }
            return G_SOURCE_CONTINUE;
        },
                              this);
    }
}

void CalculusWindow::tick(double dt) {
    const gchar* id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(speedCombo));
    const double speed = id ? g_ascii_strtod(id, nullptr) : 1;
    const double duration = mode() == Mode::Riemann ? 1.6 * DURATION : DURATION;
    setT(t + dt * speed / duration);
    if (t >= 1) {
        playing = false;
        gtk_button_set_label(GTK_BUTTON(playButton), _("Play again"));
    }
}

void CalculusWindow::insert() {
    if (!base) {
        return;
    }
    insertAsSelection(ctrl, toElements(calculus::compose(*base, overlay()), Point(0, 0)));
}

}  // namespace xoj::aula
