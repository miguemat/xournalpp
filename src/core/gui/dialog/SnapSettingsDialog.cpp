#include "SnapSettingsDialog.h"

#include "control/tools/EndpointSnapping.h"  // for EndpointSnapSettings
#include "util/gtk4_helper.h"                // for gtk_box_append
#include "util/i18n.h"                       // for _

namespace xoj::snapping {

namespace {
auto makeCheck(GtkWidget* box, const char* text, const char* hint, bool active) -> GtkCheckButton* {
    GtkWidget* check = gtk_check_button_new_with_label(text);
    gtk_check_button_set_active(GTK_CHECK_BUTTON(check), active);
    gtk_box_append(GTK_BOX(box), check);
    if (hint) {
        GtkWidget* label = gtk_label_new(hint);
        gtk_label_set_wrap(GTK_LABEL(label), true);
        gtk_label_set_max_width_chars(GTK_LABEL(label), 58);
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        gtk_widget_set_margin_start(label, 26);
        gtk_widget_add_css_class(label, "dim-label");
        gtk_box_append(GTK_BOX(box), label);
    }
    return GTK_CHECK_BUTTON(check);
}
}  // namespace

SnapSettingsDialog::SnapSettingsDialog(GladeSearchpath*) {
    const EndpointSnapSettings& s = EndpointSnapSettings::instance();

    window.reset(GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL)));
    gtk_window_set_title(window.get(), _("Magnet options"));
    gtk_window_set_resizable(window.get(), false);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 16);
    gtk_container_add(GTK_CONTAINER(window.get()), box);

    GtkWidget* intro = gtk_label_new(
            _("With the line, arrow, rectangle and coordinate system tools, the start and the end of the shape are "
              "attracted to the ends and corners of the strokes nearby. Hold Alt to draw without the magnet."));
    gtk_label_set_wrap(GTK_LABEL(intro), true);
    gtk_label_set_max_width_chars(GTK_LABEL(intro), 60);
    gtk_label_set_xalign(GTK_LABEL(intro), 0);
    gtk_widget_set_margin_bottom(intro, 6);
    gtk_box_append(GTK_BOX(box), intro);

    midpointsCheck = makeCheck(box, _("Midpoints and centers"),
                               _("Middle of straight segments, center of circles, ellipses and rectangles."),
                               s.midpointsAndCenters);
    tangentsCheck = makeCheck(box, _("Tangents and perpendiculars"),
                              _("For lines and arrows: the point where the line touches a curve, and, from a point "
                                "on a stroke, its tangent, its extension and its perpendicular."),
                              s.tangents);
    intersectionsCheck = makeCheck(box, _("Intersections"), _("Points where two strokes cross."), s.intersections);
    linesCheck = makeCheck(box, _("Anywhere on a stroke"),
                           _("When no notable point is near, attract to the stroke itself."), s.snapToLines);
    markersCheck = makeCheck(box, _("Show the points"),
                             _("Mark the notable points near the pen while drawing, and name the one in use."),
                             s.showMarkers);
    measuresCheck = makeCheck(box, _("Show measurements while drawing"),
                              _("Length and angle of lines (and angle with the line they start from), size of "
                                "rectangles and radius of circles. Works without the magnet too."),
                              s.showMeasurements);
    recognizedCheck = makeCheck(box, _("Also for freehand lines"),
                                _("With the shape recognizer, the ends of a recognized straight line are "
                                  "attracted too."),
                                s.recognizedLines);

    GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(row, 8);
    gtk_box_append(GTK_BOX(row), gtk_label_new(_("Attraction distance (screen pixels)")));
    radiusSpin = GTK_SPIN_BUTTON(
            gtk_spin_button_new_with_range(EndpointSnapSettings::MIN_RADIUS, EndpointSnapSettings::MAX_RADIUS, 1));
    gtk_spin_button_set_value(radiusSpin, s.radiusPx);
    gtk_box_append(GTK_BOX(row), GTK_WIDGET(radiusSpin));
    gtk_box_append(GTK_BOX(box), row);

    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_widget_set_margin_top(buttons, 10);
    GtkWidget* cancel = gtk_button_new_with_mnemonic(_("_Cancel"));
    GtkWidget* ok = gtk_button_new_with_mnemonic(_("_OK"));
    gtk_widget_add_css_class(ok, "suggested-action");
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), ok);
    gtk_box_append(GTK_BOX(box), buttons);

    g_signal_connect_swapped(cancel, "clicked", G_CALLBACK(gtk_window_close), window.get());
    g_signal_connect_swapped(ok, "clicked", G_CALLBACK(+[](SnapSettingsDialog* self) {
                                 self->apply();
                                 gtk_window_close(self->window.get());
                             }),
                             this);

    gtk_widget_show_all(box);
}

void SnapSettingsDialog::apply() {
    EndpointSnapSettings& s = EndpointSnapSettings::instance();
    s.midpointsAndCenters = gtk_check_button_get_active(midpointsCheck);
    s.tangents = gtk_check_button_get_active(tangentsCheck);
    s.snapToLines = gtk_check_button_get_active(linesCheck);
    s.intersections = gtk_check_button_get_active(intersectionsCheck);
    s.showMeasurements = gtk_check_button_get_active(measuresCheck);
    s.showMarkers = gtk_check_button_get_active(markersCheck);
    s.recognizedLines = gtk_check_button_get_active(recognizedCheck);
    s.radiusPx = gtk_spin_button_get_value(radiusSpin);
    EndpointSnapSettings::saveInstance();
}

}  // namespace xoj::snapping
