#include <cmath>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "control/aula/RegionFill.h"
#include "model/Image.h"
#include "model/Stroke.h"

using namespace xoj::aula::fill;

namespace {
auto circle(double cx, double cy, double r, double gapDeg = 0) -> std::unique_ptr<Stroke> {
    auto s = std::make_unique<Stroke>();
    s->setWidth(1.4);
    for (int i = 0; i <= 120; ++i) {
        const double a = gapDeg * M_PI / 180 + i * (2 * M_PI - 2 * gapDeg * M_PI / 180) / 120;
        s->addPoint(Point(cx + r * std::cos(a), cy + r * std::sin(a)));
    }
    return s;
}

auto area(const std::vector<Point>& loop) -> double {
    double a = 0;
    for (size_t i = 0; i < loop.size(); ++i) {
        const auto& p = loop[i];
        const auto& q = loop[(i + 1) % loop.size()];
        a += p.x * q.y - q.x * p.y;
    }
    return a / 2;
}
}  // namespace

TEST(RegionFill, insideACircle) {
    auto c = circle(200, 200, 50);
    RegionError err;
    auto r = findRegion({c.get()}, 595, 842, Point(200, 200), 1, err);
    ASSERT_TRUE(r) << static_cast<int>(err);
    EXPECT_EQ(r->loops.size(), 1U);
    // the fill reaches a little under the line: area close to π·50²
    EXPECT_NEAR(std::abs(area(r->loops[0])), M_PI * 50 * 50, 0.06 * M_PI * 50 * 50);
    EXPECT_NEAR(r->bounds.minX, 150, 2.5);
    EXPECT_NEAR(r->bounds.maxX, 250, 2.5);
}

TEST(RegionFill, ringHasAHole) {
    auto outer = circle(200, 200, 60);
    auto inner = circle(200, 200, 25);
    RegionError err;
    auto r = findRegion({outer.get(), inner.get()}, 595, 842, Point(200, 158), 1, err);
    ASSERT_TRUE(r);
    ASSERT_EQ(r->loops.size(), 2U);
    // the hole turns the other way
    EXPECT_LT(area(r->loops[0]) * area(r->loops[1]), 0);
    // inside the hole is another region
    auto hole = findRegion({outer.get(), inner.get()}, 595, 842, Point(200, 200), 1, err);
    ASSERT_TRUE(hole);
    EXPECT_LT(std::abs(area(hole->loops[0])), M_PI * 30 * 30);
}

TEST(RegionFill, smallGapsAreClosed) {
    // A circle with an opening of about 3 points
    auto c = circle(200, 200, 50, 2);
    RegionError err;
    auto closed = findRegion({c.get()}, 595, 842, Point(200, 200), 3, err);
    ASSERT_TRUE(closed);
    EXPECT_LT(std::abs(area(closed->loops[0])), 1.2 * M_PI * 50 * 50);
    // without gap closing it leaks to the whole page
    auto open = findRegion({c.get()}, 595, 842, Point(200, 200), 0, err);
    ASSERT_TRUE(open);
    EXPECT_GT(std::abs(area(open->loops[0])), 595 * 842 * 0.5);
}

TEST(RegionFill, clickOnALine) {
    auto c = circle(200, 200, 50);
    RegionError err;
    EXPECT_FALSE(findRegion({c.get()}, 595, 842, Point(250, 200), 1, err));
    EXPECT_EQ(err, RegionError::OnLine);
}

TEST(RegionFill, fillElements) {
    auto outer = circle(200, 200, 60);
    auto inner = circle(200, 200, 25);
    RegionError err;
    auto r = findRegion({outer.get(), inner.get()}, 595, 842, Point(200, 158), 1, err);
    ASSERT_TRUE(r);

    FillStyle solid;
    auto e = makeFill(*r, solid);
    ASSERT_EQ(e->getType(), ELEMENT_STROKE);
    auto* s = static_cast<Stroke*>(e.get());
    EXPECT_TRUE(isBucketFill(*s));
    EXPECT_FALSE(isBucketFill(*outer));
    // A solid fill is not a wall for the next fill
    auto again = findRegion({outer.get(), inner.get(), s}, 595, 842, Point(200, 158), 1, err);
    ASSERT_TRUE(again);
    EXPECT_NEAR(std::abs(area(again->loops[0])), std::abs(area(r->loops[0])), 1);

    FillStyle hatch;
    hatch.pattern = Pattern::CrossHatch;
    auto img = makeFill(*r, hatch);
    ASSERT_EQ(img->getType(), ELEMENT_IMAGE);
    const auto box = img->getBoundingBox();
    EXPECT_NEAR(box.x, r->bounds.minX, 0.5);
    EXPECT_NEAR(box.width, r->bounds.getWidth(), 0.5);
}

#include <cstdlib>
#include <fstream>
#include <string>

TEST(RegionFill, mixLikePaint) {
    auto c = circle(200, 200, 50);
    RegionError err;
    auto r = findRegion({c.get()}, 595, 842, Point(200, 200), 1, err);
    ASSERT_TRUE(r);

    FillStyle st;
    st.mix = true;
    auto solid = makeFill(*r, st);
    ASSERT_EQ(solid->getType(), ELEMENT_STROKE);
    EXPECT_EQ(static_cast<Stroke*>(solid.get())->getToolType(), StrokeTool::HIGHLIGHTER);
    EXPECT_TRUE(isBucketFill(*static_cast<Stroke*>(solid.get())));

    st.pattern = Pattern::ColoredPencil;
    auto img = makeFill(*r, st);
    ASSERT_EQ(img->getType(), ELEMENT_IMAGE);
    auto* image = static_cast<Image*>(img.get());
    EXPECT_TRUE(image->blendsLikeHighlighter());
    EXPECT_NE(image->getImage(), nullptr);  // the PNG with the extra chunk is still valid

    st.mix = false;
    auto plain = makeFill(*r, st);
    EXPECT_FALSE(static_cast<Image*>(plain.get())->blendsLikeHighlighter());
}

TEST(RegionFill, allStylesRender) {
    auto c = circle(200, 200, 50);
    RegionError err;
    auto r = findRegion({c.get()}, 595, 842, Point(200, 200), 1, err);
    ASSERT_TRUE(r);
    const char* dump = std::getenv("XOPP_FILL_DUMP");
    for (int i = 0; i < PATTERN_COUNT; ++i) {
        FillStyle st;
        st.pattern = static_cast<Pattern>(i);
        st.opacity = 0.5;
        auto e = makeFill(*r, st);
        ASSERT_TRUE(e) << i;
        EXPECT_FALSE(std::string(patternName(st.pattern)).empty());
        if (e->getType() == ELEMENT_IMAGE) {
            auto* img = static_cast<Image*>(e.get());
            ASSERT_NE(img->getImage(), nullptr) << i;
            if (dump) {
                std::ofstream(std::string(dump) + "/fill-" + std::to_string(i) + ".png", std::ios::binary)
                        << img->getBinaryData();
            }
        }
    }
    // the same region gives the same strokes (no surprises when redoing)
    FillStyle hand;
    hand.pattern = Pattern::HandHatch;
    EXPECT_EQ(static_cast<Image*>(makeFill(*r, hand).get())->getBinaryData(),
              static_cast<Image*>(makeFill(*r, hand).get())->getBinaryData());
}
