#include "GraphDrawingView.h"

#include <algorithm>  // for min

#include <pango/pangocairo.h>

#include "util/Color.h"  // for cairo_set_source_rgbi

namespace xoj::aula {

void drawGraphDrawing(cairo_t* cr, const GraphDrawing& d, double aw, double ah, double margin) {
    cairo_save(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    const double scale = std::min((aw - 2 * margin) / d.width, (ah - 2 * margin) / d.height);
    if (!(scale > 0)) {
        cairo_restore(cr);
        return;
    }
    cairo_translate(cr, (aw - d.width * scale) / 2, (ah - d.height * scale) / 2);
    cairo_scale(cr, scale, scale);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    for (const auto& l: d.lines) {
        if (l.points.size() < 2) {
            continue;
        }
        cairo_move_to(cr, l.points[0].x, l.points[0].y);
        for (size_t i = 1; i < l.points.size(); ++i) {
            cairo_line_to(cr, l.points[i].x, l.points[i].y);
        }
        if (l.fill >= 0) {
            Util::cairo_set_source_rgbi(cr, l.color, l.fill / 255.0);
            cairo_fill_preserve(cr);
        }
        Util::cairo_set_source_rgbi(cr, l.color);
        cairo_set_line_width(cr, l.width);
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
        const double x = lb.pos.x - lb.alignX * tw / PANGO_SCALE;
        const double y = lb.pos.y - lb.alignY * th / PANGO_SCALE;
        if (lb.text.find('\n') != std::string::npos) {
            // An information box: a light background so that it stays readable over the grid
            cairo_rectangle(cr, x - 3, y - 2, tw / static_cast<double>(PANGO_SCALE) + 6,
                            th / static_cast<double>(PANGO_SCALE) + 4);
            cairo_set_source_rgba(cr, 1, 1, 1, 0.85);
            cairo_fill(cr);
        }
        cairo_move_to(cr, x, y);
        Util::cairo_set_source_rgbi(cr, lb.color);
        pango_cairo_show_layout(cr, layout);
        g_object_unref(layout);
    }
    cairo_restore(cr);
}

}  // namespace xoj::aula
