#include "HandCursor.h"

#include <algorithm>  // for clamp
#include <algorithm>  // for transform
#include <cctype>     // for tolower
#include <cmath>      // for round, M_PI
#include <cstdio>     // for snprintf

#include <glib.h>
#include <gdk/gdk.h>  // for gdk_cairo_set_source_pixbuf
#include <librsvg/rsvg.h>

#include "util/PathUtil.h"     // for getConfigFile
#include "util/StringUtils.h"  // for char_cast
#include "util/i18n.h"         // for _

namespace xoj::handcursor {

// ------------------------------------------------------------------------------------------------------------------
// Settings

namespace {
constexpr auto GROUP = "CursorMano";
}

auto defaultHandFileName(HandKind kind) -> const char* {
    switch (kind) {
        case HandKind::HIGHLIGHTER:
            return "mano-resaltador.svg";
        case HandKind::ERASER:
            return "mano-borrador.svg";
        case HandKind::PEN:
        default:
            return "mano-rotulador.svg";
    }
}

auto HandCursorSettings::defaultFile() -> fs::path { return Util::getConfigFile("cursor-mano.ini"); }

void HandCursorSettings::load(const fs::path& iniFile) {
    GKeyFile* kf = g_key_file_new();
    if (!g_key_file_load_from_file(kf, char_cast(iniFile.u8string().c_str()), G_KEY_FILE_NONE, nullptr)) {
        g_key_file_free(kf);
        return;
    }
    if (gchar* f = g_key_file_get_string(kf, GROUP, "file", nullptr)) {
        file = fs::path(std::u8string(reinterpret_cast<const char8_t*>(f)));
        g_free(f);
    }
    GError* err = nullptr;
    int s = g_key_file_get_integer(kf, GROUP, "size", &err);
    if (!err) {
        size = std::clamp(s, MIN_SIZE, MAX_SIZE);
    } else {
        g_clear_error(&err);
    }
    auto readBool = [&](const char* key, bool& target) {
        gboolean value = g_key_file_get_boolean(kf, GROUP, key, &err);
        if (!err) {
            target = value;
        } else {
            g_clear_error(&err);
        }
    };
    readBool("colorBody", colorBody);
    readBool("onlyWhileWriting", onlyWhileWriting);
    readBool("handForHighlighter", handForHighlighter);
    readBool("handForEraser", handForEraser);
    double tx = g_key_file_get_double(kf, GROUP, "tipX", &err);
    if (!err) {
        double ty = g_key_file_get_double(kf, GROUP, "tipY", &err);
        if (!err) {
            tip = xoj::util::Point<double>(std::clamp(tx, 0.0, 1.0), std::clamp(ty, 0.0, 1.0));
        }
    }
    g_clear_error(&err);
    g_key_file_free(kf);
}

void HandCursorSettings::save(const fs::path& iniFile) const {
    GKeyFile* kf = g_key_file_new();
    g_key_file_set_string(kf, GROUP, "file", char_cast(file.u8string().c_str()));
    g_key_file_set_integer(kf, GROUP, "size", size);
    g_key_file_set_boolean(kf, GROUP, "colorBody", colorBody);
    g_key_file_set_boolean(kf, GROUP, "onlyWhileWriting", onlyWhileWriting);
    g_key_file_set_boolean(kf, GROUP, "handForHighlighter", handForHighlighter);
    g_key_file_set_boolean(kf, GROUP, "handForEraser", handForEraser);
    if (tip) {
        g_key_file_set_double(kf, GROUP, "tipX", tip->x);
        g_key_file_set_double(kf, GROUP, "tipY", tip->y);
    }
    GError* err = nullptr;
    if (!g_key_file_save_to_file(kf, char_cast(iniFile.u8string().c_str()), &err)) {
        g_warning("Hand cursor: could not save the settings: %s", err ? err->message : "unknown error");
        g_clear_error(&err);
    }
    g_key_file_free(kf);
}

// ------------------------------------------------------------------------------------------------------------------
// Image

namespace {
auto toHex(double r, double g, double b) -> std::string {
    auto c = [](double v) { return static_cast<int>(std::round(std::clamp(v, 0.0, 1.0) * 255.0)); };
    char buf[8];
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", c(r), c(g), c(b));
    return buf;
}

struct RsvgHandleDeleter {
    void operator()(RsvgHandle* h) const { g_object_unref(h); }
};
using RsvgHandlePtr = std::unique_ptr<RsvgHandle, RsvgHandleDeleter>;

auto newHandle(const std::string& data, const std::string& css, GError** err) -> RsvgHandlePtr {
    RsvgHandlePtr handle(
            rsvg_handle_new_from_data(reinterpret_cast<const guint8*>(data.data()), data.size(), err));
    if (handle && !css.empty()) {
#if LIBRSVG_CHECK_VERSION(2, 48, 0)
        GError* cssErr = nullptr;
        if (!rsvg_handle_set_stylesheet(handle.get(), reinterpret_cast<const guint8*>(css.data()), css.size(),
                                        &cssErr)) {
            g_warning("Hand cursor: could not apply the colors: %s", cssErr ? cssErr->message : "");
            g_clear_error(&cssErr);
        }
#endif
    }
    return handle;
}

auto intrinsicSize(RsvgHandle* handle, double& w, double& h) -> bool {
#if LIBRSVG_CHECK_VERSION(2, 52, 0)
    if (rsvg_handle_get_intrinsic_size_in_pixels(handle, &w, &h)) {
        return w > 0 && h > 0;
    }
#endif
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    RsvgDimensionData dim;
    rsvg_handle_get_dimensions(handle, &dim);
    G_GNUC_END_IGNORE_DEPRECATIONS
    w = dim.width;
    h = dim.height;
    return w > 0 && h > 0;
}
}  // namespace

auto HandImage::makeStylesheet(Color toolColor, bool colorBody) -> std::string {
    const double r = toolColor.red / 255.0, g = toolColor.green / 255.0, b = toolColor.blue / 255.0;
    const std::string base = toHex(r, g, b);
    const std::string dark = toHex(r * 0.65, g * 0.65, b * 0.65);
    std::string css = ".punta { fill: " + base + " !important; }\n.punta-oscura { fill: " + dark + " !important; }\n";
    if (colorBody) {
        css += ".cuerpo { fill: " + base + " !important; }\n.cuerpo-oscuro { fill: " + dark + " !important; }\n";
    }
    return css;
}

auto HandImage::load(const fs::path& file, std::string& error) -> std::unique_ptr<HandImage> {
    std::unique_ptr<HandImage> img(new HandImage());

    auto ext = file.extension().u8string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](char8_t c) { return static_cast<char8_t>(std::tolower(c)); });

    if (ext == u8".svg") {
        gchar* contents = nullptr;
        gsize length = 0;
        GError* err = nullptr;
        if (!g_file_get_contents(char_cast(file.u8string().c_str()), &contents, &length, &err)) {
            error = err ? err->message : _("Could not read the file");
            g_clear_error(&err);
            return nullptr;
        }
        img->svgData.assign(contents, length);
        g_free(contents);

        auto handle = newHandle(img->svgData, "", &err);
        if (!handle) {
            error = err ? err->message : _("Invalid SVG file");
            g_clear_error(&err);
            return nullptr;
        }
        if (!intrinsicSize(handle.get(), img->width, img->height)) {
            error = _("The SVG file has no size (add width and height, or a viewBox)");
            return nullptr;
        }

        // Pen tip declared in the drawing
        RsvgRectangle viewport{0, 0, img->width, img->height};
        RsvgRectangle ink, logical;
        if (rsvg_handle_get_geometry_for_layer(handle.get(), "#hotspot", &viewport, &ink, &logical, nullptr)) {
            const double cx = logical.x + logical.width / 2;
            const double cy = logical.y + logical.height / 2;
            img->declaredTip = xoj::util::Point<double>(cx / img->width, cy / img->height);
        }
        return img;
    }

    GError* err = nullptr;
    img->pixbuf.reset(gdk_pixbuf_new_from_file(char_cast(file.u8string().c_str()), &err), xoj::util::adopt);
    if (!img->pixbuf) {
        error = err ? err->message : _("Could not read the image");
        g_clear_error(&err);
        return nullptr;
    }
    img->width = gdk_pixbuf_get_width(img->pixbuf.get());
    img->height = gdk_pixbuf_get_height(img->pixbuf.get());
    return img;
}

auto HandImage::render(int targetWidth, Color toolColor, bool colorBody, std::optional<xoj::util::Point<double>> tip,
                       bool mirror) const -> Rendered {
    Rendered out;
    out.width = std::max(1, targetWidth);
    out.height = std::max(1, static_cast<int>(std::round(targetWidth * height / width)));
    out.surface.reset(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, out.width, out.height), xoj::util::adopt);

    cairo_t* cr = cairo_create(out.surface.get());
    if (mirror) {
        cairo_translate(cr, out.width, 0);
        cairo_scale(cr, -1, 1);
    }

    if (!tip) {
        tip = declaredTip;
    }
    const xoj::util::Point<double> t = tip.value_or(xoj::util::Point<double>(0.5, 0.5));

    if (isSvg()) {
        GError* err = nullptr;
        auto handle = newHandle(svgData, makeStylesheet(toolColor, colorBody), &err);
        if (handle) {
            RsvgRectangle viewport{0, 0, static_cast<double>(out.width), static_cast<double>(out.height)};
            if (!rsvg_handle_render_document(handle.get(), cr, &viewport, &err)) {
                g_warning("Hand cursor: could not draw the SVG: %s", err ? err->message : "");
            }
        }
        g_clear_error(&err);
    } else {
        cairo_save(cr);
        cairo_scale(cr, out.width / width, out.height / height);
        gdk_cairo_set_source_pixbuf(cr, pixbuf.get(), 0, 0);
        cairo_paint(cr);
        cairo_restore(cr);
        // A picture has no separate parts: show the tool color with a small dot at the tip
        const double radius = std::max(2.0, out.width * 0.015);
        cairo_arc(cr, t.x * out.width, t.y * out.height, radius, 0, 2 * M_PI);
        cairo_set_source_rgb(cr, toolColor.red / 255.0, toolColor.green / 255.0, toolColor.blue / 255.0);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
        cairo_set_line_width(cr, 1);
        cairo_stroke(cr);
    }
    cairo_destroy(cr);

    out.tipX = (mirror ? 1.0 - t.x : t.x) * out.width;
    out.tipY = t.y * out.height;
    return out;
}

}  // namespace xoj::handcursor
