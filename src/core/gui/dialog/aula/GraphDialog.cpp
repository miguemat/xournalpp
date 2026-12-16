#include "GraphDialog.h"

#include <sstream>  // for istringstream
#include <string>   // for string

#include <pango/pangocairo.h>

#include "control/Control.h"               // for Control
#include "control/aula/Expression.h"       // for parseConstant
#include "control/aula/InsertElements.h"   // for insertAsSelection
#include "util/Color.h"                    // for cairo_set_source_rgbi
#include "util/gtk4_helper.h"              // for gtk_box_append
#include "util/i18n.h"                     // for _

namespace xoj::aula {

namespace {
/// The settings of the last graph, so that the next one starts from them
GraphSpec& lastSpec() {
    static GraphSpec s = [] {
        GraphSpec g;
        g.functions = {"x^2 - 2"};
        return g;
    }();
    return s;
}

auto label(const char* text) -> GtkWidget* {
    GtkWidget* l = gtk_label_new(text);
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    return l;
}

auto entry(const std::string& text, const char* placeholder, int width = 8) -> GtkEntry* {
    GtkEntry* e = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_text(e, text.c_str());
    if (placeholder) {
        gtk_entry_set_placeholder_text(e, placeholder);
    }
    gtk_entry_set_width_chars(e, width);
    return e;
}

auto numberText(const std::optional<double>& v) -> std::string {
    if (!v) {
        return "";
    }
    std::string s = std::to_string(*v);
    s.erase(s.find_last_not_of('0') + 1);
    if (!s.empty() && s.back() == '.') {
        s.pop_back();
    }
    return s;
}
}  // namespace

GraphDialog::GraphDialog(GladeSearchpath*, Control* ctrl): ctrl(ctrl), spec(lastSpec()) {
    window.reset(GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL)));
    gtk_window_set_title(window.get(), _("Plot a function"));

    GtkWidget* outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_container_set_border_width(GTK_CONTAINER(outer), 16);
    gtk_container_add(GTK_CONTAINER(window.get()), outer);

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_box_append(GTK_BOX(outer), grid);
    int row = 0;

    gtk_grid_attach(GTK_GRID(grid), label(_("Functions of x (one per line)")), 0, row++, 4, 1);
    functionsView = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_monospace(functionsView, true);
    std::string fs;
    for (const auto& f: spec.functions) {
        fs += (fs.empty() ? "" : "\n") + f;
    }
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(functionsView), fs.c_str(), -1);
    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_widget_set_size_request(scroll, 300, 80);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(functionsView));
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_IN);
    gtk_grid_attach(GTK_GRID(grid), scroll, 0, row++, 4, 1);
    GtkWidget* hint = label(_("Examples: 2x + 1   ·   x^2 - 3x   ·   sin(x)   ·   √x   ·   2^x   ·   1/x   ·   |x|"));
    gtk_widget_add_css_class(hint, "dim-label");
    gtk_grid_attach(GTK_GRID(grid), hint, 0, row++, 4, 1);

    gtk_grid_attach(GTK_GRID(grid), label(_("x from")), 0, row, 1, 1);
    xMinEntry = entry(numberText(spec.xMin), nullptr);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(xMinEntry), 1, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), label(_("to")), 2, row, 1, 1);
    xMaxEntry = entry(numberText(spec.xMax), nullptr);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(xMaxEntry), 3, row++, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), label(_("y from")), 0, row, 1, 1);
    yMinEntry = entry(numberText(spec.yMin), _("auto"));
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(yMinEntry), 1, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), label(_("to")), 2, row, 1, 1);
    yMaxEntry = entry(numberText(spec.yMax), _("auto"));
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(yMaxEntry), 3, row++, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), label(_("Width (cm)")), 0, row, 1, 1);
    widthSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(3, 30, 0.5));
    gtk_spin_button_set_value(widthSpin, spec.widthCm);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(widthSpin), 1, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), label(_("Height (cm)")), 2, row, 1, 1);
    heightSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(3, 30, 0.5));
    gtk_spin_button_set_value(heightSpin, spec.heightCm);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(heightSpin), 3, row++, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), label(_("Axis names")), 0, row, 1, 1);
    xNameEntry = entry(spec.xName, nullptr, 6);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(xNameEntry), 1, row, 1, 1);
    yNameEntry = entry(spec.yName, nullptr, 6);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(yNameEntry), 3, row++, 1, 1);

    auto check = [&](const char* text, bool active) {
        GtkWidget* c = gtk_check_button_new_with_label(text);
        gtk_check_button_set_active(GTK_CHECK_BUTTON(c), active);
        gtk_grid_attach(GTK_GRID(grid), c, 0, row++, 4, 1);
        return GTK_CHECK_BUTTON(c);
    };
    gridCheck = check(_("Grid"), spec.grid);
    numbersCheck = check(_("Numbers on the axes"), spec.numbers);
    piCheck = check(_("Marks at multiples of π on the x axis (trigonometry)"), spec.piTicks);
    equationsCheck = check(_("Write the equations"), spec.showEquations);

    errorLabel = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_wrap(errorLabel, true);
    gtk_label_set_max_width_chars(errorLabel, 45);
    gtk_label_set_xalign(errorLabel, 0);
    gtk_widget_add_css_class(GTK_WIDGET(errorLabel), "error");
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(errorLabel), 0, row++, 4, 1);

    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    GtkWidget* close = gtk_button_new_with_mnemonic(_("_Close"));
    insertButton = gtk_button_new_with_mnemonic(_("_Insert in the page"));
    gtk_widget_add_css_class(insertButton, "suggested-action");
    gtk_box_append(GTK_BOX(buttons), close);
    gtk_box_append(GTK_BOX(buttons), insertButton);
    gtk_grid_attach(GTK_GRID(grid), buttons, 0, row++, 4, 1);

    preview = gtk_drawing_area_new();
    gtk_widget_set_size_request(preview, 420, 320);
    gtk_widget_set_hexpand(preview, true);
    gtk_widget_set_vexpand(preview, true);
    GtkWidget* frame = gtk_frame_new(_("Preview"));
    gtk_container_add(GTK_CONTAINER(frame), preview);
    gtk_box_append(GTK_BOX(outer), frame);
    g_signal_connect(preview, "draw", G_CALLBACK(drawPreview), this);

    auto onChange = +[](GtkWidget*, GraphDialog* self) { self->update(); };
    for (GtkEntry* e: {xMinEntry, xMaxEntry, yMinEntry, yMaxEntry, xNameEntry, yNameEntry}) {
        g_signal_connect(e, "changed", G_CALLBACK(onChange), this);
    }
    g_signal_connect(widthSpin, "value-changed", G_CALLBACK(onChange), this);
    g_signal_connect(heightSpin, "value-changed", G_CALLBACK(onChange), this);
    for (GtkCheckButton* c: {gridCheck, numbersCheck, piCheck, equationsCheck}) {
        g_signal_connect(c, "toggled", G_CALLBACK(onChange), this);
    }
    g_signal_connect(gtk_text_view_get_buffer(functionsView), "changed",
                     G_CALLBACK(+[](GtkTextBuffer*, GraphDialog* self) { self->update(); }), this);

    g_signal_connect_swapped(close, "clicked", G_CALLBACK(gtk_window_close), window.get());
    g_signal_connect_swapped(insertButton, "clicked", G_CALLBACK(+[](GraphDialog* self) { self->insert(); }), this);

    update();
    gtk_widget_show_all(outer);
}

auto GraphDialog::update() -> bool {
    std::string error;
    GraphSpec s;
    GtkTextIter a, b;
    GtkTextBuffer* buf = gtk_text_view_get_buffer(functionsView);
    gtk_text_buffer_get_bounds(buf, &a, &b);
    gchar* text = gtk_text_buffer_get_text(buf, &a, &b, false);
    std::istringstream lines(text);
    g_free(text);
    for (std::string line; std::getline(lines, line);) {
        s.functions.push_back(line);
    }

    auto readRange = [&](GtkEntry* e, const char* what, std::optional<double>& out, bool optional) {
        std::string t = gtk_entry_get_text(e);
        if (t.find_first_not_of(" \t") == std::string::npos) {
            if (!optional) {
                error = std::string(what) + ": " + _("write a number");
            }
            out.reset();
            return;
        }
        out = parseConstant(t);
        if (!out && error.empty()) {
            error = std::string(what) + ": " + _("write a number, such as -5, 2,5 or 2π");
        }
    };
    std::optional<double> xMin, xMax;
    readRange(xMinEntry, _("x from"), xMin, false);
    readRange(xMaxEntry, _("x to"), xMax, false);
    readRange(yMinEntry, _("y from"), s.yMin, true);
    readRange(yMaxEntry, _("y to"), s.yMax, true);
    s.xMin = xMin.value_or(-5);
    s.xMax = xMax.value_or(5);
    s.widthCm = gtk_spin_button_get_value(widthSpin);
    s.heightCm = gtk_spin_button_get_value(heightSpin);
    s.grid = gtk_check_button_get_active(gridCheck);
    s.numbers = gtk_check_button_get_active(numbersCheck);
    s.piTicks = gtk_check_button_get_active(piCheck);
    s.showEquations = gtk_check_button_get_active(equationsCheck);
    s.xName = gtk_entry_get_text(xNameEntry);
    s.yName = gtk_entry_get_text(yNameEntry);

    drawing.reset();
    if (error.empty()) {
        drawing = buildGraph(s, error);
    }
    spec = s;
    gtk_label_set_text(errorLabel, error.c_str());
    gtk_widget_set_sensitive(insertButton, drawing.has_value());
    gtk_widget_queue_draw(preview);
    return drawing.has_value();
}

auto GraphDialog::drawPreview(GtkWidget* w, cairo_t* cr, GraphDialog* self) -> gboolean {
    const double aw = gtk_widget_get_allocated_width(w);
    const double ah = gtk_widget_get_allocated_height(w);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    if (!self->drawing) {
        return true;
    }
    const auto& d = *self->drawing;
    // Leave room for the labels around the graph
    const double margin = 34;
    const double scale = std::min((aw - 2 * margin) / d.width, (ah - 2 * margin) / d.height);
    cairo_translate(cr, (aw - d.width * scale) / 2, (ah - d.height * scale) / 2);
    cairo_scale(cr, scale, scale);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    for (const auto& l: d.lines) {
        if (l.points.size() < 2) {
            continue;
        }
        Util::cairo_set_source_rgbi(cr, l.color);
        cairo_set_line_width(cr, l.width);
        cairo_move_to(cr, l.points[0].x, l.points[0].y);
        for (size_t i = 1; i < l.points.size(); ++i) {
            cairo_line_to(cr, l.points[i].x, l.points[i].y);
        }
        cairo_stroke(cr);
    }
    for (const auto& lb: d.labels) {
        PangoLayout* layout = pango_cairo_create_layout(cr);
        PangoFontDescription* desc = pango_font_description_from_string("Sans");
        pango_font_description_set_absolute_size(desc, lb.size * PANGO_SCALE);
        pango_layout_set_font_description(layout, desc);
        pango_font_description_free(desc);
        pango_layout_set_text(layout, lb.text.c_str(), -1);
        int tw, th;
        pango_layout_get_size(layout, &tw, &th);
        cairo_move_to(cr, lb.pos.x - lb.alignX * tw / PANGO_SCALE, lb.pos.y - lb.alignY * th / PANGO_SCALE);
        Util::cairo_set_source_rgbi(cr, lb.color);
        pango_cairo_show_layout(cr, layout);
        g_object_unref(layout);
    }
    return true;
}

void GraphDialog::insert() {
    if (!update() || !drawing) {
        return;
    }
    lastSpec() = spec;
    insertAsSelection(ctrl, toElements(*drawing, Point(0, 0)));
}

}  // namespace xoj::aula
