#include "HandCursorDialog.h"

#include <algorithm>  // for min, max
#include <cmath>      // for sin, round
#include <string>     // for string

#include "control/Control.h"                 // for Control
#include "control/ToolHandler.h"             // for ToolHandler
#include "control/settings/Settings.h"       // for Settings
#include "control/settings/SettingsEnums.h"  // for STYLUS_CURSOR_HAND
#include "gui/XournalppCursor.h"             // for XournalppCursor
#include "util/StringUtils.h"                // for char_cast
#include "util/gtk4_helper.h"                // for gtk_box_append
#include "util/i18n.h"                       // for _

namespace xoj::handcursor {

namespace {
constexpr int PREVIEW_WIDTH = 560;
constexpr int PREVIEW_HEIGHT = 300;
constexpr int PREVIEW_HAND_WIDTH = 360;

auto makeLabel(const char* text) -> GtkWidget* {
    GtkWidget* label = gtk_label_new(text);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    return label;
}

auto toColor(const GdkRGBA& c) -> Color {
    auto ch = [](double v) { return static_cast<uint8_t>(std::round(std::clamp(v, 0.0, 1.0) * 255.0)); };
    return Color(ch(c.red), ch(c.green), ch(c.blue));
}
}  // namespace

HandCursorDialog::HandCursorDialog(GladeSearchpath*, Control* control):
        control(control), settings(control->getCursor()->getHandCursorSettings()) {
    window.reset(GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL)));
    gtk_window_set_title(window.get(), _("Hand cursor"));
    gtk_window_set_resizable(window.get(), false);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_container_add(GTK_CONTAINER(window.get()), box);

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_box_append(GTK_BOX(box), grid);
    int row = 0;

    // The choice of the cursor (right hand, left hand, ...) stays in Preferences > View > Cursor
    GtkWidget* where = gtk_label_new(_("The hand is chosen in Preferences > View > Cursor (right or left hand). "
                                       "Here you choose its image, its tip and when it is shown."));
    gtk_label_set_wrap(GTK_LABEL(where), true);
    gtk_label_set_max_width_chars(GTK_LABEL(where), 70);
    gtk_label_set_xalign(GTK_LABEL(where), 0);
    gtk_widget_add_css_class(where, "dim-label");
    gtk_grid_attach(GTK_GRID(grid), where, 0, row++, 3, 1);

    // Image
    fileLabel = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_ellipsize(fileLabel, PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(fileLabel, 28);
    gtk_widget_set_halign(GTK_WIDGET(fileLabel), GTK_ALIGN_START);
    fileChooser = GTK_FILE_CHOOSER(gtk_file_chooser_button_new(_("Choose the image of the hand"),
                                                               GTK_FILE_CHOOSER_ACTION_OPEN));
    GtkFileFilter* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, _("SVG or picture of a hand"));
    gtk_file_filter_add_mime_type(filter, "image/svg+xml");
    gtk_file_filter_add_pattern(filter, "*.svg");
    gtk_file_filter_add_mime_type(filter, "image/png");
    gtk_file_filter_add_mime_type(filter, "image/jpeg");
    gtk_file_filter_add_mime_type(filter, "image/webp");
    gtk_file_chooser_add_filter(fileChooser, filter);
    GtkWidget* defaultButton = gtk_button_new_with_label(_("Default hand"));

    gtk_grid_attach(GTK_GRID(grid), makeLabel(_("Image of the hand")), 0, row, 1, 1);
    GtkWidget* fileBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(fileBox), GTK_WIDGET(fileChooser));
    gtk_box_append(GTK_BOX(fileBox), defaultButton);
    gtk_grid_attach(GTK_GRID(grid), fileBox, 1, row++, 2, 1);
    gtk_grid_attach(GTK_GRID(grid), GTK_WIDGET(fileLabel), 1, row++, 2, 1);

    // Preview
    GtkWidget* hint = gtk_label_new(_("Click on the tip of the pen to mark where the ink comes out."));
    gtk_widget_set_halign(hint, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), hint);

    preview = gtk_drawing_area_new();
    gtk_widget_set_size_request(preview, PREVIEW_WIDTH, PREVIEW_HEIGHT);
    gtk_widget_add_events(preview, GDK_BUTTON_PRESS_MASK);
    GtkWidget* frame = gtk_frame_new(nullptr);
    gtk_container_add(GTK_CONTAINER(frame), preview);
    gtk_box_append(GTK_BOX(box), frame);

    statusLabel = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_halign(GTK_WIDGET(statusLabel), GTK_ALIGN_START);
    gtk_label_set_wrap(statusLabel, true);
    gtk_label_set_max_width_chars(statusLabel, 70);
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(statusLabel));

    // Options
    GtkWidget* grid2 = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid2), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid2), 12);
    gtk_box_append(GTK_BOX(box), grid2);
    row = 0;

    declaredTipButton = gtk_button_new_with_label(_("Use the tip marked in the SVG"));
    gtk_grid_attach(GTK_GRID(grid2), declaredTipButton, 0, row++, 2, 1);

    writingCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(
            _("Show the hand only while writing (pen touching the screen or mouse button pressed)")));
    gtk_check_button_set_active(writingCheck, settings.onlyWhileWriting);
    gtk_grid_attach(GTK_GRID(grid2), GTK_WIDGET(writingCheck), 0, row++, 2, 1);

    highlighterCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Hand with a highlighter for the highlighter")));
    gtk_check_button_set_active(highlighterCheck, settings.handForHighlighter);
    gtk_grid_attach(GTK_GRID(grid2), GTK_WIDGET(highlighterCheck), 0, row++, 2, 1);

    eraserCheck = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Hand with an eraser for the eraser")));
    gtk_check_button_set_active(eraserCheck, settings.handForEraser);
    gtk_grid_attach(GTK_GRID(grid2), GTK_WIDGET(eraserCheck), 0, row++, 2, 1);

    bodyCheck = GTK_CHECK_BUTTON(
            gtk_check_button_new_with_label(_("Paint the body of the pen with the color of the tool")));
    gtk_check_button_set_active(bodyCheck, settings.colorBody);
    gtk_grid_attach(GTK_GRID(grid2), GTK_WIDGET(bodyCheck), 0, row++, 2, 1);

    sizeSpin = GTK_SPIN_BUTTON(
            gtk_spin_button_new_with_range(HandCursorSettings::MIN_SIZE, HandCursorSettings::MAX_SIZE, 2));
    gtk_spin_button_set_value(sizeSpin, settings.size);
    gtk_grid_attach(GTK_GRID(grid2), makeLabel(_("Width of the cursor (pixels)")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid2), GTK_WIDGET(sizeSpin), 1, row++, 1, 1);

    GdkRGBA rgba = Util::rgb_to_GdkRGBA(control->getToolHandler()->getColor());
    testColor = GTK_COLOR_CHOOSER(gtk_color_button_new_with_rgba(&rgba));
    gtk_grid_attach(GTK_GRID(grid2), makeLabel(_("Color for the preview")), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid2), GTK_WIDGET(testColor), 1, row++, 1, 1);

    // Buttons
    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    GtkWidget* cancel = gtk_button_new_with_mnemonic(_("_Cancel"));
    GtkWidget* ok = gtk_button_new_with_mnemonic(_("_OK"));
    gtk_widget_add_css_class(ok, "suggested-action");
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), ok);
    gtk_box_append(GTK_BOX(box), buttons);

    // Signals
    g_signal_connect_swapped(cancel, "clicked", G_CALLBACK(gtk_window_close), window.get());
    g_signal_connect_swapped(ok, "clicked", G_CALLBACK(+[](HandCursorDialog* self) {
                                 self->apply();
                                 gtk_window_close(self->window.get());
                             }),
                             this);
    g_signal_connect(preview, "draw", G_CALLBACK(+[](GtkWidget* w, cairo_t* cr, HandCursorDialog* self) -> gboolean {
                         self->drawPreview(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w));
                         return true;
                     }),
                     this);
    g_signal_connect(preview, "button-press-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventButton* ev, HandCursorDialog* self) -> gboolean {
                         self->onPreviewClicked(ev->x, ev->y);
                         return true;
                     }),
                     this);
    g_signal_connect(fileChooser, "file-set", G_CALLBACK(+[](GtkFileChooser* fc, HandCursorDialog* self) {
                         if (gchar* name = gtk_file_chooser_get_filename(fc)) {
                             self->settings.file = fs::path(std::u8string(reinterpret_cast<const char8_t*>(name)));
                             g_free(name);
                             self->settings.tip.reset();  // use the tip of the new drawing
                             self->loadImage();
                         }
                     }),
                     this);
    g_signal_connect(defaultButton, "clicked", G_CALLBACK(+[](GtkButton*, HandCursorDialog* self) {
                         self->settings.file.clear();
                         self->settings.tip.reset();
                         self->loadImage();
                     }),
                     this);
    g_signal_connect(declaredTipButton, "clicked", G_CALLBACK(+[](GtkButton*, HandCursorDialog* self) {
                         self->settings.tip.reset();
                         self->updateWidgets();
                     }),
                     this);
    auto redraw = +[](GtkWidget*, HandCursorDialog* self) { self->updateWidgets(); };
    g_signal_connect(bodyCheck, "toggled", G_CALLBACK(redraw), this);
    g_signal_connect(testColor, "color-set", G_CALLBACK(redraw), this);

    loadImage();
    gtk_widget_show_all(box);
}

auto HandCursorDialog::isLeftHand() const -> bool {
    return control->getSettings()->getStylusCursorType() == STYLUS_CURSOR_HAND_LEFT;
}

void HandCursorDialog::loadImage() {
    std::string error;
    const fs::path file = settings.file.empty() ? control->getCursor()->getDefaultHandFile() : settings.file;
    image = HandImage::load(file, error);
    if (!image) {
        gtk_label_set_text(statusLabel, (std::string(_("Could not load the image: ")) + error).c_str());
    } else if (!settings.file.empty() && image->isSvg() && !image->getDeclaredTip()) {
        gtk_label_set_text(statusLabel, _("This SVG has no element with id=\"hotspot\": click on the tip of the pen. "
                                          "Add class=\"punta\" and class=\"cuerpo\" to the parts that should take "
                                          "the color of the tool."));
    } else if (image && !image->isSvg()) {
        gtk_label_set_text(statusLabel, _("Picture: click on the tip of the pen. A small dot of the tool color is "
                                          "drawn at the tip (use an SVG to color the pen itself)."));
    } else {
        gtk_label_set_text(statusLabel, "");
    }
    if (settings.file.empty()) {
        gtk_label_set_text(fileLabel, _("Default hand (Xournal++ Aula)"));
    } else {
        gtk_label_set_text(fileLabel, char_cast(settings.file.filename().u8string().c_str()));
    }
    updateWidgets();
}

void HandCursorDialog::updateWidgets() {
    gtk_widget_set_sensitive(declaredTipButton, image && image->getDeclaredTip() && settings.tip.has_value());
    gtk_widget_set_sensitive(GTK_WIDGET(bodyCheck), image && image->isSvg());
    gtk_widget_queue_draw(preview);
}

auto HandCursorDialog::previewLayout(int areaWidth, int areaHeight) const -> PreviewLayout {
    if (!image) {
        return {0, 0, 0, 0};
    }
    double w = PREVIEW_HAND_WIDTH;
    double h = w * image->getHeight() / image->getWidth();
    if (h > areaHeight - 20) {
        h = areaHeight - 20;
        w = h * image->getWidth() / image->getHeight();
    }
    // Leave room on the side of the tip for the line of ink
    const double x = isLeftHand() ? 40 : areaWidth - w - 40;
    return {x, (areaHeight - h) / 2, w, h};
}

void HandCursorDialog::drawPreview(cairo_t* cr, int width, int height) {
    // Lined paper
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    cairo_set_source_rgb(cr, 0.62, 0.76, 0.95);
    cairo_set_line_width(cr, 1);
    for (int y = 30; y < height; y += 28) {
        cairo_move_to(cr, 0, y + 0.5);
        cairo_line_to(cr, width, y + 0.5);
    }
    cairo_stroke(cr);

    if (!image) {
        return;
    }
    GdkRGBA rgba;
    gtk_color_chooser_get_rgba(testColor, &rgba);
    const Color color = toColor(rgba);
    const bool left = isLeftHand();
    const auto layout = previewLayout(width, height);
    auto rendered = image->render(static_cast<int>(std::round(layout.width)), color,
                                  gtk_check_button_get_active(bodyCheck), settings.tip, left);
    const double tipX = layout.x + rendered.tipX;
    const double tipY = layout.y + rendered.tipY;

    // A line of "handwriting" that ends exactly at the pen tip
    cairo_set_source_rgba(cr, rgba.red, rgba.green, rgba.blue, 1);
    cairo_set_line_width(cr, 2.5);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    const double dir = left ? 1 : -1;
    cairo_move_to(cr, tipX + dir * 170, tipY);
    for (int k = 0; k <= 34; ++k) {
        cairo_line_to(cr, tipX + dir * (170 - k * 5), tipY - 12 * std::abs(std::sin(k / 2.2)));
    }
    cairo_line_to(cr, tipX, tipY);
    cairo_stroke(cr);

    cairo_set_source_surface(cr, rendered.surface.get(), layout.x, layout.y);
    cairo_paint(cr);

    // Mark of the writing point
    cairo_set_source_rgba(cr, 0.85, 0.1, 0.1, 0.9);
    cairo_set_line_width(cr, 1.5);
    cairo_arc(cr, tipX, tipY, 7, 0, 2 * M_PI);
    cairo_move_to(cr, tipX - 11, tipY);
    cairo_line_to(cr, tipX + 11, tipY);
    cairo_move_to(cr, tipX, tipY - 11);
    cairo_line_to(cr, tipX, tipY + 11);
    cairo_stroke(cr);
}

void HandCursorDialog::onPreviewClicked(double x, double y) {
    if (!image) {
        return;
    }
    const auto layout = previewLayout(gtk_widget_get_allocated_width(preview), gtk_widget_get_allocated_height(preview));
    double fx = (x - layout.x) / layout.width;
    const double fy = (y - layout.y) / layout.height;
    if (fx < 0 || fx > 1 || fy < 0 || fy > 1) {
        return;  // outside of the hand
    }
    if (isLeftHand()) {
        fx = 1 - fx;  // the tip is stored for the right hand
    }
    settings.tip = xoj::util::Point<double>(fx, fy);
    updateWidgets();
}

void HandCursorDialog::apply() {
    settings.colorBody = gtk_check_button_get_active(bodyCheck);
    settings.size = gtk_spin_button_get_value_as_int(sizeSpin);
    settings.onlyWhileWriting = gtk_check_button_get_active(writingCheck);
    settings.handForHighlighter = gtk_check_button_get_active(highlighterCheck);
    settings.handForEraser = gtk_check_button_get_active(eraserCheck);
    control->getCursor()->setHandCursorSettings(settings);
}

}  // namespace xoj::handcursor
