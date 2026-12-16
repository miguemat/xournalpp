#include "OcrLiveController.h"

#include <algorithm>  // for clamp, max, min
#include <cmath>      // for isfinite
#include <utility>    // for move

#include "control/Control.h"         // for Control
#include "control/ToolEnums.h"       // for DRAWING_TYPE_DEFAULT
#include "control/ToolHandler.h"     // for ToolHandler
#include "gui/GladeSearchpath.h"     // for GladeSearchpath
#include "model/Document.h"          // for Document
#include "model/Font.h"              // for XojFont
#include "model/Layer.h"             // for Layer
#include "model/Stroke.h"            // for Stroke, StrokeTool
#include "model/Text.h"              // for Text
#include "model/XojPage.h"           // for XojPage
#include "undo/DeleteUndoAction.h"   // for DeleteUndoAction
#include "undo/GroupUndoAction.h"    // for GroupUndoAction
#include "undo/InsertUndoAction.h"   // for InsertUndoAction
#include "undo/UndoRedoHandler.h"    // for UndoRedoHandler
#include "util/Range.h"              // for Range
#include "util/Util.h"               // for npos
#include "util/XojMsgBox.h"          // for XojMsgBox
#include "util/i18n.h"               // for _

namespace xoj::ocr {

namespace {
/// Undo action of a conversion: the handwriting is deleted and the text inserted
class OcrUndoAction: public GroupUndoAction {
public:
    auto getText() -> std::string override { return _("Convert handwriting to text"); }
};
}  // namespace

OcrLiveController::OcrLiveController(Control* control): control(control), alive(std::make_shared<bool>(true)) {
    settings.load(OcrLiveSettings::defaultFile());
}

OcrLiveController::~OcrLiveController() {
    *alive = false;
    cancelTimer();
}

void OcrLiveController::setEnabled(bool enable) {
    if (enable == enabled) {
        return;
    }
    enabled = enable;
    errorShown = false;
    if (!enabled) {
        // Keep the handwriting of the line that was not converted yet
        cancelTimer();
        pending.reset();
        waiting.clear();
        recognizer.reset();
    } else {
        ensureRecognizer();
    }
}

void OcrLiveController::setSettings(OcrLiveSettings newSettings) {
    flush();
    settings = std::move(newSettings);
    settings.save(OcrLiveSettings::defaultFile());
    recognizer.reset();
    errorShown = false;
    if (enabled) {
        ensureRecognizer();
    }
}

auto OcrLiveController::ensureRecognizer() -> bool {
    if (recognizer) {
        return true;
    }
    std::string error;
    fs::path resourceDir;
    if (auto* glade = control->getGladeSearchPath()) {
        resourceDir = glade->getFirstSearchPath() / ".." / "resources" / "ocr";
    }
    recognizer = createRecognizer(settings, resourceDir, error);
    if (!recognizer) {
        reportError(error);
        return false;
    }
    return true;
}

void OcrLiveController::reportError(const std::string& message) {
    g_warning("OCR Live: %s", message.c_str());
    if (!errorShown) {
        // Only once per activation, so that writing is not interrupted for every line
        errorShown = true;
        XojMsgBox::showErrorToUser(control->getGtkWindow(), std::string(_("OCR Live: ")) + message);
    }
}

auto OcrLiveController::continuesLine(const xoj::util::Rectangle<double>& line,
                                      const xoj::util::Rectangle<double>& stroke) -> bool {
    const double lineHeight = std::max(line.height, MIN_LINE_HEIGHT);
    const double strokeCenter = stroke.y + stroke.height / 2;

    // Vertically: the center of the stroke lies in the line, with some tolerance for accents, dots and descenders
    const double tolerance = 0.5 * lineHeight;
    const bool verticalMatch = strokeCenter >= line.y - tolerance && strokeCenter <= line.y + line.height + tolerance;

    // Horizontally: the stroke starts at most a few letters after the end of the line and does not start far before it
    const double maxGap = 3.0 * lineHeight;
    const bool horizontalMatch =
            stroke.x <= line.x + line.width + maxGap && stroke.x + stroke.width >= line.x - lineHeight;

    return verticalMatch && horizontalMatch;
}

auto OcrLiveController::isConvertible(const xoj::util::Rectangle<double>& bounds, double maxLineHeight) -> bool {
    if (bounds.height > maxLineHeight) {
        return false;  // too tall for a line of text: most likely a drawing
    }
    return bounds.width >= MIN_GROUP_SIZE || bounds.height >= MIN_GROUP_SIZE;
}

auto OcrLiveController::automaticFontSize(double handwritingHeight) -> double {
    if (!std::isfinite(handwritingHeight)) {
        return 12;
    }
    // Handwriting is usually a bit larger than the glyphs of a font of the same size
    return std::clamp(handwritingHeight * 0.9, 8.0, 120.0);
}

auto OcrLiveController::isStillValid(const Line& line) const -> bool {
    Document* doc = control->getDocument();
    if (!doc || !line.page || doc->indexOf(line.page) == npos) {
        return false;  // e.g. another document was opened during the pause
    }
    for (const Layer* l: line.page->getLayersView()) {
        if (l == line.layer) {
            return true;
        }
    }
    return false;  // the layer was deleted
}

auto OcrLiveController::isStrokeStillThere(const Line& line, size_t i) -> bool {
    const Stroke* s = line.strokes[i];
    // Comparing the bounding box guards against a new stroke allocated at the address of an erased one
    return line.layer->indexOf(s) != Element::InvalidIndex && s->getBoundingBox() == line.strokeBoxes[i];
}

void OcrLiveController::onStrokeFinished(const PageRef& page, Layer* layer, Stroke* stroke) {
    if (!enabled || !stroke || !layer || !page) {
        return;
    }
    // Only plain pen strokes: not the highlighter, nor the shape tools
    if (stroke->getToolType() != StrokeTool::PEN ||
        control->getToolHandler()->getDrawingType() != DRAWING_TYPE_DEFAULT) {
        return;
    }

    const auto box = stroke->getBoundingBox();
    if (pending && (pending->page != page || pending->layer != layer || !continuesLine(pending->bounds, box))) {
        // The user started another line
        Line finished = std::move(*pending);
        pending.reset();
        if (settings.mode == "manual") {
            waiting.push_back(std::move(finished));
        } else {
            convertLine(std::move(finished));
        }
    }

    if (!pending) {
        pending = Line{page, layer, {}, {}, box, stroke->getColor()};
    } else {
        pending->bounds.unite(box);
    }
    pending->strokes.push_back(stroke);
    pending->strokeBoxes.push_back(box);
    scheduleFlush();
}

void OcrLiveController::scheduleFlush() {
    cancelTimer();
    if (settings.mode != "pause") {
        return;  // converted when another line starts, or on demand
    }
    timeoutId = g_timeout_add(settings.delayMs, +[](gpointer data) -> gboolean {
        auto* self = static_cast<OcrLiveController*>(data);
        self->timeoutId = 0;
        self->flush();
        return G_SOURCE_REMOVE;
    }, this);
}

void OcrLiveController::cancelTimer() {
    if (timeoutId) {
        g_source_remove(timeoutId);
        timeoutId = 0;
    }
}

void OcrLiveController::flush() {
    cancelTimer();
    auto lines = std::move(waiting);
    waiting.clear();
    if (pending) {
        lines.push_back(std::move(*pending));
        pending.reset();
    }
    for (auto& line: lines) {
        convertLine(std::move(line));
    }
}

void OcrLiveController::convertLine(Line line) {
    if (!isConvertible(line.bounds, settings.maxLineHeight)) {
        // A drawing (too tall) or a lone dot: keep it as it is
        return;
    }
    if (!isStillValid(line) || !ensureRecognizer()) {
        return;
    }

    std::vector<InkStroke> ink;
    ink.reserve(line.strokes.size());
    for (size_t i = 0; i < line.strokes.size(); ++i) {
        // The strokes may have been erased or undone during the pause
        if (!isStrokeStillThere(line, i)) {
            continue;
        }
        const Stroke* s = line.strokes[i];
        InkStroke points;
        points.reserve(s->getPointCount());
        for (const auto& p: s->getPointVector()) {
            points.push_back({p.x, p.y});
        }
        ink.push_back(std::move(points));
    }
    if (ink.empty()) {
        return;
    }

    std::weak_ptr<bool> weakAlive = alive;
    recognizer->recognize(std::move(ink), settings.language,
                          [this, weakAlive, line = std::move(line)](RecognitionResult result) {
                              auto token = weakAlive.lock();
                              if (!token || !*token) {
                                  return;  // the controller was destroyed in the meantime
                              }
                              if (!result.ok) {
                                  reportError(result.error);
                                  return;
                              }
                              if (!enabled || result.text.empty() || !isStillValid(line)) {
                                  return;
                              }
                              replaceByText(line, result.text);
                          });
}

auto OcrLiveController::replaceByText(const Line& line, const std::string& textContent) -> Text* {
    Document* doc = control->getDocument();

    auto text = std::make_unique<Text>();
    text->setText(textContent);
    const double size = settings.fontSize > 0 ? settings.fontSize : automaticFontSize(line.bounds.height);
    text->setFont(XojFont(settings.fontName, size));
    text->setColor(settings.usePenColor ? line.color : Color(0xff000000U | settings.fixedColor));

    // Same left edge as the handwriting, vertically centered on it
    const auto natural = text->getBoundingBox();
    text->move(line.bounds.x - natural.x, line.bounds.y + (line.bounds.height - natural.height) / 2 - natural.y);

    auto deleteAction = std::make_unique<DeleteUndoAction>(line.page, false);
    Range range(line.bounds);

    doc->lock();
    bool removedAny = false;
    for (size_t i = 0; i < line.strokes.size(); ++i) {
        if (!isStrokeStillThere(line, i)) {
            continue;
        }
        auto removed = line.layer->removeElement(line.strokes[i]);
        deleteAction->addElement(line.layer, std::move(removed.e), removed.pos);
        removedAny = true;
    }
    if (!removedAny) {
        doc->unlock();
        return nullptr;
    }
    Text* textPtr = text.get();
    range = range.unite(Range(textPtr->getBoundingBox()));
    line.layer->addElement(std::move(text));
    doc->unlock();

    auto group = std::make_unique<OcrUndoAction>();
    group->addAction(std::move(deleteAction));
    group->addAction(std::make_unique<InsertUndoAction>(line.page, line.layer, textPtr));
    control->getUndoRedoHandler()->addUndoAction(std::move(group));

    line.page->fireRangeChanged(range);
    return textPtr;
}

}  // namespace xoj::ocr
