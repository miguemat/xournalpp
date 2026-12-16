#include <cmath>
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

namespace {
using xoj::snapping::findSnap;
using xoj::snapping::SnapKind;
using xoj::snapping::SnapPoint;
using xoj::snapping::SnapQuery;

// A circle of center (200, 200) and radius 50, as the ellipse tool draws it (closed polyline)
auto makeCircle() -> std::unique_ptr<Stroke> {
    std::vector<Point> pts;
    for (int i = 0; i <= 72; ++i) {
        const double a = i * 2 * M_PI / 72;
        pts.emplace_back(200 + 50 * std::cos(a), 200 + 50 * std::sin(a));
    }
    return makeStroke(pts);
}

auto query(Point p, double radius = 10) -> SnapQuery {
    SnapQuery q;
    q.p = p;
    q.radius = radius;
    return q;
}
}  // namespace

TEST(EndpointSnapping, tangentFromAPointOutsideACircle) {
    auto circle = makeCircle();
    std::vector<const Stroke*> strokes = {circle.get()};
    // From S, at 100 from the center, the tangents touch the circle 60 degrees away from the direction of S
    auto q = query(Point(246, 178));
    q.from = SnapPoint{Point(200, 100)};
    auto r = findSnap(strokes, q);
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Tangent);
    EXPECT_NEAR(r.snap->p.x, 200 + 50 * std::sin(M_PI / 3), 0.3);
    EXPECT_NEAR(r.snap->p.y, 175, 0.3);

    // The other tangent
    q.p = Point(154, 178);
    r = findSnap(strokes, q);
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Tangent);
    EXPECT_NEAR(r.snap->p.x, 200 - 50 * std::sin(M_PI / 3), 0.3);

    // Without a start point there is no tangent: the point goes on the circle
    q.from.reset();
    r = findSnap(strokes, q);
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::OnLine);
}

TEST(EndpointSnapping, centerOfACircle) {
    auto circle = makeCircle();
    std::vector<const Stroke*> strokes = {circle.get()};
    auto r = findSnap(strokes, query(Point(204, 197)));
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Center);
    EXPECT_NEAR(r.snap->p.x, 200, 1e-6);
    EXPECT_NEAR(r.snap->p.y, 200, 1e-6);
}

TEST(EndpointSnapping, tangentLineFromAPointOnACircle) {
    auto circle = makeCircle();
    std::vector<const Stroke*> strokes = {circle.get()};
    // The line starts on top of the circle, where the tangent is horizontal
    auto q = query(Point(300, 154));
    q.from = SnapPoint{Point(200, 150), SnapKind::OnLine, Point(1, 0), true};
    auto r = findSnap(strokes, q);
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::TangentLine);
    EXPECT_NEAR(r.snap->p.x, 300, 1e-6);
    EXPECT_NEAR(r.snap->p.y, 150, 1e-6);

    // The perpendicular is the radius direction (the normal)
    q.p = Point(204, 60);
    r = findSnap(strokes, q);
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Perpendicular);
    EXPECT_NEAR(r.snap->p.x, 200, 1e-6);
    EXPECT_NEAR(r.snap->p.y, 60, 1e-6);
}

TEST(EndpointSnapping, extensionAndPerpendicularOfALine) {
    auto a = makeStroke({Point(0, 0), Point(100, 0)});
    std::vector<const Stroke*> strokes = {a.get()};
    auto q = query(Point(160, 4));
    q.from = SnapPoint{Point(100, 0), SnapKind::Endpoint, Point(1, 0), false};
    auto r = findSnap(strokes, q);
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Extension);
    EXPECT_NEAR(r.snap->p.y, 0, 1e-6);

    q.p = Point(97, 70);
    r = findSnap(strokes, q);
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Perpendicular);
    EXPECT_NEAR(r.snap->p.x, 100, 1e-6);

    // Far from both guides: nothing is forced
    q.p = Point(150, 50);
    EXPECT_FALSE(findSnap(strokes, q).snap.has_value());
}

TEST(EndpointSnapping, midpointWinsOverTheLine) {
    auto a = makeStroke({Point(0, 0), Point(100, 0)});
    std::vector<const Stroke*> strokes = {a.get()};
    auto r = findSnap(strokes, query(Point(53, 3)));
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Midpoint);
    EXPECT_NEAR(r.snap->p.x, 50, 1e-6);
}

TEST(EndpointSnapping, nearbyPointsForTheMarkers) {
    auto rect = makeStroke({Point(0, 0), Point(100, 0), Point(100, 50), Point(0, 50), Point(0, 0)});
    std::vector<const Stroke*> strokes = {rect.get()};
    auto q = query(Point(95, 10));
    q.showRadius = 45;
    auto r = findSnap(strokes, q);
    // Corners (100,0) and (100,50), midpoints (100,25) and (50,0)
    ASSERT_GE(r.nearby.size(), 3U);
    EXPECT_NEAR(r.nearby[0].p.x, 100, 1e-6);  // nearest first
    EXPECT_NEAR(r.nearby[0].p.y, 0, 1e-6);
}

TEST(EndpointSnapping, intersectionOfTwoStrokes) {
    auto a = makeStroke({Point(0, 0), Point(100, 100)});
    auto b = makeStroke({Point(0, 100), Point(100, 0)});
    std::vector<const Stroke*> strokes = {a.get(), b.get()};
    auto r = findSnap(strokes, query(Point(53, 46)));
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_EQ(r.snap->kind, SnapKind::Intersection);
    EXPECT_NEAR(r.snap->p.x, 50, 1e-6);
    EXPECT_NEAR(r.snap->p.y, 50, 1e-6);
}

TEST(EndpointSnapping, measurements) {
    using namespace xoj::snapping;
    // 72 points = 1 inch = 2.54 cm
    EXPECT_NEAR(lengthCm(Point(0, 0), Point(72, 0)), 2.54, 1e-9);
    EXPECT_NEAR(angleDeg(Point(0, 0), Point(10, 0)), 0, 1e-9);
    EXPECT_NEAR(angleDeg(Point(0, 0), Point(0, -10)), 90, 1e-9);  // up on the page
    EXPECT_NEAR(angleDeg(Point(0, 0), Point(-10, 10)), 225, 1e-9);
    EXPECT_NEAR(angleBetweenDeg(Point(1, 0), Point(0, 1)), 90, 1e-9);
    EXPECT_NEAR(angleBetweenDeg(Point(1, 0), Point(-1, 1)), 135, 1e-9);
    EXPECT_EQ(formatNumber(2.54), "2.5");
    EXPECT_EQ(formatNumber(-0.01), "0.0");
    EXPECT_EQ(formatNumber(-0.00001, 4), "0.0000");
    EXPECT_EQ(formatNumber(-0.5, 1), "-0.5");
}

TEST(EndpointSnapping, endsKnowTheirDirectionIntoTheStroke) {
    auto a = makeStroke({Point(0, 0), Point(100, 0)});
    std::vector<const Stroke*> strokes = {a.get()};
    auto r = findSnap(strokes, query(Point(98, 2)));
    ASSERT_TRUE(r.snap.has_value());
    EXPECT_NEAR(r.snap->away.x, -1, 1e-9);  // from (100,0) into the line
}
