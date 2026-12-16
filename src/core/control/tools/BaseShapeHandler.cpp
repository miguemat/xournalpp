#include "BaseShapeHandler.h"

#include "control/tools/EndpointSnapping.h"  // for findSnapPoint

#include <cmath>   // for pow, NAN
#include <memory>  // for make_unique, __share...

#include <gdk/gdkkeysyms.h>  // for GDK_KEY_Alt_L, GDK_K...

#include "control/Control.h"                       // for Control
#include "control/layer/LayerController.h"         // for LayerController
#include "control/settings/Settings.h"             // for Settings
#include "control/tools/InputHandler.h"            // for InputHandler
#include "control/tools/SnapToGridInputHandler.h"  // for SnapToGridInputHandler
#include "gui/XournalppCursor.h"                   // for XournalppCursor
#include "gui/inputdevices/PositionInputData.h"    // for PositionInputData
#include "model/Document.h"                        // for Document
#include "model/Layer.h"                           // for Layer
#include "model/Stroke.h"                          // for Stroke
#include "model/XojPage.h"                         // for XojPage
#include "undo/InsertUndoAction.h"                 // for InsertUndoAction
#include "undo/UndoRedoHandler.h"                  // for UndoRedoHandler
#include "util/Assert.h"                           // for xoj_assert
#include "util/DispatchPool.h"                     // for DispatchPool
#include "view/overlays/ShapeToolView.h"           // for ShapeToolView


BaseShapeHandler::BaseShapeHandler(Control* control, const PageRef& page, bool flipShift, bool flipControl):
        InputHandler(control, page),
        flipShift(flipShift),
        flipControl(flipControl),
        snappingHandler(control->getSettings()),
        viewPool(std::make_shared<xoj::util::DispatchPool<xoj::view::ShapeToolView>>()) {
    snappingHandler.setPageRef(page);
}

BaseShapeHandler::~BaseShapeHandler() = default;

void BaseShapeHandler::updateShape(bool isAltDown, bool isShiftDown, bool isControlDown) {
    auto [shape, rg] = this->createShape(isAltDown, isShiftDown, isControlDown);
    std::swap(shape, this->shape);
    Range repaintRange = rg.unite(lastSnappingRange);
    lastSnappingRange = rg;
    updateMeasure();
    repaintRange.addPadding(0.5 * this->stroke->getWidth());
    Range newMarkerRange = computeMarkerRange();
    repaintRange = repaintRange.unite(newMarkerRange).unite(markerRange);
    markerRange = newMarkerRange;
    viewPool->dispatch(xoj::view::ShapeToolView::FLAG_DIRTY_REGION, repaintRange);
}

void BaseShapeHandler::cancelStroke() {
    this->shape.clear();
    Range repaintRange = this->lastSnappingRange;
    repaintRange.addPadding(0.5 * this->stroke->getWidth());
    repaintRange = repaintRange.unite(markerRange);
    clearSnapMarkers();
    this->viewPool->dispatchAndClear(xoj::view::ShapeToolView::FINALIZATION_REQUEST, repaintRange);
    this->lastSnappingRange = Range();
}

auto BaseShapeHandler::onKeyEvent(const KeyEvent& event, bool pressed) -> bool {
    bool isAltDown = event.state & GDK_MOD1_MASK;
    bool isShiftDown = event.state & GDK_SHIFT_MASK;
    bool isControlDown = event.state & GDK_CONTROL_MASK;
    // event->state contains the modifiers' states BEFORE the current event
    if (event.keyval == GDK_KEY_Shift_L || event.keyval == GDK_KEY_Shift_R) {
        isShiftDown = pressed;
    } else if (event.keyval == GDK_KEY_Control_L || event.keyval == GDK_KEY_Control_R) {
        isControlDown = pressed;
    } else if (event.keyval == GDK_KEY_Alt_L || event.keyval == GDK_KEY_Alt_R) {
        isAltDown = pressed;
    } else {
        return false;
    }
    this->updateShape(isAltDown, isShiftDown, isControlDown);

    return true;
}

auto BaseShapeHandler::onKeyPressEvent(const KeyEvent& event) -> bool { return onKeyEvent(event, true); }

auto BaseShapeHandler::onKeyReleaseEvent(const KeyEvent& event) -> bool { return onKeyEvent(event, false); }


auto BaseShapeHandler::onMotionNotifyEvent(const PositionInputData& pos, double zoom) -> bool {
    Point newPoint(pos.x / zoom, pos.y / zoom);
    if (!validMotion(newPoint, this->currPoint)) {
        return true;
    }
    this->lastZoom = zoom;
    this->snapInfo = snapToStrokes(newPoint, zoom, pos.isAltDown(), true);
    this->currPointOnStroke = this->snapInfo.snap.has_value();
    if (this->currPointOnStroke) {
        newPoint = this->snapInfo.snap->p;
    }
    this->currPoint = newPoint;

    this->updateShape(pos.isAltDown(), pos.isShiftDown(), pos.isControlDown());

    return true;
}

void BaseShapeHandler::onSequenceCancelEvent() { this->cancelStroke(); }

auto BaseShapeHandler::snapToStrokes(const Point& p, double zoom, bool alt, bool asEnd) const
        -> xoj::snapping::SnapResult {
    const auto& s = xoj::snapping::EndpointSnapSettings::instance();
    if (alt || !s.enabled || zoom <= 0) {
        return {};
    }
    Layer* layer = page->getSelectedLayer();
    if (!layer) {
        return {};
    }
    xoj::snapping::SnapQuery q;
    q.p = p;
    q.radius = s.radiusPx / zoom;
    q.midpointsAndCenters = s.midpointsAndCenters;
    q.intersections = s.intersections;
    q.snapToLines = s.snapToLines;
    q.tangents = s.tangents;
    if (asEnd && lineLike) {
        q.from = startSnap ? *startSnap : xoj::snapping::SnapPoint{startPoint};
    }
    q.showRadius = s.showMarkers ? 4 * q.radius : 0;
    return xoj::snapping::findSnap(*layer, q);
}

void BaseShapeHandler::clearSnapMarkers() {
    snapInfo = {};
    startSnap.reset();
    measureLabel.clear();
    markerRange = Range();
}

auto BaseShapeHandler::computeMarkerRange() const -> Range {
    Range rg;
    const double px = 1.0 / std::max(lastZoom, 1e-3);
    if (!measureLabel.empty()) {
        // the measurement goes above and to the right of its anchor
        rg.addPoint(measureAnchor.x, measureAnchor.y);
        rg.addPoint(measureAnchor.x + (40 + 8.0 * static_cast<double>(measureLabel.size())) * px,
                    measureAnchor.y - 46 * px);
        rg.addPadding(8 * px);
    }
    if (!xoj::snapping::EndpointSnapSettings::instance().showMarkers) {
        return rg;
    }
    for (const auto& n: snapInfo.nearby) {
        rg.addPoint(n.p.x, n.p.y);
    }
    if (startSnap) {
        rg.addPoint(startSnap->p.x, startSnap->p.y);
    }
    if (const auto& sn = snapInfo.snap) {
        rg.addPoint(sn->p.x, sn->p.y);
        // the name of the point, to the right and below
        rg.addPoint(sn->p.x + 140 * px, sn->p.y + 30 * px);
        if (sn->kind == xoj::snapping::SnapKind::TangentLine || sn->kind == xoj::snapping::SnapKind::Extension ||
            sn->kind == xoj::snapping::SnapKind::Perpendicular) {
            // the guide line goes a bit beyond the point
            rg.addPoint(startPoint.x, startPoint.y);
            rg.addPoint(sn->p.x + sn->dir.x * 60 * px, sn->p.y + sn->dir.y * 60 * px);
            rg.addPoint(sn->p.x - sn->dir.x * 60 * px, sn->p.y - sn->dir.y * 60 * px);
            rg.addPoint(startPoint.x - sn->dir.x * 60 * px, startPoint.y - sn->dir.y * 60 * px);
        }
    }
    rg.addPadding(12 * px);
    return rg;
}

auto BaseShapeHandler::snapEndPoint(bool alt, bool withRotation) const -> Point {
    if (this->currPointOnStroke) {
        lastEndPoint = this->currPoint;
    } else {
        lastEndPoint = withRotation ? snappingHandler.snap(this->currPoint, this->startPoint, alt) :
                                      snappingHandler.snapToGrid(this->currPoint, alt);
    }
    return lastEndPoint;
}

namespace {
/// Angles in whole degrees when they are whole (90°), otherwise with one decimal (37.5°)
auto formatAngle(double deg) -> std::string {
    const double rounded = std::round(deg);
    if (std::abs(deg - rounded) < 0.05) {
        return xoj::snapping::formatNumber(rounded == 360 ? 0 : rounded, 0) + "°";
    }
    return xoj::snapping::formatNumber(deg) + "°";
}
}  // namespace

void BaseShapeHandler::updateMeasure() {
    using namespace xoj::snapping;
    measureLabel.clear();
    if (!EndpointSnapSettings::instance().showMeasurements || shape.size() < 2) {
        return;
    }
    const Point& a = startPoint;
    const Point& b = lastEndPoint;
    switch (measureKind) {
        case MeasureKind::None:
            return;
        case MeasureKind::Line: {
            if (std::hypot(b.x - a.x, b.y - a.y) < 1e-6) {
                return;
            }
            measureLabel = formatNumber(lengthCm(a, b)) + " cm  ·  " + formatAngle(angleDeg(a, b));
            // Angle with the stroke the line starts from
            const Point v(b.x - a.x, b.y - a.y);
            if (startSnap && std::hypot(startSnap->away.x, startSnap->away.y) > 0.5) {
                measureLabel += "  ·  ∠ " + formatAngle(angleBetweenDeg(startSnap->away, v));
            } else if (startSnap && std::hypot(startSnap->dir.x, startSnap->dir.y) > 0.5) {
                double ang = angleBetweenDeg(startSnap->dir, v);
                ang = std::min(ang, 180 - ang);
                measureLabel += "  ·  ∠ " + formatAngle(ang);
            }
            measureAnchor = b;
            break;
        }
        case MeasureKind::Box: {
            const Point w(std::abs(b.x - a.x), std::abs(b.y - a.y));
            measureLabel = formatNumber(w.x * 2.54 / 72) + " × " + formatNumber(w.y * 2.54 / 72) + " cm";
            measureAnchor = b;
            break;
        }
        case MeasureKind::Ellipse: {
            const double w = lastSnappingRange.getWidth() * 2.54 / 72;
            const double h = lastSnappingRange.getHeight() * 2.54 / 72;
            if (std::abs(w - h) <= 0.01 * std::max(w, h)) {
                measureLabel = "r = " + formatNumber(w / 2) + " cm";
            } else {
                measureLabel = formatNumber(w) + " × " + formatNumber(h) + " cm";
            }
            measureAnchor = Point(lastSnappingRange.maxX, lastSnappingRange.minY);
            break;
        }
    }
}

void BaseShapeHandler::onButtonReleaseEvent(const PositionInputData& pos, double zoom) {
    control->getCursor()->activateDrawDirCursor(false);  // in case released within  fixate_Dir_Mods_Dist

    if (this->shape.size() <= 1) {
        // We need at least two points to make a stroke (it can be twice the same)
        this->cancelStroke();
        return;
    }

    Layer* layer = page->getSelectedLayer();

    UndoRedoHandler* undo = control->getUndoRedoHandler();

    stroke->setPointVector(this->shape, &lastSnappingRange);

    Range repaintRange = lastSnappingRange;
    repaintRange.addPadding(0.5 * this->stroke->getWidth());
    repaintRange = repaintRange.unite(markerRange);  // erase the snapping markers
    // The view is blitted to the page buffer on finalization: it must not draw the markers then
    clearSnapMarkers();
    this->viewPool->dispatchAndClear(xoj::view::ShapeToolView::FINALIZATION_REQUEST, repaintRange);

    undo->addUndoAction(std::make_unique<InsertUndoAction>(page, layer, stroke.get()));

    auto ptr = stroke.get();
    Document* doc = control->getDocument();
    doc->lock();
    layer->addElement(std::move(stroke));
    doc->unlock();
    page->fireElementChanged(ptr);

    control->getCursor()->updateCursor();
}

void BaseShapeHandler::onButtonPressEvent(const PositionInputData& pos, double zoom) {
    xoj_assert(this->viewPool->empty());
    this->buttonDownPoint.x = pos.x / zoom;
    this->buttonDownPoint.y = pos.y / zoom;

    this->lastZoom = zoom;
    this->snapInfo = snapToStrokes(this->buttonDownPoint, zoom, pos.isAltDown(), false);
    this->startSnap = this->snapInfo.snap;
    if (this->startSnap) {
        this->startPoint = this->startSnap->p;
    } else {
        this->startPoint = snappingHandler.snapToGrid(this->buttonDownPoint, pos.isAltDown());
    }
    this->currPoint = this->startPoint;
    this->currPointOnStroke = false;

    this->stroke = createStroke(this->control);
}

void BaseShapeHandler::onButtonDoublePressEvent(const PositionInputData&, double) {
    // nothing to do
}

void BaseShapeHandler::modifyModifiersByDrawDir(double width, double height, double zoom, bool changeCursor) {
    bool gestureShift = this->flipShift;
    bool gestureControl = this->flipControl;

    if (this->drawModifierFixed == NONE) {
        // User hasn't dragged out past DrawDirModsRadius  i.e. modifier not yet locked.
        gestureShift = (width < 0) != gestureShift;
        gestureControl = (height < 0) != gestureControl;

        this->modShift = this->modShift == !gestureShift;
        this->modControl = this->modControl == !gestureControl;

        double fixate_Dir_Mods_Dist = control->getSettings()->getDrawDirModsRadius() / zoom;
        xoj_assert(fixate_Dir_Mods_Dist > 0.0);
        if (std::abs(width) > fixate_Dir_Mods_Dist || std::abs(height) > fixate_Dir_Mods_Dist) {
            this->drawModifierFixed = static_cast<DIRSET_MODIFIERS>(SET | (gestureShift ? SHIFT : NONE) |
                                                                    (gestureControl ? CONTROL : NONE));
            if (changeCursor) {
                control->getCursor()->activateDrawDirCursor(false);
            }
        } else {
            if (changeCursor) {
                control->getCursor()->activateDrawDirCursor(true, this->modShift, this->modControl);
            }
        }
    } else {
        gestureShift = gestureShift == !(this->drawModifierFixed & SHIFT);
        gestureControl = gestureControl == !(this->drawModifierFixed & CONTROL);
        this->modShift = this->modShift == !gestureShift;
        this->modControl = this->modControl == !gestureControl;
    }
}

auto BaseShapeHandler::getShape() const -> const std::vector<Point>& { return this->shape; }

auto BaseShapeHandler::createView(xoj::view::Repaintable* parent) const -> std::unique_ptr<xoj::view::OverlayView> {
    return std::make_unique<xoj::view::ShapeToolView>(this, parent);
}

auto BaseShapeHandler::getViewPool() const
        -> const std::shared_ptr<xoj::util::DispatchPool<xoj::view::ShapeToolView>>& {
    return viewPool;
}
