#include "OcrLiveDialog.h"

#include <cmath>   // for round
#include <string>  // for string

#include <pango/pango.h>

#include "control/ocr/OcrLiveController.h"  // for OcrLiveController
#include "control/ocr/OcrLiveSettings.h"    // for OcrLiveSettings
#include "util/gtk4_helper.h"               // for gtk_box_append, gtk_editable_*
#include "util/i18n.h"                      // for _

namespace xoj::ocr {

namespace {
struct LanguageOption {
    const char* tag;
    const char* label;
};

// Handwriting languages of the Windows recognizer (other engines may support more)
constexpr LanguageOption LANGUAGES[] = {
        {"es-ES", "Español (España y otros países)"},
        {"es-MX", "Español (México y EE. UU.)"},
        {"es-AR", "Español (Argentina, Paraguay, Uruguay)"},
        {"en-US", "English (US)"},
        {"en-GB", "English (UK)"},
        {"pt-BR", "Português (Brasil)"},
        {"pt-PT", "Português (Portugal)"},
        {"fr-FR", "Français"},
        {"de-DE", "Deutsch"},
        {"it-IT", "Italiano"},
};

auto makeLabel(const char* text) -> GtkWidget* {
    GtkWidget* label = gtk_label_new(text);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    return label;
}

auto makeHint(const char* text) -> GtkWidget* {
    GtkWidget* label = gtk_label_new(text);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_label_set_wrap(GTK_LABEL(label), true);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 60);
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_widget_add_css_class(label, "dim-label");
    return label;
}

auto toRgba(uint32_t rgb) -> GdkRGBA {
    return GdkRGBA{((rgb >> 16) & 0xff) / 255.0, ((rgb >> 8) & 0xff) / 255.0, (rgb & 0xff) / 255.0, 1.0};
}

auto fromRgba(const GdkRGBA& c) -> uint32_t {
    auto channel = [](double v) { return static_cast<uint32_t>(std::round(v * 255.0)) & 0xffU; };
    return (channel(c.red) << 16) | (channel(c.green) << 8) | channel(c.blue);
}
}  // namespace

OcrLiveDialog::OcrLiveDialog(GladeSearchpath*, OcrLiveController* controller): controller(controller) {
    const OcrLiveSettings& s = controller->getSettings();

    window.reset(GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL)));
    gtk_window_set_title(window.get(), _("OCR Live settings"));
    gtk_window_set_resizable(window.get(), false);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_container_add(GTK_CONTAINER(window.get()), box);

    gtk_box_append(GTK_BOX(box),
                   makeHint(_("When OCR Live is on (F7), every line you write with the pen is converted to text after a "
                              "short pause, using the font, size and color below. Drawings are left as they are. "
                              "Undo (Ctrl+Z) brings the handwriting back.")));

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_box_append(GTK_BOX(box), grid);
    int row = 0;

    // --- Text appearance ---
    GtkWidget* header = gtk_label_new(nullptr);
    gtk_label_set_markup(GTK_LABEL(header), (std::string("<b>") + _("Text") + "</b>").c_str());
    gtk_widget_set_halign(header, GTK_ALIGN_START);
    gtk_grid_attach(GTK_GRID(grid), header, 0, row++, 2, 1);

    const double previewSize = s.fontSize > 0 ? s.fontSize : 14;
    std::string fontDesc = s.fontName + " " + std::to_string(static_cast<int>(std::round(previewSize)));
    fontButton = GTK_FONT_CHOOSER(gtk_font_button_new_with_font(fontDesc.c_str()));
    gtk_font_chooser_set_preview_text(fontButton, _("The speed of light is 300 000 km/s"));
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Font and size")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(fontButton), 1, row++, 1, 1);

    autoSizeCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Automatic size (follow my handwriting)")));
    gtk_check_button_set_active(autoSizeCheck, s.fontSize <= 0);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(autoSizeCheck), 1, row++, 1, 1);

    penColorCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Same color as the pen")));
    gtk_check_button_set_active(penColorCheck, s.usePenColor);
    GdkRGBA rgba = toRgba(s.fixedColor);
    colorButton = GTK_COLOR_CHOOSER(gtk_color_button_new_with_rgba(&rgba));
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Color")), 0, row, 1, 1);
    GtkWidget* colorBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(colorBox), GTK_WIDGET(penColorCheck));
    gtk_box_append(GTK_BOX(colorBox), GTK_WIDGET(colorButton));
    gtk_grid_attach(GTK_GRID(grid), colorBox, 1, row++, 1, 1);

    // --- Behavior ---
    header = gtk_label_new(nullptr);
    gtk_label_set_markup(GTK_LABEL(header), (std::string("<b>") + _("Behavior") + "</b>").c_str());
    gtk_widget_set_halign(header, GTK_ALIGN_START);
    gtk_widget_set_margin_top(header, 8);
    gtk_grid_attach(GTK_GRID(grid), header, 0, row++, 2, 1);

    modeCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_combo_box_text_append(modeCombo, "pause", _("After a pause"));
    gtk_combo_box_text_append(modeCombo, "line", _("When I start writing on another line"));
    gtk_combo_box_text_append(modeCombo, "manual", _("Only when I press Ctrl+Shift+K"));
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(modeCombo), s.mode.c_str());
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Convert each line")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(modeCombo), 1, row++, 1, 1);

    delaySpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(300, 6000, 100));
    gtk_spin_button_set_value(delaySpin, s.delayMs);
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Pause before converting (ms)")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(delaySpin), 1, row++, 1, 1);

    maxHeightSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(20, 400, 5));
    gtk_spin_button_set_value(maxHeightSpin, s.maxLineHeight);
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Maximum line height (pt)")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(maxHeightSpin), 1, row++, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), makeHint(_("Anything taller is treated as a drawing and never converted.")), 1,
                    row++, 1, 1);

    // --- Recognition ---
    header = gtk_label_new(nullptr);
    gtk_label_set_markup(GTK_LABEL(header), (std::string("<b>") + _("Recognition") + "</b>").c_str());
    gtk_widget_set_halign(header, GTK_ALIGN_START);
    gtk_widget_set_margin_top(header, 8);
    gtk_grid_attach(GTK_GRID(grid), header, 0, row++, 2, 1);

    languageCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new_with_entry());
    for (const auto& lang: LANGUAGES) {
        gtk_combo_box_text_append(languageCombo, lang.tag, lang.label);
    }
    if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(languageCombo), s.language.c_str())) {
        gtk_editable_set_text(GTK_EDITABLE(gtk_bin_get_child(GTK_BIN(languageCombo))), s.language.c_str());
    }
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Handwriting language")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(languageCombo), 1, row++, 1, 1);

    engineCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_combo_box_text_append(engineCombo, "windows", _("Windows handwriting recognition (built in)"));
    gtk_combo_box_text_append(engineCombo, "command", _("External program"));
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(engineCombo), s.engine.c_str());
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Engine")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(engineCombo), 1, row++, 1, 1);

    commandEntry = GTK_ENTRY(gtk_entry_new());
    gtk_editable_set_text(GTK_EDITABLE(commandEntry), s.command.c_str());
    gtk_entry_set_placeholder_text(commandEntry, "python3 /ruta/a/reconocedor.py");
    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Program")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(commandEntry), 1, row++, 1, 1);

    persistentCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Keep the program running (faster)")));
    gtk_check_button_set_active(persistentCheck, s.commandPersistent);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(persistentCheck), 1, row++, 1, 1);

    // --- Buttons ---
    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_widget_set_margin_top(buttons, 8);
    GtkWidget* cancel = gtk_button_new_with_mnemonic(_("_Cancel"));
    GtkWidget* ok = gtk_button_new_with_mnemonic(_("_OK"));
    gtk_widget_add_css_class(ok, "suggested-action");
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), ok);
    gtk_box_append(GTK_BOX(box), buttons);

    g_signal_connect_swapped(cancel, "clicked", G_CALLBACK(gtk_window_close), window.get());
    g_signal_connect_swapped(ok, "clicked", G_CALLBACK(+[](OcrLiveDialog* self) {
                                 self->apply();
                                 gtk_window_close(self->window.get());
                             }),
                             this);

    auto onChange = +[](GtkWidget*, OcrLiveDialog* self) { self->updateSensitivity(); };
    g_signal_connect(engineCombo, "changed", G_CALLBACK(onChange), this);
    g_signal_connect(modeCombo, "changed", G_CALLBACK(onChange), this);
    g_signal_connect(penColorCheck, "toggled", G_CALLBACK(onChange), this);
    updateSensitivity();

    gtk_widget_show_all(box);
}

void OcrLiveDialog::updateSensitivity() {
    const gchar* engine = gtk_combo_box_get_active_id(GTK_COMBO_BOX(engineCombo));
    const bool command = engine && std::string(engine) == "command";
    gtk_widget_set_sensitive(GTK_WIDGET(commandEntry), command);
    gtk_widget_set_sensitive(GTK_WIDGET(persistentCheck), command);
    gtk_widget_set_sensitive(GTK_WIDGET(colorButton), !gtk_check_button_get_active(penColorCheck));
    const gchar* mode = gtk_combo_box_get_active_id(GTK_COMBO_BOX(modeCombo));
    gtk_widget_set_sensitive(GTK_WIDGET(delaySpin), !mode || std::string(mode) == "pause");
}

void OcrLiveDialog::apply() {
    OcrLiveSettings s = controller->getSettings();

    if (const gchar* engine = gtk_combo_box_get_active_id(GTK_COMBO_BOX(engineCombo))) {
        s.engine = engine;
    }
    if (const gchar* lang = gtk_combo_box_get_active_id(GTK_COMBO_BOX(languageCombo))) {
        s.language = lang;
    } else {
        const char* typed = gtk_editable_get_text(GTK_EDITABLE(gtk_bin_get_child(GTK_BIN(languageCombo))));
        if (typed && *typed) {
            s.language = typed;
        }
    }
    s.command = gtk_editable_get_text(GTK_EDITABLE(commandEntry));
    s.commandPersistent = gtk_check_button_get_active(persistentCheck);

    if (gchar* font = gtk_font_chooser_get_font(fontButton)) {
        PangoFontDescription* desc = pango_font_description_from_string(font);
        if (const char* family = pango_font_description_get_family(desc)) {
            s.fontName = family;
        }
        const double size = pango_font_description_get_size(desc) / static_cast<double>(PANGO_SCALE);
        s.fontSize = gtk_check_button_get_active(autoSizeCheck) || size <= 0 ? 0 : size;
        pango_font_description_free(desc);
        g_free(font);
    }

    s.usePenColor = gtk_check_button_get_active(penColorCheck);
    GdkRGBA rgba;
    gtk_color_chooser_get_rgba(colorButton, &rgba);
    s.fixedColor = fromRgba(rgba);

    if (const gchar* mode = gtk_combo_box_get_active_id(GTK_COMBO_BOX(modeCombo))) {
        s.mode = mode;
    }
    s.delayMs = static_cast<unsigned int>(gtk_spin_button_get_value_as_int(delaySpin));
    s.maxLineHeight = gtk_spin_button_get_value(maxHeightSpin);

    controller->setSettings(std::move(s));
}

}  // namespace xoj::ocr
