/*
 * Xournal++
 *
 * Interface of the handwriting recognition engines used by OCR Live
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <functional>  // for function
#include <memory>      // for unique_ptr
#include <string>      // for string
#include <vector>      // for vector

#include "filesystem.h"  // for path

namespace xoj::ocr {

struct OcrLiveSettings;

/// A point of a stroke, in page coordinates (PostScript points, 1/72 inch)
struct InkPoint {
    double x;
    double y;
};
using InkStroke = std::vector<InkPoint>;

struct RecognitionResult {
    bool ok = false;
    std::string text;   ///< Recognized text (UTF-8), when ok
    std::string error;  ///< Error description, when !ok
};

using RecognitionCallback = std::function<void(RecognitionResult)>;

class HandwritingRecognizer {
public:
    virtual ~HandwritingRecognizer() = default;

    /// Human readable name of the engine
    virtual auto getName() const -> std::string = 0;

    /**
     * Recognize one line of handwriting.
     * The callback is always called on the main thread (possibly before this function returns). It is not called if
     * the recognizer is destroyed before the result is available.
     */
    virtual void recognize(std::vector<InkStroke> strokes, const std::string& language, RecognitionCallback cb) = 0;
};

/**
 * Create the recognizer selected in the settings. Returns nullptr if the engine is not available on this platform or
 * not configured; in that case, `error` describes the problem. `resourceDir` is the folder of the helper scripts
 * shipped with Xournal++ (share/xournalpp/resources/ocr).
 */
auto createRecognizer(const OcrLiveSettings& settings, const fs::path& resourceDir, std::string& error)
        -> std::unique_ptr<HandwritingRecognizer>;

/**
 * Split a command line the way Windows users write it: arguments are separated by spaces, double quotes group an
 * argument containing spaces, and backslashes are kept as they are (they are path separators, not escapes).
 * Example: "C:\Program Files\Python\python.exe" C:\ocr\reco.py --lang es
 */
auto splitWindowsCommandLine(const std::string& command) -> std::vector<std::string>;

}  // namespace xoj::ocr
