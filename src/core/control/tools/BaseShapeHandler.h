/*
 * Xournal++
 *
 * Handles input of the ruler
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>  // for optional
#include <string>    // for string

#include <memory>  // for shared_ptr
#include <utility>  // for pair
#include <vector>   // for vector

#include <gdk/gdk.h>  // for GdkEventKey

#include "control/tools/EndpointSnapping.h"  // for SnapResult
#include "model/PageRef.h"  // for PageRef
#include "model/Point.h"    // for Point
#include "util/Range.h"     // for Range

#include "InputHandler.h"            // for InputHandler
#include "SnapToGridInputHandler.h"  // for SnapToGridInputHandler

class PositionInputData;

namespace xoj::util {
template <class T>
class DispatchPool;
}

namespace xoj::view {
class OverlayView;
class Repaintable;
class ShapeToolView;
};

enum DIRSET_MODIFIERS { NONE = 0, SET = 1, SHIFT = 1 << 1, CONTROL = 1 << 2 };


class BaseShapeHandler: public InputHandler {
public:
    BaseShapeHandler(Control* control, const PageRef& page, bool flipShift = false, bool flipControl = false);

    ~BaseShapeHandler() override;

    void onSequenceCancelEvent() override;
    bool onMotionNotifyEvent(const PositionInputData& pos, double zoom) override;
    void onButtonReleaseEvent(const PositionInputData& pos, double zoom) override;
    void onButtonPressEvent(const PositionInputData& pos, double zoom) override;
    void onButtonDoublePressEvent(const PositionInputData& pos, double zoom) override;
    bool onKeyPressEvent(const KeyEvent& event) override;
    bool onKeyReleaseEvent(const KeyEvent& event) override;

    std::unique_ptr<xoj::view::OverlayView> createView(xoj::view::Repaintable* parent) const override;

    const std::shared_ptr<xoj::util::DispatchPool<xoj::view::ShapeToolView>>& getViewPool() const;

    /**
     * @brief Get the shape's points.
     */
    const std::vector<Point>& getShape() const;

    /// Snapping to strokes ("magnet"), for the view: the point in use and the notable points near the pen
    const xoj::snapping::SnapResult& getSnapInfo() const { return snapInfo; }
    /// How the start point was attracted to a stroke, if it was
    const std::optional<xoj::snapping::SnapPoint>& getStartSnap() const { return startSnap; }
    const Point& getStartPoint() const { return startPoint; }
    /// Last zoom of an input event (markers have a fixed size on screen)
    double getLastZoom() const { return lastZoom; }
    /// Live measurement of the shape (length and angle, size...), empty if none, and where to show it
    const std::string& getMeasureLabel() const { return measureLabel; }
    const Point& getMeasureAnchor() const { return measureAnchor; }

    enum class MeasureKind { None, Line, Box, Ellipse };

private:
    /**
     * @brief Create the shape (to be drawn and added as a stroke), depending on the last event in
     * @return Pair [vector, range] where vector contains the points drawing the shape and range is the smallest range
     * containing all those points. WARNING: Stroke thickness is not taken into account.
     */
    virtual std::pair<std::vector<Point>, Range> createShape(bool isAltDown, bool isShiftDown, bool isControlDown) = 0;

    /**
     * @brief Update the current shape with the latest event info.
     *      Also warns the listeners about the change, usually triggering a redraw during the next screen update.
     */
    void updateShape(bool isAltDown, bool isShiftDown, bool isControlDown);

    /**
     * @brief Cancel the current shape creation: clears all data and wipes any drawing made
     */
    void cancelStroke();

    bool onKeyEvent(const KeyEvent& event, bool pressed);

protected:
    /**
     * modifyModifiersByDrawDir
     * @brief 	Toggle shift and control modifiers depending on initial drawing direction.
     */
    void modifyModifiersByDrawDir(double width, double height, double zoom, bool changeCursor = true);

protected:
    std::vector<Point> shape;

    /**
     * @brief Bounding box of the stroke after its last update
     *      WARNING: The stroke width is not taken into account (i.e. this is the snapping box)
     */
    Range lastSnappingRange;

    DIRSET_MODIFIERS drawModifierFixed = NONE;
    bool flipShift =
            false;  // use to reverse Shift key modifier action. i.e.  for separate Rectangle and Square Tool buttons.
    bool flipControl = false;  // use to reverse Control key modifier action.
    bool modShift = false;
    bool modControl = false;
    SnapToGridInputHandler snappingHandler;

    /**
     * Snapping to strokes ("magnet"): the point of an existing stroke that p is attracted to, if any, and the
     * notable points near p. Holding Alt turns it off.
     * @param asEnd whether p is the end of the shape (tangents and perpendiculars from the start point)
     */
    xoj::snapping::SnapResult snapToStrokes(const Point& p, double zoom, bool alt, bool asEnd) const;
    /// Extent of the snapping markers, in page coordinates
    Range computeMarkerRange() const;
    /// Forget the snapping markers (before the view is blitted to the page buffer)
    void clearSnapMarkers();
    /// Update measureLabel and measureAnchor from the current shape
    void updateMeasure();
    MeasureKind measureKind = MeasureKind::None;
    std::string measureLabel;
    Point measureAnchor;
    /// End point of the shape after all snapping, set by snapEndPoint()
    mutable Point lastEndPoint;
    /**
     * The end point of the shape: currPoint attracted to an existing stroke if it is near one, otherwise snapped
     * to the grid (and to the rotation if withRotation).
     */
    Point snapEndPoint(bool alt, bool withRotation) const;
    /// Whether currPoint was attracted to an existing stroke
    bool currPointOnStroke = false;
    /// Whether the shape is a line from startPoint to currPoint (tangents and perpendiculars make sense)
    bool lineLike = false;
    std::optional<xoj::snapping::SnapPoint> startSnap;
    xoj::snapping::SnapResult snapInfo;
    double lastZoom = 1;
    /// Extent of the markers drawn last, to be repainted when they change
    Range markerRange;

    Point currPoint;
    Point buttonDownPoint;  // used for tapSelect and filtering - never snapped to grid.
    Point startPoint;       // May be snapped to grid

    std::shared_ptr<xoj::util::DispatchPool<xoj::view::ShapeToolView>> viewPool;
};
