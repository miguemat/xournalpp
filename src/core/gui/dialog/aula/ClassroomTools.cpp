#include "ClassroomTools.h"

#include <algorithm>  // for shuffle, min
#include <cmath>      // for M_PI
#include <cstdio>     // for snprintf
#include <fstream>    // for ifstream, ofstream
#include <iterator>   // for istreambuf_iterator
#include <random>     // for mt19937
#include <sstream>    // for istringstream
#include <string>     // for string
#include <vector>     // for vector

#include "control/Control.h"   // for Control
#include "util/PathUtil.h"     // for getConfigFile
#include "util/gtk4_helper.h"  // for gtk_box_append
#include "util/i18n.h"         // for _

namespace xoj::aula {

namespace {

auto rng() -> std::mt19937& {
    static std::mt19937 gen{std::random_device{}()};
    return gen;
}

/// A small window that stays above the page and is only hidden when closed
auto makeFloating(Control* ctrl, const char* title) -> GtkWindow* {
    GtkWindow* w = GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL));
    gtk_window_set_title(w, title);
    gtk_window_set_transient_for(w, ctrl->getGtkWindow());
    gtk_window_set_type_hint(w, GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_window_set_keep_above(w, true);
    g_signal_connect(w, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), nullptr);
    return w;
}

void setBigText(GtkLabel* label, const std::string& text, const char* size, const char* color = nullptr) {
    gchar* esc = g_markup_escape_text(text.c_str(), -1);
    gchar* markup = color ? g_strdup_printf("<span font_weight='bold' size='%s' foreground='%s'>%s</span>", size,
                                            color, esc) :
                            g_strdup_printf("<span font_weight='bold' size='%s'>%s</span>", size, esc);
    gtk_label_set_markup(label, markup);
    g_free(markup);
    g_free(esc);
}

// ------------------------------------------------------------------------------------------------ Timer

class TimerWindow {
public:
    explicit TimerWindow(Control* ctrl) {
        window = makeFloating(ctrl, _("Timer"));
        GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_set_border_width(GTK_CONTAINER(box), 12);
        gtk_container_add(GTK_CONTAINER(window), box);

        GtkWidget* modes = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(modes, "linked");
        gtk_widget_set_halign(modes, GTK_ALIGN_CENTER);
        countdownButton = gtk_radio_button_new_with_label(nullptr, _("Countdown"));
        stopwatchButton =
                gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(countdownButton), _("Stopwatch"));
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(countdownButton), false);
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(stopwatchButton), false);
        gtk_box_append(GTK_BOX(modes), countdownButton);
        gtk_box_append(GTK_BOX(modes), stopwatchButton);
        gtk_box_append(GTK_BOX(box), modes);

        display = GTK_LABEL(gtk_label_new(""));
        gtk_widget_set_margin_top(GTK_WIDGET(display), 6);
        gtk_widget_set_margin_bottom(GTK_WIDGET(display), 6);
        gtk_box_append(GTK_BOX(box), GTK_WIDGET(display));

        setRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_set_halign(setRow, GTK_ALIGN_CENTER);
        minSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(0, 180, 1));
        secSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(0, 59, 5));
        gtk_spin_button_set_value(minSpin, 5);
        gtk_box_append(GTK_BOX(setRow), GTK_WIDGET(minSpin));
        gtk_box_append(GTK_BOX(setRow), gtk_label_new(_("min")));
        gtk_box_append(GTK_BOX(setRow), GTK_WIDGET(secSpin));
        gtk_box_append(GTK_BOX(setRow), gtk_label_new(_("s")));
        gtk_box_append(GTK_BOX(box), setRow);

        quickRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_widget_set_halign(quickRow, GTK_ALIGN_CENTER);
        for (int m: {1, 3, 5, 10, 15}) {
            GtkWidget* b = gtk_button_new_with_label((std::to_string(m) + " min").c_str());
            g_object_set_data(G_OBJECT(b), "minutes", GINT_TO_POINTER(m));
            g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton* b, TimerWindow* self) {
                                 self->reset();
                                 gtk_spin_button_set_value(self->minSpin,
                                                           GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "minutes")));
                                 gtk_spin_button_set_value(self->secSpin, 0);
                                 self->start();
                             }),
                             this);
            gtk_box_append(GTK_BOX(quickRow), b);
        }
        gtk_box_append(GTK_BOX(box), quickRow);

        GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_set_halign(buttons, GTK_ALIGN_CENTER);
        startButton = gtk_button_new_with_label(_("Start"));
        gtk_widget_add_css_class(startButton, "suggested-action");
        GtkWidget* resetButton = gtk_button_new_with_label(_("Reset"));
        gtk_box_append(GTK_BOX(buttons), startButton);
        gtk_box_append(GTK_BOX(buttons), resetButton);
        gtk_box_append(GTK_BOX(box), buttons);

        g_signal_connect_swapped(startButton, "clicked", G_CALLBACK(+[](TimerWindow* self) {
                                     self->running ? self->pause() : self->start();
                                 }),
                                 this);
        g_signal_connect_swapped(resetButton, "clicked", G_CALLBACK(+[](TimerWindow* self) { self->reset(); }),
                                 this);
        g_signal_connect_swapped(countdownButton, "toggled", G_CALLBACK(+[](TimerWindow* self) {
                                     self->reset();
                                     self->updateMode();
                                 }),
                                 this);
        auto onSpin = +[](GtkSpinButton*, TimerWindow* self) {
            if (!self->running && self->elapsedUs == 0) {
                self->refresh();
            }
        };
        g_signal_connect(minSpin, "value-changed", G_CALLBACK(onSpin), this);
        g_signal_connect(secSpin, "value-changed", G_CALLBACK(onSpin), this);

        gtk_widget_show_all(box);
        updateMode();
        refresh();
        g_timeout_add(100, +[](gpointer d) -> gboolean {
            static_cast<TimerWindow*>(d)->tick();
            return G_SOURCE_CONTINUE;
        },
                      this);
    }

    GtkWindow* window;

private:
    auto countdown() const -> bool { return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(countdownButton)); }
    auto totalUs() const -> gint64 {
        return (gtk_spin_button_get_value_as_int(minSpin) * 60 + gtk_spin_button_get_value_as_int(secSpin)) *
               G_USEC_PER_SEC;
    }
    auto currentElapsed() const -> gint64 {
        return elapsedUs + (running ? g_get_monotonic_time() - startedAt : 0);
    }

    void updateMode() {
        gtk_widget_set_visible(setRow, countdown());
        gtk_widget_set_visible(quickRow, countdown());
        refresh();
    }

    void start() {
        if (countdown() && currentElapsed() >= totalUs()) {
            reset();
        }
        running = true;
        finished = false;
        startedAt = g_get_monotonic_time();
        gtk_button_set_label(GTK_BUTTON(startButton), _("Pause"));
    }
    void pause() {
        elapsedUs = currentElapsed();
        running = false;
        gtk_button_set_label(GTK_BUTTON(startButton), _("Continue"));
    }
    void reset() {
        running = false;
        finished = false;
        elapsedUs = 0;
        gtk_button_set_label(GTK_BUTTON(startButton), _("Start"));
        refresh();
    }

    void tick() {
        if (!running && !finished) {
            return;
        }
        if (running && countdown() && currentElapsed() >= totalUs()) {
            running = false;
            elapsedUs = totalUs();
            finished = true;
            finishedAt = g_get_monotonic_time();
            gtk_button_set_label(GTK_BUTTON(startButton), _("Start"));
        }
        refresh();
    }

    void refresh() {
        gint64 us = countdown() ? std::max<gint64>(0, totalUs() - currentElapsed()) : currentElapsed();
        // A countdown shows the started second (5:00, 4:59...), a stopwatch also tenths
        gint64 secs = countdown() ? (us + G_USEC_PER_SEC - 1) / G_USEC_PER_SEC : us / G_USEC_PER_SEC;
        char buf[32];
        if (countdown()) {
            std::snprintf(buf, sizeof(buf), "%d:%02d", static_cast<int>(secs / 60), static_cast<int>(secs % 60));
        } else {
            std::snprintf(buf, sizeof(buf), "%d:%02d.%d", static_cast<int>(secs / 60), static_cast<int>(secs % 60),
                          static_cast<int>((us / 100000) % 10));
        }
        const char* color = nullptr;
        if (finished) {
            // Flash for 10 seconds, with a beep each second for the first 3
            const gint64 since = g_get_monotonic_time() - finishedAt;
            const int phase = static_cast<int>(since / 400000);
            color = phase % 2 == 0 ? "#d62728" : "#ff9f9f";
            const int second = static_cast<int>(since / G_USEC_PER_SEC);
            if (second < 3 && second >= beeps) {
                gdk_display_beep(gdk_display_get_default());
                beeps = second + 1;
            }
            if (since > 10 * G_USEC_PER_SEC) {
                finished = false;
                color = "#d62728";
            }
        } else {
            beeps = 0;
            if (countdown() && running && us <= 10 * G_USEC_PER_SEC) {
                color = "#e07b00";  // the last ten seconds
            }
        }
        setBigText(display, buf, "48000", color);
    }

    GtkWidget* countdownButton;
    GtkWidget* stopwatchButton;
    GtkLabel* display;
    GtkWidget* setRow;
    GtkWidget* quickRow;
    GtkSpinButton* minSpin;
    GtkSpinButton* secSpin;
    GtkWidget* startButton;

    bool running = false;
    bool finished = false;
    gint64 startedAt = 0;
    gint64 elapsedUs = 0;
    gint64 finishedAt = 0;
    int beeps = 0;
};

// ------------------------------------------------------------------------------------------------ Students

class PickerWindow {
public:
    explicit PickerWindow(Control* ctrl) {
        window = makeFloating(ctrl, _("Random student"));
        gtk_window_set_default_size(window, 360, 480);
        GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_set_border_width(GTK_CONTAINER(box), 12);
        gtk_container_add(GTK_CONTAINER(window), box);

        display = GTK_LABEL(gtk_label_new(""));
        gtk_label_set_line_wrap(display, true);
        gtk_label_set_justify(display, GTK_JUSTIFY_CENTER);
        gtk_widget_set_size_request(GTK_WIDGET(display), -1, 90);
        setBigText(display, "?", "30000");
        gtk_box_append(GTK_BOX(box), GTK_WIDGET(display));

        GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_set_halign(buttons, GTK_ALIGN_CENTER);
        GtkWidget* pick = gtk_button_new_with_label(_("Choose"));
        gtk_widget_add_css_class(pick, "suggested-action");
        GtkWidget* restart = gtk_button_new_with_label(_("Start again"));
        gtk_box_append(GTK_BOX(buttons), pick);
        gtk_box_append(GTK_BOX(buttons), restart);
        gtk_box_append(GTK_BOX(box), buttons);

        noRepeat = GTK_CHECK_BUTTON(gtk_check_button_new_with_label(_("Do not repeat until everybody has been chosen")));
        gtk_check_button_set_active(noRepeat, true);
        gtk_box_append(GTK_BOX(box), GTK_WIDGET(noRepeat));

        status = GTK_LABEL(gtk_label_new(""));
        gtk_widget_add_css_class(GTK_WIDGET(status), "dim-label");
        gtk_box_append(GTK_BOX(box), GTK_WIDGET(status));

        GtkWidget* l = gtk_label_new(_("Students (one per line):"));
        gtk_widget_set_halign(l, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(box), l);
        names = GTK_TEXT_VIEW(gtk_text_view_new());
        GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
        gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_IN);
        gtk_widget_set_vexpand(scroll, true);
        gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(names));
        gtk_box_append(GTK_BOX(box), scroll);

        // The list is kept between sessions
        std::ifstream in(listFile());
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        gtk_text_buffer_set_text(gtk_text_view_get_buffer(names), text.c_str(), -1);
        g_signal_connect_swapped(gtk_text_view_get_buffer(names), "changed",
                                 G_CALLBACK(+[](PickerWindow* self) {
                                     self->save();
                                     self->pool.clear();
                                     self->updateStatus();
                                 }),
                                 this);

        g_signal_connect_swapped(pick, "clicked", G_CALLBACK(+[](PickerWindow* self) { self->pick(); }), this);
        g_signal_connect_swapped(restart, "clicked", G_CALLBACK(+[](PickerWindow* self) {
                                     self->pool.clear();
                                     setBigText(self->display, "?", "30000");
                                     self->updateStatus();
                                 }),
                                 this);
        gtk_widget_show_all(box);
        updateStatus();
    }

    GtkWindow* window;

private:
    static auto listFile() -> fs::path { return Util::getConfigFile("aula-alumnos.txt"); }

    auto readNames() const -> std::vector<std::string> {
        GtkTextIter a, b;
        GtkTextBuffer* buf = gtk_text_view_get_buffer(names);
        gtk_text_buffer_get_bounds(buf, &a, &b);
        gchar* text = gtk_text_buffer_get_text(buf, &a, &b, false);
        std::istringstream in(text);
        g_free(text);
        std::vector<std::string> out;
        for (std::string line; std::getline(in, line);) {
            const auto first = line.find_first_not_of(" \t\r");
            if (first == std::string::npos) {
                continue;
            }
            line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
            out.push_back(line);
        }
        return out;
    }

    void save() const {
        GtkTextIter a, b;
        GtkTextBuffer* buf = gtk_text_view_get_buffer(names);
        gtk_text_buffer_get_bounds(buf, &a, &b);
        gchar* text = gtk_text_buffer_get_text(buf, &a, &b, false);
        std::ofstream out(listFile());
        out << text;
        g_free(text);
    }

    void updateStatus() {
        const auto all = readNames();
        gchar* msg = gtk_check_button_get_active(noRepeat) && !pool.empty() ?
                             g_strdup_printf(_("%zu students · %zu still to be chosen"), all.size(), pool.size()) :
                             g_strdup_printf(_("%zu students"), all.size());
        gtk_label_set_text(status, msg);
        g_free(msg);
    }

    void pick() {
        if (animating) {
            return;
        }
        const auto all = readNames();
        if (all.empty()) {
            setBigText(display, _("Write the names below"), "14000");
            return;
        }
        if (!gtk_check_button_get_active(noRepeat) || pool.empty()) {
            pool = all;
            std::shuffle(pool.begin(), pool.end(), rng());
        }
        chosen = pool.back();
        if (gtk_check_button_get_active(noRepeat)) {
            pool.pop_back();  // when it is empty, the next pick starts again with everybody
        } else {
            pool.clear();
        }
        // A short roulette, slowing down, before showing the chosen one
        animating = true;
        step = 0;
        candidates = all;
        scheduleStep();
    }

    void scheduleStep() {
        const guint delay = 40 + static_cast<guint>(step * step) / 2;
        g_timeout_add(delay, +[](gpointer d) -> gboolean {
            auto* self = static_cast<PickerWindow*>(d);
            self->step++;
            if (self->step >= 18) {
                setBigText(self->display, self->chosen, "30000", "#1f6fd1");
                self->animating = false;
                self->updateStatus();
            } else {
                std::uniform_int_distribution<size_t> pickOne(0, self->candidates.size() - 1);
                setBigText(self->display, self->candidates[pickOne(rng())], "30000", "#9aa4b0");
                self->scheduleStep();
            }
            return G_SOURCE_REMOVE;
        },
                      this);
    }

    GtkLabel* display;
    GtkLabel* status;
    GtkCheckButton* noRepeat;
    GtkTextView* names;
    std::vector<std::string> pool;
    std::vector<std::string> candidates;
    std::string chosen;
    bool animating = false;
    int step = 0;
};

// ------------------------------------------------------------------------------------------------ Dice

class DiceWindow {
public:
    explicit DiceWindow(Control* ctrl) {
        window = makeFloating(ctrl, _("Dice"));
        GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_set_border_width(GTK_CONTAINER(box), 12);
        gtk_container_add(GTK_CONTAINER(window), box);

        area = gtk_drawing_area_new();
        gtk_widget_set_size_request(area, 380, 140);
        g_signal_connect(area, "draw", G_CALLBACK(+[](GtkWidget* w, cairo_t* cr, DiceWindow* self) -> gboolean {
                             self->draw(w, cr);
                             return true;
                         }),
                         this);
        gtk_box_append(GTK_BOX(box), area);

        total = GTK_LABEL(gtk_label_new(""));
        gtk_box_append(GTK_BOX(box), GTK_WIDGET(total));

        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_set_halign(row, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(row), gtk_label_new(_("Dice")));
        countSpin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(1, 6, 1));
        gtk_spin_button_set_value(countSpin, 2);
        gtk_box_append(GTK_BOX(row), GTK_WIDGET(countSpin));
        gtk_box_append(GTK_BOX(row), gtk_label_new(_("Faces")));
        facesCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
        for (const char* f: {"4", "6", "8", "10", "12", "20"}) {
            gtk_combo_box_text_append(facesCombo, f, f);
        }
        gtk_combo_box_set_active_id(GTK_COMBO_BOX(facesCombo), "6");
        gtk_box_append(GTK_BOX(row), GTK_WIDGET(facesCombo));
        GtkWidget* rollButton = gtk_button_new_with_label(_("Roll"));
        gtk_widget_add_css_class(rollButton, "suggested-action");
        gtk_box_append(GTK_BOX(row), rollButton);
        gtk_box_append(GTK_BOX(box), row);

        g_signal_connect_swapped(rollButton, "clicked", G_CALLBACK(+[](DiceWindow* self) { self->roll(); }), this);
        g_signal_connect_swapped(countSpin, "value-changed", G_CALLBACK(+[](DiceWindow* self) { self->roll(); }),
                                 this);
        g_signal_connect_swapped(facesCombo, "changed", G_CALLBACK(+[](DiceWindow* self) { self->roll(); }), this);
        gtk_widget_show_all(box);
        roll();
    }

    GtkWindow* window;

private:
    auto faces() const -> int {
        const gchar* id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(facesCombo));
        return id ? std::atoi(id) : 6;
    }

    void randomize() {
        std::uniform_int_distribution<int> d(1, faces());
        values.resize(static_cast<size_t>(gtk_spin_button_get_value_as_int(countSpin)));
        for (int& v: values) {
            v = d(rng());
        }
    }

    void roll() {
        if (rolling > 0) {
            return;
        }
        rolling = 10;
        gtk_label_set_text(total, "");
        g_timeout_add(60, +[](gpointer d) -> gboolean {
            auto* self = static_cast<DiceWindow*>(d);
            self->randomize();
            gtk_widget_queue_draw(self->area);
            if (--self->rolling > 0) {
                return G_SOURCE_CONTINUE;
            }
            int sum = 0;
            for (int v: self->values) {
                sum += v;
            }
            if (self->values.size() > 1) {
                gchar* msg = g_strdup_printf(_("Total: %d"), sum);
                setBigText(self->total, msg, "16000");
                g_free(msg);
            }
            return G_SOURCE_REMOVE;
        },
                      this);
    }

    void draw(GtkWidget* w, cairo_t* cr) const {
        const double W = gtk_widget_get_allocated_width(w);
        const double H = gtk_widget_get_allocated_height(w);
        const size_t n = std::max<size_t>(values.size(), 1);
        const double size = std::min(H - 20, (W - 10) / static_cast<double>(n) - 10);
        const double startX = (W - n * (size + 10) + 10) / 2;
        for (size_t i = 0; i < values.size(); ++i) {
            const double x = startX + i * (size + 10);
            const double y = (H - size) / 2;
            const double r = size * 0.15;
            cairo_new_sub_path(cr);
            cairo_arc(cr, x + size - r, y + r, r, -M_PI / 2, 0);
            cairo_arc(cr, x + size - r, y + size - r, r, 0, M_PI / 2);
            cairo_arc(cr, x + r, y + size - r, r, M_PI / 2, M_PI);
            cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
            cairo_close_path(cr);
            cairo_set_source_rgb(cr, rolling > 0 ? 0.93 : 1, rolling > 0 ? 0.93 : 1, rolling > 0 ? 0.93 : 1);
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, 0.2, 0.2, 0.2);
            cairo_set_line_width(cr, 2);
            cairo_stroke(cr);

            const int v = values[i];
            if (faces() == 6) {
                // Pips, as on a real die
                static const int pips[7][9] = {{0}, {0, 0, 0, 0, 1, 0, 0, 0, 0}, {1, 0, 0, 0, 0, 0, 0, 0, 1},
                                               {1, 0, 0, 0, 1, 0, 0, 0, 1}, {1, 0, 1, 0, 0, 0, 1, 0, 1},
                                               {1, 0, 1, 0, 1, 0, 1, 0, 1}, {1, 0, 1, 1, 0, 1, 1, 0, 1}};
                for (int k = 0; k < 9; ++k) {
                    if (pips[v][k]) {
                        const double px = x + size * (0.25 + 0.25 * (k % 3));
                        const double py = y + size * (0.25 + 0.25 * (k / 3));
                        cairo_new_sub_path(cr);
                        cairo_arc(cr, px, py, size * 0.08, 0, 2 * M_PI);
                        cairo_fill(cr);
                    }
                }
            } else {
                const std::string t = std::to_string(v);
                cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                cairo_set_font_size(cr, size * 0.45);
                cairo_text_extents_t ext;
                cairo_text_extents(cr, t.c_str(), &ext);
                cairo_move_to(cr, x + (size - ext.width) / 2 - ext.x_bearing,
                              y + (size - ext.height) / 2 - ext.y_bearing);
                cairo_show_text(cr, t.c_str());
            }
        }
    }

    GtkWidget* area;
    GtkLabel* total;
    GtkSpinButton* countSpin;
    GtkComboBoxText* facesCombo;
    std::vector<int> values;
    int rolling = 0;
};

TimerWindow* timer = nullptr;
PickerWindow* picker = nullptr;
DiceWindow* dice = nullptr;

}  // namespace

void showTimer(Control* ctrl) {
    if (!timer) {
        timer = new TimerWindow(ctrl);  // kept for the whole session
    }
    gtk_window_present(timer->window);
}

void showStudentPicker(Control* ctrl) {
    if (!picker) {
        picker = new PickerWindow(ctrl);
    }
    gtk_window_present(picker->window);
}

void showDice(Control* ctrl) {
    if (!dice) {
        dice = new DiceWindow(ctrl);
    }
    gtk_window_present(dice->window);
}

}  // namespace xoj::aula
