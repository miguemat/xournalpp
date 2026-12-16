/*
 * Xournal++
 *
 * Settings dialog of OCR Live
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <gtk/gtk.h>

#include "util/raii/GtkWindowUPtr.h"

class GladeSearchpath;

namespace xoj::ocr {

class OcrLiveController;

/**
 * Lets the user choose the recognition engine and language, and the default font, size and color of the text that
 * replaces the handwriting. Built in code (no .glade file), so that this feature stays self-contained.
 */
class OcrLiveDialog {
public:
    OcrLiveDialog(GladeSearchpath* gladeSearchPath, OcrLiveController* controller);

    inline GtkWindow* getWindow() const { return window.get(); }

private:
    void apply();
    void updateSensitivity();

private:
    OcrLiveController* controller;
    xoj::util::GtkWindowUPtr window;

    GtkComboBoxText* engineCombo;
    GtkComboBoxText* languageCombo;
    GtkEntry* commandEntry;
    GtkCheckButton* persistentCheck;
    GtkFontChooser* fontButton;
    GtkCheckButton* autoSizeCheck;
    GtkCheckButton* penColorCheck;
    GtkColorChooser* colorButton;
    GtkComboBoxText* modeCombo;
    GtkSpinButton* delaySpin;
    GtkSpinButton* maxHeightSpin;
};

}  // namespace xoj::ocr
