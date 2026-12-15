/*
 * Xournal++
 *
 * Handwriting recognizer that delegates to an external program
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <memory>  // for shared_ptr
#include <string>  // for string
#include <vector>  // for vector

#include "HandwritingRecognizer.h"

namespace xoj::ocr {

/**
 * Delegates the recognition to an external program. This allows any recognition engine to be plugged in (the
 * handwriting recognizer built into Windows through a PowerShell helper, an on-device model such as OnlineHTR, ...)
 * without linking it into Xournal++.
 *
 * Each request is sent on the program's standard input, in this plain text format:
 *
 *     XOURNALPP-INK 1
 *     LANGUAGE es-ES
 *     STROKES <number of strokes>
 *     POINTS <number of points of stroke 1>
 *     <x> <y>
 *     ...
 *     POINTS <number of points of stroke 2>
 *     ...
 *     END
 *
 * Coordinates are in points (1/72 inch), with the y axis pointing down. The program answers with one line:
 *
 *     OK <recognized text>      or      ERR <error message>
 *
 * In one-shot mode, the program is started for every line of handwriting, its standard input is closed after the
 * request and it may also print the bare recognized text. In persistent mode, the program is started once and answers
 * the requests one after the other, which avoids the start-up time of the program for each line.
 */
class ExternalCommandRecognizer: public HandwritingRecognizer {
public:
    ExternalCommandRecognizer(std::vector<std::string> argv, bool persistent, std::string name);
    ~ExternalCommandRecognizer() override;

    auto getName() const -> std::string override;
    void recognize(std::vector<InkStroke> strokes, const std::string& language, RecognitionCallback cb) override;

    /// Serialize one request in the format described above
    static auto serializeInk(const std::vector<InkStroke>& strokes, const std::string& language) -> std::string;
    /// Parse an answer of the program
    static auto parseAnswer(const std::string& answer) -> RecognitionResult;

    struct State;

private:
    std::shared_ptr<State> state;
    std::string name;
};

}  // namespace xoj::ocr
