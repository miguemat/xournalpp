/*
 * Xournal++
 *
 * OCR Live: converts handwriting to text while writing
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <memory>    // for unique_ptr, shared_ptr
#include <optional>  // for optional
#include <string>    // for string
#include <vector>    // for vector

#include <glib.h>  // for guint

#include "model/PageRef.h"    // for PageRef
#include "util/Rectangle.h"   // for Rectangle
#include "util/Color.h"       // for Color

#include "HandwritingRecognizer.h"  // for HandwritingRecognizer, InkStroke
#include "OcrLiveSettings.h"        // for OcrLiveSettings

class Control;
class Layer;
class Stroke;
class Text;

namespace xoj::ocr {

/**
 * While OCR Live is enabled, the pen strokes are grouped line by line. After a pause (or when the user starts writing
 * somewhere else), the line is sent to the handwriting recognizer and replaced by a text element using the default
 * font, size and color of OCR Live. The replacement is a single undo step: undoing it brings the handwriting back.
 *
 * Groups that are taller than a line of text are considered drawings and are left untouched.
 */
class OcrLiveController {
public:
    explicit OcrLiveController(Control* control);
    ~OcrLiveController();
    OcrLiveController(const OcrLiveController&) = delete;
    OcrLiveController& operator=(const OcrLiveController&) = delete;

    auto isEnabled() const -> bool { return enabled; }
    void setEnabled(bool enable);

    auto getSettings() const -> const OcrLiveSettings& { return settings; }
    /// Apply and save new settings
    void setSettings(OcrLiveSettings newSettings);

    /// Called for every finished stroke (see Control::fireStrokeFinished)
    void onStrokeFinished(const PageRef& page, Layer* layer, Stroke* stroke);

    /// Convert the pending lines now, without waiting for the pause
    void flush();

    /// A line of handwriting waiting for recognition
    struct Line {
        PageRef page;
        Layer* layer = nullptr;
        std::vector<const Stroke*> strokes;
        /// Bounding box of each stroke when it was added, to detect strokes that were replaced in the meantime
        std::vector<xoj::util::Rectangle<double>> strokeBoxes;
        xoj::util::Rectangle<double> bounds;
        Color color{0xff000000U};
    };

    /**
     * Smallest line height used to decide whether a stroke continues a line. Without it, a line that starts with a
     * small stroke (a dot, an accent, a piece of a letter) has a tiny tolerance and every following stroke would
     * start a new line, so that each stroke would be converted alone.
     */
    static constexpr double MIN_LINE_HEIGHT = 20;
    /// Groups smaller than this (in both directions, in points) are not converted: a lone dot is not text
    static constexpr double MIN_GROUP_SIZE = 6;

    /// Whether a stroke with the given bounds continues the line (exposed for unit tests)
    static auto continuesLine(const xoj::util::Rectangle<double>& line, const xoj::util::Rectangle<double>& stroke)
            -> bool;
    /// Whether a group of strokes is big enough to be converted (exposed for unit tests)
    static auto isConvertible(const xoj::util::Rectangle<double>& bounds, double maxLineHeight) -> bool;
    /// Font size used in automatic mode for handwriting of the given height (exposed for unit tests)
    static auto automaticFontSize(double handwritingHeight) -> double;

    /**
     * Replace the strokes of the line by a text element. Strokes that are no longer in the layer (e.g. erased or undone
     * in the meantime) are ignored. Returns the inserted text element, or nullptr if nothing was replaced.
     */
    auto replaceByText(const Line& line, const std::string& text) -> Text*;

private:
    /// The page is still in the current document and the layer still on the page
    auto isStillValid(const Line& line) const -> bool;
    /// The stroke is still in the layer of the line, unchanged
    static auto isStrokeStillThere(const Line& line, size_t i) -> bool;

    void scheduleFlush();
    /// Send one line to the recognizer
    void convertLine(Line line);
    void cancelTimer();
    auto ensureRecognizer() -> bool;
    void reportError(const std::string& message);

private:
    Control* control;
    OcrLiveSettings settings;
    bool enabled = false;

    std::unique_ptr<HandwritingRecognizer> recognizer;
    std::optional<Line> pending;
    /// Finished lines waiting for the "convert now" action (mode "manual")
    std::vector<Line> waiting;
    guint timeoutId = 0;
    bool errorShown = false;

    /// Shared with the recognition callbacks: set to false when this controller is destroyed
    std::shared_ptr<bool> alive;
};

}  // namespace xoj::ocr
