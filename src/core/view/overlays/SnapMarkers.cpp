#include "SnapMarkers.h"

#include <cmath>  // for hypot, M_PI

#include "util/raii/CairoWrappers.h"  // for CairoSaveGuard

namespace xoj::view {

using xoj::snapping::SnapKind;
using xoj::snapping::SnapPoint;

namespace {
struct Rgba {
    double r, g, b, a;
};
constexpr Rgba NEARBY{0.15, 0.45, 0.85, 0.75};
constexpr Rgba ACTIVE{1.0, 0.45, 0.0, 1.0};
constexpr Rgba HALO{1.0, 1.0, 1.0, 0.85};

void setColor(cairo_t* cr, const Rgba& c) { cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a); }

/// The path of the symbol of a kind of point, centered on p, of half-size h
void symbolPath(cairo_t* cr, const SnapPoint& sp, double h) {
    const double x = sp.p.x;
    const double y = sp.p.y;
    switch (sp.kind) {
        case SnapKind::Endpoint:  // square
            cairo_rectangle(cr, x - h, y - h, 2 * h, 2 * h);
            break;
        case SnapKind::Midpoint:  // triangle
            cairo_move_to(cr, x, y - h * 1.15);
            cairo_line_to(cr, x + h * 1.1, y + h * 0.8);
            cairo_line_to(cr, x - h * 1.1, y + h * 0.8);
            cairo_close_path(cr);
            break;
        case SnapKind::Center:  // circle with a cross
            cairo_new_sub_path(cr);
            cairo_arc(cr, x, y, h, 0, 2 * M_PI);
            cairo_move_to(cr, x - h * 1.5, y);
            cairo_line_to(cr, x + h * 1.5, y);
            cairo_move_to(cr, x, y - h * 1.5);
            cairo_line_to(cr, x, y + h * 1.5);
            break;
        case SnapKind::Tangent:
        case SnapKind::TangentLine:  // circle on a line, as in CAD programs
            cairo_new_sub_path(cr);
            cairo_arc(cr, x, y - h * 0.4, h * 0.8, 0, 2 * M_PI);
            cairo_move_to(cr, x - h * 1.4, y + h * 0.4);
            cairo_line_to(cr, x + h * 1.4, y + h * 0.4);
            break;
        case SnapKind::Extension:  // three dots in a row
            for (int i = -1; i <= 1; ++i) {
                cairo_new_sub_path(cr);
                cairo_arc(cr, x + i * h, y, h * 0.22, 0, 2 * M_PI);
            }
            break;
        case SnapKind::Perpendicular:  // ⊥
            cairo_move_to(cr, x - h, y + h);
            cairo_line_to(cr, x + h, y + h);
            cairo_move_to(cr, x, y + h);
            cairo_line_to(cr, x, y - h);
            break;
        case SnapKind::OnLine:  // hourglass
            cairo_move_to(cr, x - h, y - h);
            cairo_line_to(cr, x + h, y - h);
            cairo_line_to(cr, x - h, y + h);
            cairo_line_to(cr, x + h, y + h);
            cairo_close_path(cr);
            break;
    }
}

void drawSymbol(cairo_t* cr, const SnapPoint& sp, double h, double width, const Rgba& color) {
    cairo_new_path(cr);
    symbolPath(cr, sp, h);
    setColor(cr, HALO);
    cairo_set_line_width(cr, width * 2.5);
    cairo_stroke_preserve(cr);
    setColor(cr, color);
    cairo_set_line_width(cr, width);
    cairo_stroke(cr);
}

auto isGuide(SnapKind k) -> bool {
    return k == SnapKind::TangentLine || k == SnapKind::Extension || k == SnapKind::Perpendicular;
}

void drawLabel(cairo_t* cr, const SnapPoint& sp, double px) {
    const char* text = xoj::snapping::snapKindName(sp.kind);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 12 * px);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, text, &ext);
    const double x = sp.p.x + 12 * px;
    const double y = sp.p.y + 24 * px;
    const double pad = 4 * px;
    cairo_new_path(cr);
    cairo_rectangle(cr, x - pad, y + ext.y_bearing - pad, ext.x_advance + 2 * pad, ext.height + 2 * pad);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.9);
    cairo_fill_preserve(cr);
    setColor(cr, ACTIVE);
    cairo_set_line_width(cr, 1 * px);
    cairo_stroke(cr);
    cairo_move_to(cr, x, y);
    cairo_set_source_rgb(cr, 0.25, 0.12, 0);
    cairo_show_text(cr, text);
}
}  // namespace

void drawSnapMarkers(cairo_t* cr, const xoj::snapping::SnapResult& info, const std::optional<SnapPoint>& startSnap,
                     const Point& start) {
    if (info.nearby.empty() && !info.snap && !startSnap) {
        return;
    }
    xoj::util::CairoSaveGuard guard(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    cairo_set_dash(cr, nullptr, 0, 0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

    // Size of one screen pixel in page coordinates
    double dx = 1, dy = 0;
    cairo_user_to_device_distance(cr, &dx, &dy);
    const double scale = std::hypot(dx, dy);
    const double px = scale > 0 ? 1 / scale : 1;

    for (const auto& n: info.nearby) {
        if (info.snap && std::hypot(n.p.x - info.snap->p.x, n.p.y - info.snap->p.y) < 0.5) {
            continue;  // drawn below as the active one
        }
        drawSymbol(cr, n, 4 * px, 1.2 * px, NEARBY);
    }

    if (startSnap) {
        drawSymbol(cr, *startSnap, 4 * px, 1.6 * px, ACTIVE);
    }

    if (const auto& sn = info.snap) {
        if (isGuide(sn->kind)) {
            // Dashed guide line through the start point
            const double ext = 60 * px;
            const double dash = 4 * px;
            cairo_new_path(cr);
            cairo_move_to(cr, start.x - sn->dir.x * ext, start.y - sn->dir.y * ext);
            cairo_line_to(cr, sn->p.x + sn->dir.x * ext, sn->p.y + sn->dir.y * ext);
            cairo_set_dash(cr, &dash, 1, 0);
            setColor(cr, ACTIVE);
            cairo_set_line_width(cr, 1 * px);
            cairo_stroke(cr);
            cairo_set_dash(cr, nullptr, 0, 0);
            if (sn->kind == SnapKind::Perpendicular) {
                // right-angle mark at the start point
                const double a = 8 * px;
                const Point u = sn->dir;
                const Point v(-u.y, u.x);
                cairo_move_to(cr, start.x + u.x * a, start.y + u.y * a);
                cairo_line_to(cr, start.x + (u.x + v.x) * a, start.y + (u.y + v.y) * a);
                cairo_line_to(cr, start.x + v.x * a, start.y + v.y * a);
                cairo_stroke(cr);
            }
        }
        drawSymbol(cr, *sn, 5.5 * px, 2 * px, ACTIVE);
        drawLabel(cr, *sn, px);
    }
}

}  // namespace xoj::view
