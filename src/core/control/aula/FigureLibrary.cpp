#include "FigureLibrary.h"

#include <algorithm>  // for sort, max
#include <cctype>     // for isalnum
#include <fstream>    // for ifstream
#include <iterator>   // for istreambuf_iterator
#include <memory>     // for make_shared, make_unique

#include <cairo-svg.h>  // for cairo_svg_surface_create
#include <glib.h>
#include <librsvg/rsvg.h>  // for RsvgHandle

#include "control/xojfile/LoadHandler.h"  // for LoadHandler
#include "control/xojfile/SaveHandler.h"  // for SaveHandler
#include "gui/GladeSearchpath.h"          // for GladeSearchpath
#include "model/Document.h"               // for Document
#include "model/Image.h"                  // for Image
#include "model/Layer.h"                  // for Layer
#include "model/PageType.h"               // for PageType
#include "model/XojPage.h"                // for XojPage
#include "util/PathUtil.h"                // for getConfigSubfolder
#include "util/Range.h"                   // for Range
#include "util/StringUtils.h"             // for char_cast
#include "util/i18n.h"                    // for _
#include "view/DocumentView.h"            // for DocumentView

namespace xoj::aula {

namespace {
/// Space around the elements in a figure file
constexpr double MARGIN = 10;

constexpr xoj::view::BackgroundFlags NO_BACKGROUND = {
        xoj::view::HIDE_PDF_BACKGROUND, xoj::view::HIDE_IMAGE_BACKGROUND, xoj::view::HIDE_RULING_BACKGROUND,
        xoj::view::DONT_FORCE_BACKGROUND_COLOR, xoj::view::FORCE_VISIBLE};

auto isFigureFile(const fs::path& p) -> bool { return p.extension() == ".xopp"; }

auto bounds(const std::vector<const Element*>& elements) -> Range {
    Range box;
    for (const auto* e: elements) {
        box = box.unite(Range(e->getBoundingBox()));
    }
    return box;
}

auto loadDocument(const fs::path& file) -> std::unique_ptr<Document> {
    LoadHandler handler;
    return handler.loadDocument(file);
}

auto readFile(const fs::path& p) -> std::string {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

/// An image element from a file; SVG pictures are rendered at a high resolution
auto makeImage(const fs::path& src, std::string& error) -> std::unique_ptr<Image> {
    std::string data;
    double width = 0;
    double height = 0;
    if (src.extension() == ".svg" || src.extension() == ".SVG") {
        GError* err = nullptr;
        RsvgHandle* handle = rsvg_handle_new_from_file(char_cast(src.u8string().c_str()), &err);
        if (!handle) {
            error = err ? err->message : _("The SVG picture could not be read");
            if (err) {
                g_error_free(err);
            }
            return nullptr;
        }
        gdouble w = 0, h = 0;
        if (!rsvg_handle_get_intrinsic_size_in_pixels(handle, &w, &h) || w <= 0 || h <= 0) {
            w = 200;
            h = 200;
        }
        // Rendered 4 times larger than its size, so that it stays sharp when enlarged
        const double scale = 4 * std::max(1.0, 300.0 / std::max(w, h));
        cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, static_cast<int>(w * scale),
                                                           static_cast<int>(h * scale));
        cairo_t* cr = cairo_create(surf);
        RsvgRectangle viewport{0, 0, w * scale, h * scale};
        rsvg_handle_render_document(handle, cr, &viewport, nullptr);
        cairo_destroy(cr);
        g_object_unref(handle);
        cairo_surface_write_to_png_stream(
                surf,
                [](void* closure, const unsigned char* d, unsigned int len) -> cairo_status_t {
                    static_cast<std::string*>(closure)->append(reinterpret_cast<const char*>(d), len);
                    return CAIRO_STATUS_SUCCESS;
                },
                &data);
        cairo_surface_destroy(surf);
        width = w;
        height = h;
    } else {
        data = readFile(src);
    }
    if (data.empty()) {
        error = _("The file is empty or could not be read");
        return nullptr;
    }
    auto img = std::make_unique<Image>();
    img->setImage(std::move(data));
    if (auto msg = img->renderBuffer()) {
        error = *msg;
        return nullptr;
    }
    auto natural = img->getNaturalSize();
    if (width <= 0) {
        width = natural.width;
        height = natural.height;
    }
    // Not larger than 8 cm
    const double maxSide = 8 * 72 / 2.54;
    const double f = std::min(1.0, maxSide / std::max(width, height));
    if (natural.width > 0 && natural.height > 0) {
        img->setTransformation({width * f / natural.width, 0, 0, height * f / natural.height, {0, 0}});
    }
    return img;
}
}  // namespace

auto FigureLibrary::imageFromFile(const fs::path& src, std::string& error) -> ElementPtr {
    return makeImage(src, error);
}

auto FigureLibrary::builtinFolder(GladeSearchpath* gladePath) -> fs::path {
    return gladePath->getFirstSearchPath() / ".." / "resources" / "figures";
}

auto FigureLibrary::userFolder() -> fs::path { return Util::getConfigSubfolder("figures"); }

auto FigureLibrary::safeFileName(const std::string& name) -> std::string {
    std::string out;
    for (unsigned char c: name) {
        if (std::isalnum(c) || c == ' ' || c == '-' || c == '_' || c >= 0x80) {  // keep accented letters (UTF-8)
            out += static_cast<char>(c);
        } else {
            out += '_';
        }
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '_')) {
        out.pop_back();
    }
    return out.empty() ? std::string("figura") : out;
}

auto FigureLibrary::displayName(const fs::path& file) -> std::string {
    std::string n(char_cast(file.stem().u8string()));
    std::replace(n.begin(), n.end(), '_', ' ');
    return n;
}

auto FigureLibrary::list(GladeSearchpath* gladePath) -> std::vector<Figure> {
    std::vector<Figure> out;
    auto scan = [&](const fs::path& root, bool builtin) {
        std::error_code ec;
        if (!fs::is_directory(root, ec)) {
            return;
        }
        for (const auto& entry: fs::recursive_directory_iterator(root, ec)) {
            if (!entry.is_regular_file() || !isFigureFile(entry.path())) {
                continue;
            }
            Figure f;
            f.file = entry.path();
            f.name = displayName(f.file);
            const auto parent = entry.path().parent_path();
            f.category = fs::equivalent(parent, root, ec) ? "" : char_cast(parent.filename().u8string());
            f.builtin = builtin;
            out.push_back(f);
        }
    };
    scan(builtinFolder(gladePath), true);
    scan(userFolder(), false);
    std::stable_sort(out.begin(), out.end(), [](const Figure& a, const Figure& b) {
        if (a.builtin != b.builtin) {
            return a.builtin;
        }
        if (a.category != b.category) {
            return a.category < b.category;
        }
        return a.name < b.name;
    });
    return out;
}

auto FigureLibrary::loadElements(const fs::path& file) -> std::vector<ElementPtr> {
    std::vector<ElementPtr> out;
    auto doc = loadDocument(file);
    if (!doc || doc->getPageCount() == 0) {
        return out;
    }
    auto page = doc->getPage(0);
    Range box;
    for (const auto* layer: page->getLayersView()) {
        for (const auto* e: layer->getElementsView()) {
            out.push_back(e->clone());
            box = box.unite(Range(e->getBoundingBox()));
        }
    }
    for (auto& e: out) {
        e->move(-box.minX, -box.minY);
    }
    return out;
}

auto FigureLibrary::saveFigure(const std::vector<const Element*>& elements, const std::string& name,
                               const std::string& category, std::string& error) -> std::optional<fs::path> {
    if (elements.empty()) {
        error = _("Select the drawing to save first");
        return std::nullopt;
    }
    fs::path folder = userFolder();
    if (!category.empty()) {
        folder /= safeFileName(category);
    }
    std::error_code ec;
    fs::create_directories(folder, ec);

    // A name that is not taken yet
    const std::string base = safeFileName(name);
    fs::path file = folder / (base + ".xopp");
    for (int i = 2; fs::exists(file, ec); ++i) {
        file = folder / (base + " " + std::to_string(i) + ".xopp");
    }

    const Range box = bounds(elements);
    auto page = std::make_shared<XojPage>(box.getWidth() + 2 * MARGIN, box.getHeight() + 2 * MARGIN);
    page->setBackgroundType(PageType(PageTypeFormat::Plain));
    Layer* layer = page->getSelectedLayer();
    for (const auto* e: elements) {
        auto c = e->clone();
        c->move(MARGIN - box.minX, MARGIN - box.minY);
        layer->addElement(std::move(c));
    }
    Document doc(nullptr);
    doc.addPage(page);

    SaveHandler handler;
    handler.prepareSave(&doc, file);
    handler.saveTo(file);
    if (!handler.getErrorMessage().empty()) {
        error = handler.getErrorMessage();
        return std::nullopt;
    }
    return file;
}

auto FigureLibrary::importFile(const fs::path& src, const std::string& category, std::string& error)
        -> std::optional<fs::path> {
    std::error_code ec;
    if (src.extension() == ".xopp") {
        fs::path folder = userFolder();
        if (!category.empty()) {
            folder /= safeFileName(category);
        }
        fs::create_directories(folder, ec);
        fs::path dst = folder / src.filename();
        for (int i = 2; fs::exists(dst, ec); ++i) {
            dst = folder / (std::string(char_cast(src.stem().u8string())) + " " + std::to_string(i) + ".xopp");
        }
        if (!fs::copy_file(src, dst, ec)) {
            error = ec.message();
            return std::nullopt;
        }
        return dst;
    }
    auto img = makeImage(src, error);
    if (!img) {
        return std::nullopt;
    }
    std::vector<const Element*> elements = {img.get()};
    return saveFigure(elements, displayName(src), category, error);
}

auto FigureLibrary::exportSvg(const fs::path& figure, const fs::path& out, std::string& error) -> bool {
    auto doc = loadDocument(figure);
    if (!doc || doc->getPageCount() == 0) {
        error = _("The figure could not be read");
        return false;
    }
    auto page = doc->getPage(0);
    cairo_surface_t* surf =
            cairo_svg_surface_create(char_cast(out.u8string().c_str()), page->getWidth(), page->getHeight());
    if (cairo_surface_status(surf) != CAIRO_STATUS_SUCCESS) {
        error = cairo_status_to_string(cairo_surface_status(surf));
        cairo_surface_destroy(surf);
        return false;
    }
    cairo_t* cr = cairo_create(surf);
    DocumentView view;
    view.drawPage(page, cr, true, NO_BACKGROUND);
    cairo_destroy(cr);
    cairo_surface_finish(surf);
    const bool ok = cairo_surface_status(surf) == CAIRO_STATUS_SUCCESS;
    if (!ok) {
        error = cairo_status_to_string(cairo_surface_status(surf));
    }
    cairo_surface_destroy(surf);
    return ok;
}

auto FigureLibrary::renderThumbnail(const fs::path& figure, int size) -> cairo_surface_t* {
    auto doc = loadDocument(figure);
    if (!doc || doc->getPageCount() == 0) {
        return nullptr;
    }
    auto page = doc->getPage(0);
    cairo_surface_t* surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    cairo_t* cr = cairo_create(surf);
    const double w = std::max(page->getWidth(), 1.0);
    const double h = std::max(page->getHeight(), 1.0);
    const double scale = std::min(size / w, size / h);
    cairo_translate(cr, (size - w * scale) / 2, (size - h * scale) / 2);
    cairo_scale(cr, scale, scale);
    DocumentView view;
    view.drawPage(page, cr, true, NO_BACKGROUND);
    cairo_destroy(cr);
    return surf;
}

}  // namespace xoj::aula
