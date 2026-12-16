#include <fstream>
#include <iterator>
#include <string>

#include <glib.h>
#include <gtest/gtest.h>

#include "control/aula/FigureLibrary.h"
#include "util/Range.h"

#include "config-test.h"
#include "filesystem.h"

using xoj::aula::FigureLibrary;

namespace {
auto builtin(const char8_t* rel) -> fs::path {
    return fs::path(std::u8string(PROJECT_SOURCE_DIR) + u8"/resources/figures/" + rel);
}
}  // namespace

TEST(FigureLibrary, builtinFiguresLoad) {
    auto elements = FigureLibrary::loadElements(builtin(u8"Laboratorio/Matraz Erlenmeyer.xopp"));
    ASSERT_FALSE(elements.empty());
    Range box;
    for (const auto& e: elements) {
        box = box.unite(Range(e->getBoundingBox()));
    }
    // moved to the origin
    EXPECT_NEAR(box.minX, 0, 1e-6);
    EXPECT_NEAR(box.minY, 0, 1e-6);
    EXPECT_GT(box.getWidth(), 30);
}

TEST(FigureLibrary, allBuiltinFiguresAreReadable) {
    int count = 0;
    for (const auto& e: fs::recursive_directory_iterator(fs::path(std::u8string(PROJECT_SOURCE_DIR) +
                                                                   u8"/resources/figures"))) {
        if (e.path().extension() == ".xopp") {
            EXPECT_FALSE(FigureLibrary::loadElements(e.path()).empty()) << e.path();
            count++;
        }
    }
    EXPECT_GE(count, 40);
}

TEST(FigureLibrary, exportSvgAndThumbnail) {
    gchar* dir = g_dir_make_tmp("xopp-fig-XXXXXX", nullptr);
    fs::path out = fs::path(dir) / "polea.svg";
    std::string error;
    ASSERT_TRUE(FigureLibrary::exportSvg(builtin(u8"Mecánica/Polea.xopp"), out, error)) << error;
    std::ifstream in(out);
    std::string svg((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_NE(svg.find("<svg"), std::string::npos);
    EXPECT_NE(svg.find("path"), std::string::npos);

    cairo_surface_t* t = FigureLibrary::renderThumbnail(builtin(u8"Mecánica/Polea.xopp"), 64);
    ASSERT_NE(t, nullptr);
    cairo_surface_flush(t);
    const unsigned char* data = cairo_image_surface_get_data(t);
    int painted = 0;
    for (int i = 0; i < cairo_image_surface_get_stride(t) * 64; i += 4) {
        painted += data[i + 3] > 0;
    }
    EXPECT_GT(painted, 100);  // the background is transparent, the drawing is not
    cairo_surface_destroy(t);

    fs::remove_all(dir);
    g_free(dir);
}

TEST(FigureLibrary, names) {
    EXPECT_EQ(FigureLibrary::safeFileName("Matraz / de 250 ml?"), "Matraz _ de 250 ml");
    EXPECT_EQ(FigureLibrary::safeFileName("Átomo"), "Átomo");
    EXPECT_EQ(FigureLibrary::safeFileName("///"), "figura");
    EXPECT_EQ(FigureLibrary::displayName("dir/Mi_figura.xopp"), "Mi figura");
}

TEST(FigureLibrary, svgPictureBecomesAnImage) {
    gchar* dir = g_dir_make_tmp("xopp-fig-XXXXXX", nullptr);
    fs::path svg = fs::path(dir) / "dibujo.svg";
    {
        std::ofstream out(svg);
        out << R"(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="50">)"
            << R"(<rect x="5" y="5" width="90" height="40" fill="red"/></svg>)";
    }
    std::string error;
    auto img = FigureLibrary::imageFromFile(svg, error);
    ASSERT_TRUE(img) << error;
    const auto box = img->getBoundingBox();
    EXPECT_NEAR(box.width / box.height, 2.0, 0.05);  // keeps the proportions
    EXPECT_LE(box.width, 8 * 72 / 2.54 + 1);

    EXPECT_FALSE(FigureLibrary::imageFromFile(fs::path(dir) / "missing.png", error));
    fs::remove_all(dir);
    g_free(dir);
}
