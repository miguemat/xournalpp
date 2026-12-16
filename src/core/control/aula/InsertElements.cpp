#include "InsertElements.h"

#include <algorithm>  // for max
#include <memory>     // for make_unique

#include "control/Control.h"                   // for Control
#include "control/tools/EditSelection.h"       // for EditSelection, SelectionFactory
#include "gui/MainWindow.h"                    // for MainWindow
#include "gui/PageView.h"                      // for XojPageView
#include "gui/XournalView.h"                   // for XournalView
#include "model/Document.h"                    // for Document
#include "model/ElementInsertionPosition.h"    // for InsertionOrder
#include "model/Layer.h"                       // for Layer
#include "model/XojPage.h"                     // for XojPage
#include "undo/AddUndoAction.h"                // for AddUndoAction
#include "undo/UndoRedoHandler.h"              // for UndoRedoHandler
#include "util/Range.h"                        // for Range
#include "util/Util.h"                         // for npos

namespace xoj::aula {

auto insertAsSelection(Control* ctrl, std::vector<ElementPtr> elements) -> bool {
    MainWindow* win = ctrl->getWindow();
    if (!win || elements.empty()) {
        return false;
    }
    const auto pNr = ctrl->getCurrentPageNo();
    if (pNr == npos) {
        return false;
    }
    XournalView* xournal = win->getXournal();
    xournal->clearSelection();

    Document* doc = ctrl->getDocument();
    doc->lock();
    PageRef page = doc->getPage(pNr);
    XojPageView* view = xournal->getViewFor(pNr);
    if (!page || !view) {
        doc->unlock();
        return false;
    }
    Layer* layer = page->getSelectedLayer();
    doc->unlock();

    // Move the elements to the paste target first: a floating selection is drawn where its elements are
    Range box;
    for (const auto& e: elements) {
        box = box.unite(Range(e->getBoundingBox()));
    }
    double x = 0;
    double y = 0;
    xournal->getPasteTarget(x, y);
    x = std::max(0.0, x - box.getWidth() / 2);
    y = std::max(0.0, y - box.getHeight() / 2);
    for (auto& e: elements) {
        e->move(x - box.minX, y - box.minY);
    }

    auto undo = std::make_unique<AddUndoAction>(page, false);
    InsertionOrder order;
    order.reserve(elements.size());
    for (auto& e: elements) {
        undo->addElement(layer, e.get(), std::numeric_limits<Element::Index>::max());
        order.emplace_back(std::move(e));
    }
    ctrl->getUndoRedoHandler()->addUndoAction(std::move(undo));

    auto [selection, bounds] = SelectionFactory::createFromFloatingElements(ctrl, page, layer, view, std::move(order));
    page->fireRangeChanged(bounds);
    xournal->setSelection(selection.release());
    return true;
}

}  // namespace xoj::aula
