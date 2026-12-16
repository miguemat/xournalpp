/*
 * Xournal++
 *
 * Settings of the OCR Live mode (live handwriting to text conversion)
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstdint>  // for uint32_t
#include <string>   // for string

#include "filesystem.h"  // for path

namespace xoj::ocr {

/**
 * The settings are kept in their own file (ocrlive.ini in the configuration folder), so that this feature does not
 * touch the main settings file of Xournal++.
 */
struct OcrLiveSettings {
    /// Recognition engine: "windows" (built-in Windows handwriting recognition) or "command" (external program)
    std::string engine;
    /// Command line of the external recognizer (engine "command"). It receives the ink on stdin, see
    /// ExternalCommandRecognizer.h for the format, and prints the recognized text on stdout.
    std::string command;
    /// Keep the external program running between two lines (it must then answer the requests one after the other)
    bool commandPersistent = false;
    /// BCP-47 language tag of the handwriting, e.g. "es-ES", "es-MX", "en-US"
    std::string language = "es-ES";

    /// Font family of the text that replaces the handwriting
    std::string fontName = "Sans";
    /// Font size in points. 0 means "automatic": computed from the height of the handwriting
    double fontSize = 0;
    /// Use the color of the pen stroke for the text (otherwise fixedColor is used)
    bool usePenColor = true;
    /// Text color as 0xRRGGBB, used when usePenColor is false
    uint32_t fixedColor = 0x000000;

    /// When a line is converted: "pause" (after a pause), "line" (when writing starts on another line) or
    /// "manual" (only with the "convert now" action, Ctrl+Shift+K)
    std::string mode = "pause";
    /// Pause after the last stroke before a line is converted, in milliseconds (mode "pause")
    unsigned int delayMs = 1500;
    /// Groups of strokes taller than this (in points) are considered drawings and are never converted
    double maxLineHeight = 90;

    /// Default engine for the current platform
    static auto defaultEngine() -> std::string;

    void load(const fs::path& file);
    void save(const fs::path& file) const;

    /// Location of the settings file in the configuration folder
    static auto defaultFile() -> fs::path;
};

}  // namespace xoj::ocr
