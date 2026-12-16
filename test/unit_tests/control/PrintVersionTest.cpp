/*
 * Xournal++
 *
 * Aula de ciencias: version of a page for white paper
 *
 * @license GNU GPLv2 or later
 */

#include <cmath>
#include <memory>

#include <gtest/gtest.h>

#include "control/aula/PrintVersion.h"
#include "control/aula/RegionFill.h"
#include "model/Document.h"
#include "model/DocumentHandler.h"
#include "model/Image.h"
#include "model/Layer.h"
#include "model/LineStyle.h"
#include "model/Stroke.h"
#include "model/Text.h"
#include "model/XojPage.h"

using namespace xoj::aula::print;

namespace {
/// Hue of a color in degrees (HSV), to check that the ink keeps its color family
auto hueOf(Color c) -> double {
    const double r = c.red / 255.0, g = c.green / 255.0, b = c.blue / 255.0;
    const double mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    if (d < 1e-9) {
        return 0;
    }
    double h = mx == r ? std::fmod((g - b) / d, 6.0) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4;
    h *= 60;
    return h < 0 ? h + 360 : h;
}

auto hueDistance(double a, double b) -> double {
    const double d = std::abs(a - b);
    return std::min(d, 360 - d);
}

auto makeStroke(Color c) -> std::unique_ptr<Stroke> {
    auto s = std::make_unique<Stroke>();
    s->setColor(c);
    s->setWidth(2.26);
    s->addPoint(Point(10, 10));
    s->addPoint(Point(100, 50));
    return s;
}
}  // namespace

TEST(AulaPrintVersion, darkInkIsUnchanged) {
    for (Color c: {Color(0, 0, 0), Color(230, 40, 40), Color(30, 100, 220), Color(20, 140, 60), Color(128, 128, 128)}) {
        EXPECT_EQ(inkForWhitePaper(c), c);
    }
}

TEST(AulaPrintVersion, lightInkBecomesReadableWithTheSameHue) {
    // The colors of the "Tizas" palette (without the grays)
    const Color chalks[] = {{255, 236, 110}, {255, 186, 90}, {255, 160, 190}, {255, 125, 115},
                            {200, 170, 255}, {140, 210, 255}, {120, 160, 255}, {165, 232, 140}};
    for (Color c: chalks) {
        const Color ink = inkForWhitePaper(c);
        EXPECT_GE(contrastOnWhite(ink), 3.0) << int(c.red) << " " << int(c.green) << " " << int(c.blue);
        // Yellow is moved a little towards gold on purpose
        EXPECT_LT(hueDistance(hueOf(ink), hueOf(c)), 25) << int(c.red) << " " << int(c.green) << " " << int(c.blue);
        EXPECT_EQ(ink.alpha, c.alpha);
    }
}

TEST(AulaPrintVersion, yellowAndOrangeStayDifferent) {
    const Color yellow = inkForWhitePaper(Color(255, 236, 110));
    const Color orange = inkForWhitePaper(Color(255, 186, 90));
    EXPECT_GT(hueDistance(hueOf(yellow), hueOf(orange)), 6);
}

TEST(AulaPrintVersion, whiteChalkBecomesDarkGray) {
    const Color ink = inkForWhitePaper(Color(245, 245, 238));
    EXPECT_GE(contrastOnWhite(ink), 10);
    EXPECT_LE(std::abs(int(ink.red) - int(ink.blue)), 6);  // still gray, not tinted
    // Light gray becomes a medium gray, lighter than the white chalk
    const Color gray = inkForWhitePaper(Color(205, 205, 205));
    EXPECT_GT(gray.red, ink.red);
    EXPECT_GE(contrastOnWhite(gray), 3.0);
}

TEST(AulaPrintVersion, convertPage) {
    XojPage page(595, 842);
    page.setBackgroundColor(Color(0x1f, 0x4a, 0x32));
    Layer* layer = page.getSelectedLayer();

    auto chalk = makeStroke(Color(245, 245, 238));
    LineStyle chalkStyle;
    chalkStyle.setChalk(true);
    chalk->setLineStyle(chalkStyle);
    Stroke* chalkPtr = chalk.get();
    layer->addElement(std::move(chalk));

    auto highlighter = makeStroke(Color(255, 236, 110));
    highlighter->setToolType(StrokeTool::HIGHLIGHTER);
    Stroke* highlighterPtr = highlighter.get();
    layer->addElement(std::move(highlighter));

    auto fill = makeStroke(Color(255, 160, 190));
    fill->setWidth(xoj::aula::fill::FILL_OUTLINE_WIDTH);
    fill->setFill(128);
    Stroke* fillPtr = fill.get();
    layer->addElement(std::move(fill));

    auto text = std::make_unique<Text>();
    text->setColor(Color(140, 210, 255));
    text->setText("v = 3 m/s");
    Text* textPtr = text.get();
    layer->addElement(std::move(text));

    auto image = std::make_unique<Image>();
    image->setColor(Color(255, 255, 255));
    Image* imagePtr = image.get();
    layer->addElement(std::move(image));

    convertPage(page);

    EXPECT_EQ(page.getBackgroundColor(), Colors::white);
    EXPECT_FALSE(chalkPtr->getLineStyle().isChalk());
    EXPECT_GE(contrastOnWhite(chalkPtr->getColor()), 10);
    EXPECT_EQ(highlighterPtr->getColor(), Color(255, 236, 110));
    EXPECT_EQ(fillPtr->getColor(), Color(255, 160, 190));
    EXPECT_GE(contrastOnWhite(textPtr->getColor()), 3.0);
    EXPECT_EQ(imagePtr->getColor(), Color(255, 255, 255));
}

TEST(AulaPrintVersion, theOriginalDocumentIsNotChanged) {
    DocumentHandler handler;
    Document doc(&handler);
    auto page = std::make_shared<XojPage>(595, 842);
    page->setBackgroundColor(Color(0, 0, 0));
    auto chalk = makeStroke(Color(255, 236, 110));
    LineStyle chalkStyle;
    chalkStyle.setChalk(true);
    chalk->setLineStyle(chalkStyle);
    Stroke* original = chalk.get();
    page->getSelectedLayer()->addElement(std::move(chalk));
    doc.addPage(page);

    DocumentHandler printHandler;
    auto print = makePrintVersion(doc, &printHandler);

    ASSERT_EQ(print->getPageCount(), 1U);
    EXPECT_EQ(print->getPage(0)->getBackgroundColor(), Colors::white);
    EXPECT_NE(print->getPage(0), page);
    // The open notebook keeps its board, its chalk and its colors
    EXPECT_EQ(page->getBackgroundColor(), Color(0, 0, 0));
    EXPECT_TRUE(original->getLineStyle().isChalk());
    EXPECT_EQ(original->getColor(), Color(255, 236, 110));
}
