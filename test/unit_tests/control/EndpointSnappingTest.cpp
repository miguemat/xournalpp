#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "control/tools/EndpointSnapping.h"
#include "model/Point.h"
#include "model/Stroke.h"

using xoj::snapping::findSnapPoint;

namespace {
auto makeStroke(std::vector<Point> pts) -> std::unique_ptr<Stroke> {
    auto s = std::make_unique<Stroke>();
    s->setWidth(1);
    for (auto& p: pts) {
        s->addPoint(p);
    }
    return s;
}

auto curve(double x0, double y0, int n) -> std::vector<Point> {
    std::vector<Point> pts;
    for (int i = 0; i < n; ++i) {
        pts.emplace_back(x0 + i * 5.0, y0 + (i % 2));
    }
    return pts;
}
}  // namespace

TEST(EndpointSnapping, attractsToNearEndOfALine) {
    auto line = makeStroke({Point(100, 100), Point(200, 100)});
    std::vector<const Stroke*> strokes = {line.get()};

    auto p = findSnapPoint(strokes, Point(203, 104), 10, true);
    ASSERT_TRUE(p.has_value());
    EXPECT_DOUBLE_EQ(p->x, 200);
    EXPECT_DOUBLE_EQ(p->y, 100);

    p = findSnapPoint(strokes, Point(96, 98), 10, true);
    ASSERT_TRUE(p.has_value());
    EXPECT_DOUBLE_EQ(p->x, 100);
}

TEST(EndpointSnapping, farAwayIsNotForced) {
    auto line = makeStroke({Point(100, 100), Point(200, 100)});
    std::vector<const Stroke*> strokes = {line.get()};
    EXPECT_FALSE(findSnapPoint(strokes, Point(215, 100), 10, true).has_value());
    EXPECT_FALSE(findSnapPoint(strokes, Point(150, 130), 10, true).has_value());
}

TEST(EndpointSnapping, endsWinOverLines) {
    // The point is 4 from the line of the first stroke and 6 from the end of the second: the end wins
    auto a = makeStroke({Point(0, 0), Point(100, 0)});
    auto b = makeStroke({Point(50, 10), Point(50, 60)});
    std::vector<const Stroke*> strokes = {a.get(), b.get()};
    auto p = findSnapPoint(strokes, Point(50, 4), 10, true);
    ASSERT_TRUE(p.has_value());
    EXPECT_DOUBLE_EQ(p->x, 50);
    EXPECT_DOUBLE_EQ(p->y, 10);
}

TEST(EndpointSnapping, attractsToLineWhenEnabled) {
    auto a = makeStroke({Point(0, 0), Point(100, 0)});
    std::vector<const Stroke*> strokes = {a.get()};
    auto p = findSnapPoint(strokes, Point(40, 5), 10, true);
    ASSERT_TRUE(p.has_value());
    EXPECT_DOUBLE_EQ(p->x, 40);
    EXPECT_DOUBLE_EQ(p->y, 0);
    EXPECT_FALSE(findSnapPoint(strokes, Point(40, 5), 10, false).has_value());
}

TEST(EndpointSnapping, cornersOfShapes) {
    auto rect = makeStroke({Point(0, 0), Point(100, 0), Point(100, 50), Point(0, 50), Point(0, 0)});
    std::vector<const Stroke*> strokes = {rect.get()};
    auto p = findSnapPoint(strokes, Point(97, 53), 10, true);
    ASSERT_TRUE(p.has_value());
    EXPECT_DOUBLE_EQ(p->x, 100);
    EXPECT_DOUBLE_EQ(p->y, 50);
}

TEST(EndpointSnapping, freehandOnlyEndsAreCorners) {
    // A hand-drawn stroke has many points: only its two ends attract as corners, the rest is its line
    auto s = makeStroke(curve(0, 0, 30));
    std::vector<const Stroke*> strokes = {s.get()};
    auto p = findSnapPoint(strokes, Point(147, 3), 10, false);
    ASSERT_TRUE(p.has_value());
    EXPECT_DOUBLE_EQ(p->x, 145);  // last point (29 * 5)
    EXPECT_FALSE(findSnapPoint(strokes, Point(70, 3), 10, false).has_value());
}
