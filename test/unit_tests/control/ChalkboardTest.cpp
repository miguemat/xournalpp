/*
 * Xournal++
 *
 * Aula de ciencias: chalkboard paper backgrounds
 *
 * @license GNU GPLv2 or later
 */

#include <fstream>
#include <sstream>
#include <string>

#include <config-test.h>
#include <gtest/gtest.h>

#include "control/aula/Chalkboard.h"
#include "model/PageType.h"

using namespace xoj::aula::board;

namespace {
auto makeType(PageTypeFormat format, const char* config = "") -> PageType {
    PageType pt(format);
    pt.config = config;
    return pt;
}
}  // namespace

TEST(AulaChalkboard, boardColor) {
    EXPECT_EQ(boardColor(makeType(PageTypeFormat::Graph, "board=1f4a32")), Color(0x1f, 0x4a, 0x32));
    EXPECT_EQ(boardColor(makeType(PageTypeFormat::Graph, "m1=40,rm=1,board=1c1c1c")), Color(0x1c, 0x1c, 0x1c));
    EXPECT_FALSE(boardColor(PageType(PageTypeFormat::Graph)).has_value());
    EXPECT_FALSE(boardColor(makeType(PageTypeFormat::Graph, "m1=40,rm=1")).has_value());
    EXPECT_FALSE(boardColor(PageType(PageTypeFormat::Pdf)).has_value());
    // The paper is always opaque
    EXPECT_EQ(boardColor(makeType(PageTypeFormat::Plain, "board=1f4a32"))->alpha, 0xff);
}

TEST(AulaChalkboard, paperColorAfterChange) {
    const PageType ruled(PageTypeFormat::Ruled);
    const PageType graph(PageTypeFormat::Graph);
    const PageType green = makeType(PageTypeFormat::Graph, "board=1f4a32");
    const PageType black = makeType(PageTypeFormat::Plain, "board=1c1c1c");

    // Ordinary paper keeps its color, as always in Xournal++
    EXPECT_FALSE(paperColorAfterChange(ruled, graph).has_value());
    // Choosing a board gives its color
    EXPECT_EQ(paperColorAfterChange(ruled, green), Color(0x1f, 0x4a, 0x32));
    EXPECT_EQ(paperColorAfterChange(green, black), Color(0x1c, 0x1c, 0x1c));
    // Leaving the board gives white paper
    EXPECT_EQ(paperColorAfterChange(green, graph), Colors::white);
    // A PDF or image background does not touch the color
    EXPECT_FALSE(paperColorAfterChange(green, PageType(PageTypeFormat::Pdf)).has_value());
}

TEST(AulaChalkboard, templatesInIniFile) {
    std::ifstream in(std::string(reinterpret_cast<const char*>(PROJECT_SOURCE_DIR)) +
                     "/resources-templates/pagetemplates.ini.in");
    ASSERT_TRUE(in.good());
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string ini = ss.str();
    for (const char* name: {"Green chalkboard", "Green chalkboard, graph", "Green chalkboard, ruled",
                            "Black chalkboard", "Black chalkboard, graph"}) {
        EXPECT_NE(ini.find(std::string("name=") + name + "\n"), std::string::npos) << name;
    }
    EXPECT_NE(ini.find("config=board=1f4a32\n"), std::string::npos);
    EXPECT_NE(ini.find("config=board=1f4a32,af1="), std::string::npos);
    EXPECT_NE(ini.find("config=board=1c1c1c"), std::string::npos);
}
