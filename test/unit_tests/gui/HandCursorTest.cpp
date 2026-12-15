/*
 * Xournal++
 *
 * Unit tests of the "hand with pen" cursor
 *
 * @license GNU GPLv2 or later
 */

#include <cmath>
#include <string>

#include <cairo.h>
#include <config-test.h>
#include <glib.h>
#include <gtest/gtest.h>

#include "gui/handcursor/HandCursor.h"

#include "filesystem.h"

using namespace xoj::handcursor;

namespace {
auto defaultHand() -> fs::path {
    return fs::path(std::u8string(PROJECT_SOURCE_DIR) + u8"/resources/cursors/mano-rotulador.svg");
}

/// Color of a pixel of an ARGB32 surface (un-premultiplied, as 0xRRGGBB), and its alpha
auto pixel(cairo_surface_t* s, int x, int y, int& alpha) -> uint32_t {
    cairo_surface_flush(s);
    const auto* data = cairo_image_surface_get_data(s);
    const int stride = cairo_image_surface_get_stride(s);
    const uint32_t p = *reinterpret_cast<const uint32_t*>(data + y * stride + 4 * x);
    alpha = static_cast<int>(p >> 24);
    if (alpha == 0) {
        return 0;
    }
    auto un = [&](uint32_t c) { return std::min(255U, c * 255U / static_cast<uint32_t>(alpha)); };
    return un((p >> 16) & 0xff) << 16 | un((p >> 8) & 0xff) << 8 | un(p & 0xff);
}

auto isReddish(uint32_t rgb) -> bool {
    const int r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
    return r > 150 && g < 90 && b < 90;
}
}  // namespace

TEST(HandCursor, stylesheet) {
    const auto withBody = HandImage::makeStylesheet(Color(255, 0, 0), true);
    EXPECT_NE(withBody.find(".punta { fill: #ff0000"), std::string::npos);
    EXPECT_NE(withBody.find(".cuerpo { fill: #ff0000"), std::string::npos);
    EXPECT_NE(withBody.find(".punta-oscura { fill: #a60000"), std::string::npos);
    const auto noBody = HandImage::makeStylesheet(Color(0, 0, 255), false);
    EXPECT_EQ(noBody.find(".cuerpo"), std::string::npos);
}

TEST(HandCursor, defaultHandTip) {
    std::string error;
    auto img = HandImage::load(defaultHand(), error);
    ASSERT_TRUE(img) << error;
    EXPECT_TRUE(img->isSvg());
    EXPECT_NEAR(img->getWidth(), 1422, 1);
    EXPECT_NEAR(img->getHeight(), 956, 1);
    ASSERT_TRUE(img->getDeclaredTip());
    // id="hotspot" is at (88, 413) in a viewBox starting at (80, 52)
    EXPECT_NEAR(img->getDeclaredTip()->x, 8.0 / 1422, 1e-3);
    EXPECT_NEAR(img->getDeclaredTip()->y, 361.0 / 956, 1e-3);
}

TEST(HandCursor, renderColorsAndTip) {
    std::string error;
    auto img = HandImage::load(defaultHand(), error);
    ASSERT_TRUE(img) << error;

    auto right = img->render(300, Color(230, 20, 20), true, std::nullopt, false);
    EXPECT_EQ(right.width, 300);
    EXPECT_NEAR(right.height, 300 * 956 / 1422.0, 1);
    EXPECT_NEAR(right.tipX, 300 * 8.0 / 1422, 0.5);
    EXPECT_NEAR(right.tipY, right.height * 361.0 / 956, 0.5);

    // The body of the pen (around x=900, y=290 in the drawing) takes the color of the tool
    int alpha = 0;
    const int bx = static_cast<int>((900 - 80) * 300 / 1422.0), by = static_cast<int>((290 - 52) * 300 / 1422.0);
    EXPECT_TRUE(isReddish(pixel(right.surface.get(), bx, by, alpha))) << std::hex << pixel(right.surface.get(), bx, by, alpha);

    // Without "colorBody", the body keeps its own color but the tip still follows the tool
    auto plain = img->render(300, Color(230, 20, 20), false, std::nullopt, false);
    EXPECT_FALSE(isReddish(pixel(plain.surface.get(), bx, by, alpha)));
    const int px = static_cast<int>((160 - 80) * 300 / 1422.0), py = static_cast<int>((405 - 52) * 300 / 1422.0);
    EXPECT_TRUE(isReddish(pixel(plain.surface.get(), px, py, alpha))) << std::hex << pixel(plain.surface.get(), px, py, alpha);

    // Left hand: mirrored, the tip is on the other side
    auto left = img->render(300, Color(230, 20, 20), true, std::nullopt, true);
    EXPECT_NEAR(left.tipX, 300 - right.tipX, 0.5);
    EXPECT_NEAR(left.tipY, right.tipY, 0.5);
}

TEST(HandCursor, pictureWithUserTip) {
    // A plain picture: the user marks the tip, a dot of the tool color is drawn there
    gchar* dir = g_dir_make_tmp("handcursor-XXXXXX", nullptr);
    ASSERT_NE(dir, nullptr);
    const fs::path png = fs::path(dir) / "mano.png";
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 200, 100);
    cairo_t* cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0.9, 0.7, 0.5);
    cairo_paint(cr);
    cairo_destroy(cr);
    ASSERT_EQ(cairo_surface_write_to_png(s, png.string().c_str()), CAIRO_STATUS_SUCCESS);
    cairo_surface_destroy(s);

    std::string error;
    auto img = HandImage::load(png, error);
    ASSERT_TRUE(img) << error;
    EXPECT_FALSE(img->isSvg());
    EXPECT_FALSE(img->getDeclaredTip());

    auto r = img->render(400, Color(230, 20, 20), true, xoj::util::Point<double>(0.1, 0.8), false);
    EXPECT_EQ(r.width, 400);
    EXPECT_EQ(r.height, 200);
    EXPECT_NEAR(r.tipX, 40, 1e-9);
    EXPECT_NEAR(r.tipY, 160, 1e-9);
    int alpha = 0;
    EXPECT_TRUE(isReddish(pixel(r.surface.get(), 40, 160, alpha)));

    fs::remove_all(dir);
    g_free(dir);
}

TEST(HandCursor, settingsRoundTrip) {
    gchar* dir = g_dir_make_tmp("handcursor-XXXXXX", nullptr);
    ASSERT_NE(dir, nullptr);
    const fs::path ini = fs::path(dir) / "cursor-mano.ini";

    HandCursorSettings s;
    s.file = fs::path(u8"/home/profe/mi mano ñ.svg");
    s.size = 180;
    s.colorBody = false;
    s.tip = xoj::util::Point<double>(0.25, 0.75);
    s.onlyWhileWriting = false;
    s.handForHighlighter = false;
    s.handForEraser = false;
    s.save(ini);

    HandCursorSettings loaded;
    loaded.load(ini);
    EXPECT_EQ(loaded.file, s.file);
    EXPECT_EQ(loaded.size, 180);
    EXPECT_FALSE(loaded.colorBody);
    ASSERT_TRUE(loaded.tip);
    EXPECT_DOUBLE_EQ(loaded.tip->x, 0.25);
    EXPECT_DOUBLE_EQ(loaded.tip->y, 0.75);
    EXPECT_FALSE(loaded.onlyWhileWriting);
    EXPECT_FALSE(loaded.handForHighlighter);
    EXPECT_FALSE(loaded.handForEraser);

    HandCursorSettings defaults;
    defaults.load(fs::path(dir) / "missing.ini");
    EXPECT_TRUE(defaults.file.empty());
    EXPECT_TRUE(defaults.colorBody);
    EXPECT_FALSE(defaults.tip);
    EXPECT_TRUE(defaults.onlyWhileWriting);  // by default, the hand appears while writing only
    EXPECT_TRUE(defaults.handForHighlighter);
    EXPECT_TRUE(defaults.handForEraser);

    fs::remove_all(dir);
    g_free(dir);
}

TEST(HandCursor, highlighterAndEraserHands) {
    const fs::path dir = fs::path(std::u8string(PROJECT_SOURCE_DIR) + u8"/resources/cursors");
    for (auto kind: {HandKind::PEN, HandKind::HIGHLIGHTER}) {
        std::string error;
        auto img = HandImage::load(dir / defaultHandFileName(kind), error);
        ASSERT_TRUE(img) << defaultHandFileName(kind) << ": " << error;
        ASSERT_TRUE(img->getDeclaredTip()) << defaultHandFileName(kind);
        // The tips are at the left end of the drawing, at mid height of the pen
        EXPECT_LT(img->getDeclaredTip()->x, 0.02);
        EXPECT_NEAR(img->getDeclaredTip()->y, 361.0 / 956, 0.01);
    }
    {
        // The hand holding an eraser: the erasing point is the lower left edge of the eraser
        std::string error;
        auto img = HandImage::load(dir / defaultHandFileName(HandKind::ERASER), error);
        ASSERT_TRUE(img) << error;
        ASSERT_TRUE(img->getDeclaredTip());
        EXPECT_NEAR(img->getDeclaredTip()->x, 47.6 / 640, 0.01);
        EXPECT_NEAR(img->getDeclaredTip()->y, 306.9 / 440, 0.01);
    }

    // The chisel tip and the body of the highlighter take the tool color
    std::string error;
    auto marker = HandImage::load(dir / defaultHandFileName(HandKind::HIGHLIGHTER), error);
    ASSERT_TRUE(marker);
    auto r = marker->render(300, Color(230, 20, 20), true, std::nullopt, false);
    int alpha = 0;
    const int bx = static_cast<int>((900 - 80) * 300 / 1422.0), by = static_cast<int>((290 - 52) * 300 / 1422.0);
    EXPECT_TRUE(isReddish(pixel(r.surface.get(), bx, by, alpha)));
    const int tx = static_cast<int>((140 - 80) * 300 / 1422.0), ty = static_cast<int>((405 - 52) * 300 / 1422.0);
    EXPECT_TRUE(isReddish(pixel(r.surface.get(), tx, ty, alpha))) << std::hex << pixel(r.surface.get(), tx, ty, alpha);
}
