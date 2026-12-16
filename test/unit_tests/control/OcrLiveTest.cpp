/*
 * Xournal++
 *
 * Unit tests of OCR Live (live handwriting to text conversion)
 *
 * @license GNU GPLv2 or later
 */

#include <optional>
#include <string>
#include <vector>

#include <glib.h>
#include <gtest/gtest.h>

#include "control/ocr/ExternalCommandRecognizer.h"
#include "control/ocr/OcrLiveController.h"
#include "control/ocr/OcrLiveSettings.h"

#include "filesystem.h"

using namespace xoj::ocr;
using Rect = xoj::util::Rectangle<double>;

TEST(OcrLive, serializeInk) {
    std::vector<InkStroke> strokes = {{{1.5, 2.0}, {3.25, 4.0}}, {{10, 20}}};
    const std::string ink = ExternalCommandRecognizer::serializeInk(strokes, "es-PE");
    EXPECT_EQ(ink,
              "XOURNALPP-INK 1\n"
              "LANGUAGE es-PE\n"
              "STROKES 2\n"
              "POINTS 2\n"
              "1.5 2\n"
              "3.25 4\n"
              "POINTS 1\n"
              "10 20\n"
              "END\n");
}

TEST(OcrLive, parseAnswer) {
    auto ok = ExternalCommandRecognizer::parseAnswer("OK  velocidad = distancia / tiempo ");
    EXPECT_TRUE(ok.ok);
    EXPECT_EQ(ok.text, "velocidad = distancia / tiempo");

    auto bare = ExternalCommandRecognizer::parseAnswer("Solución:");
    EXPECT_TRUE(bare.ok);
    EXPECT_EQ(bare.text, "Solución:");

    auto err = ExternalCommandRecognizer::parseAnswer("ERR no recognizer installed");
    EXPECT_FALSE(err.ok);
    EXPECT_EQ(err.error, "no recognizer installed");
}

TEST(OcrLive, splitWindowsCommandLine) {
    auto args = splitWindowsCommandLine(R"("C:\Program Files\Python\python.exe"  C:\ocr\reco.py --lang es)");
    ASSERT_EQ(args.size(), 4U);
    EXPECT_EQ(args[0], R"(C:\Program Files\Python\python.exe)");
    EXPECT_EQ(args[1], R"(C:\ocr\reco.py)");
    EXPECT_EQ(args[2], "--lang");
    EXPECT_EQ(args[3], "es");
    EXPECT_TRUE(splitWindowsCommandLine("   ").empty());
    EXPECT_EQ(splitWindowsCommandLine(R"(a "" b)").size(), 3U);  // empty quoted argument is kept
}

TEST(OcrLive, continuesLine) {
    const Rect line(100, 100, 200, 30);
    // Next word on the same line
    EXPECT_TRUE(OcrLiveController::continuesLine(line, Rect(320, 102, 40, 28)));
    // Accent or dot slightly above the line
    EXPECT_TRUE(OcrLiveController::continuesLine(line, Rect(150, 90, 4, 4)));
    // Next line below
    EXPECT_FALSE(OcrLiveController::continuesLine(line, Rect(100, 160, 200, 30)));
    // Far away on the same height
    EXPECT_FALSE(OcrLiveController::continuesLine(line, Rect(500, 100, 40, 30)));
}

TEST(OcrLive, smallFirstStrokesKeepTheLine) {
    // Reproduces a real case: the first strokes of a word are small pieces (a dot, an accent, a piece of a letter).
    // The tolerance must not shrink to their size, otherwise every following stroke starts a new "line" and each
    // stroke is converted alone.
    const std::vector<Rect> strokes = {
            Rect(100, 110, 3, 3),     // a piece of the "o"
            Rect(104, 104, 9, 12),    // rest of the "o"
            Rect(118, 88, 3, 28),     // "l"
            Rect(126, 102, 12, 14),   // "a"
            Rect(132, 98, 2, 2),      // a stray dot
            Rect(142, 104, 10, 12),   // next letter
    };
    Rect line = strokes[0];
    for (size_t i = 1; i < strokes.size(); ++i) {
        EXPECT_TRUE(OcrLiveController::continuesLine(line, strokes[i])) << "stroke " << i;
        line.unite(strokes[i]);
    }
    // The next line, 40 points below, is still a new line
    EXPECT_FALSE(OcrLiveController::continuesLine(line, Rect(100, 160, 30, 20)));
}

TEST(OcrLive, convertibleGroups) {
    EXPECT_TRUE(OcrLiveController::isConvertible(Rect(0, 0, 80, 20), 90));
    EXPECT_FALSE(OcrLiveController::isConvertible(Rect(0, 0, 3, 3), 90));     // a lone dot
    EXPECT_FALSE(OcrLiveController::isConvertible(Rect(0, 0, 200, 150), 90));  // a drawing
    EXPECT_TRUE(OcrLiveController::isConvertible(Rect(0, 0, 2, 25), 90));     // an "l" or a "1"
}

TEST(OcrLive, automaticFontSize) {
    EXPECT_DOUBLE_EQ(OcrLiveController::automaticFontSize(20), 18);
    EXPECT_DOUBLE_EQ(OcrLiveController::automaticFontSize(1), 8);       // lower bound
    EXPECT_DOUBLE_EQ(OcrLiveController::automaticFontSize(1000), 120);  // upper bound
}

TEST(OcrLive, settingsRoundTrip) {
    gchar* dir = g_dir_make_tmp("ocrlive-XXXXXX", nullptr);
    ASSERT_NE(dir, nullptr);
    const fs::path file = fs::path(dir) / "ocrlive.ini";

    OcrLiveSettings s;
    s.engine = "command";
    s.command = "python3 reco.py --lang es";
    s.commandPersistent = true;
    s.language = "es-MX";
    s.fontName = "Patrick Hand";
    s.fontSize = 16;
    s.usePenColor = false;
    s.fixedColor = 0x123456;
    s.mode = "manual";
    s.delayMs = 2500;
    s.maxLineHeight = 70;
    s.save(file);

    OcrLiveSettings loaded;
    loaded.load(file);
    EXPECT_EQ(loaded.engine, "command");
    EXPECT_EQ(loaded.command, "python3 reco.py --lang es");
    EXPECT_TRUE(loaded.commandPersistent);
    EXPECT_EQ(loaded.language, "es-MX");
    EXPECT_EQ(loaded.fontName, "Patrick Hand");
    EXPECT_DOUBLE_EQ(loaded.fontSize, 16);
    EXPECT_FALSE(loaded.usePenColor);
    EXPECT_EQ(loaded.fixedColor, 0x123456U);
    EXPECT_EQ(loaded.mode, "manual");
    EXPECT_EQ(loaded.delayMs, 2500U);
    EXPECT_DOUBLE_EQ(loaded.maxLineHeight, 70);

    OcrLiveSettings defaults;
    defaults.load(fs::path(dir) / "missing.ini");
    EXPECT_EQ(defaults.mode, "pause");
    EXPECT_EQ(defaults.delayMs, 1500U);

    fs::remove_all(dir);
    g_free(dir);
}

#ifndef _WIN32
namespace {
/// Run the main loop until all `expected` results arrived (or a timeout)
auto runRecognitions(HandwritingRecognizer& reco, int count) -> std::vector<RecognitionResult> {
    std::vector<RecognitionResult> results;
    GMainLoop* loop = g_main_loop_new(nullptr, false);
    for (int i = 0; i < count; ++i) {
        std::vector<InkStroke> ink = {{{0, 0}, {10, 10}}};
        reco.recognize(std::move(ink), "es-ES", [&](RecognitionResult r) {
            results.push_back(std::move(r));
            if (static_cast<int>(results.size()) == count) {
                g_main_loop_quit(loop);
            }
        });
    }
    guint timeout = g_timeout_add_seconds(10, +[](gpointer l) -> gboolean {
        g_main_loop_quit(static_cast<GMainLoop*>(l));
        return G_SOURCE_REMOVE;
    }, loop);
    if (static_cast<int>(results.size()) < count) {
        g_main_loop_run(loop);
    }
    g_source_remove(timeout);
    g_main_loop_unref(loop);
    return results;
}
}  // namespace

TEST(OcrLive, externalCommandOneShot) {
    // Fake recognizer: checks the request format and answers with a fixed text
    ExternalCommandRecognizer reco({"sh", "-c", "grep -q '^LANGUAGE es-ES$' && echo 'Hola mundo'"}, false, "test");
    auto results = runRecognitions(reco, 2);
    ASSERT_EQ(results.size(), 2U);
    for (auto& r: results) {
        EXPECT_TRUE(r.ok) << r.error;
        EXPECT_EQ(r.text, "Hola mundo");
    }
}

TEST(OcrLive, externalCommandPersistent) {
    // Fake persistent recognizer: one process answers all requests, numbering them
    const char* script = "n=0; while IFS= read -r line; do "
                         "  if [ \"$line\" = END ]; then n=$((n+1)); echo \"OK linea $n\"; fi; "
                         "done";
    ExternalCommandRecognizer reco({"sh", "-c", script}, true, "test");
    auto results = runRecognitions(reco, 3);
    ASSERT_EQ(results.size(), 3U);
    for (int i = 0; i < 3; ++i) {
        EXPECT_TRUE(results[i].ok) << results[i].error;
        EXPECT_EQ(results[i].text, "linea " + std::to_string(i + 1));
    }
}

TEST(OcrLive, externalCommandErrors) {
    ExternalCommandRecognizer failing({"sh", "-c", "echo 'ERR sin reconocedor'"}, false, "test");
    auto results = runRecognitions(failing, 1);
    ASSERT_EQ(results.size(), 1U);
    EXPECT_FALSE(results[0].ok);
    EXPECT_EQ(results[0].error, "sin reconocedor");

    ExternalCommandRecognizer missing({"/nonexistent/recognizer"}, true, "test");
    results = runRecognitions(missing, 1);
    ASSERT_EQ(results.size(), 1U);
    EXPECT_FALSE(results[0].ok);
}
#endif
