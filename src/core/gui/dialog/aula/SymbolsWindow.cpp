#include "SymbolsWindow.h"

#include <memory>  // for make_unique
#include <vector>  // for vector

#include <gtk/gtk.h>

#include "control/Control.h"              // for Control
#include "control/ToolHandler.h"          // for ToolHandler
#include "control/aula/Formula.h"         // for formatFormula
#include "control/aula/InsertElements.h"  // for insertAsSelection
#include "control/settings/Settings.h"    // for Settings
#include "control/tools/TextEditor.h"     // for TextEditor
#include "gui/MainWindow.h"               // for MainWindow
#include "gui/XournalView.h"              // for XournalView
#include "model/Text.h"                   // for Text
#include "util/gtk4_helper.h"             // for gtk_box_append
#include "util/i18n.h"                    // for _

namespace xoj::aula {

namespace {

struct Group {
    const char* title;
    std::vector<const char*> symbols;
};

auto groups() -> const std::vector<Group>& {
    static const std::vector<Group> g = {
            {N_("Chemistry"),
             {"→", "⇌", "⇄", "←", "↑", "↓", "Δ", "°", "·", "⁺", "⁻", "²⁺", "³⁺", "²⁻", "³⁻", "₂", "₃", "₄",
              "(s)", "(l)", "(g)", "(ac)", "e⁻", "pH", "pOH", "[H⁺]", "mol", "M", "°C", "K", "atm", "kPa", "g/mol",
              "mol/L", "≈", "×10ⁿ"}},
            {N_("Physics"),
             {"Δ", "°", "Ω", "μ", "λ", "ν", "ρ", "θ", "ω", "α", "τ", "ε₀", "μ₀", "ħ", "√", "±", "×", "·", "÷", "≈",
              "∝", "∞", "→", "⊥", "∥", "∠", "ℓ", "v₀", "x₀", "m/s", "m/s²", "N", "J", "W", "Pa", "N·m", "kg·m/s", "Hz",
              "V", "A", "C", "T", "eV"}},
            {N_("Mathematics"),
             {"±", "×", "÷", "·", "≠", "≈", "≡", "≤", "≥", "√", "∛", "∞", "π", "∑", "∏", "∫", "∂", "∇", "∈", "∉", "⊂",
              "⊆", "∪", "∩", "∅", "ℕ", "ℤ", "ℚ", "ℝ", "ℂ", "∀", "∃", "⇒", "⇔", "∠", "⊥", "∥", "°", "′", "″", "²",
              "³", "ⁿ", "½", "⅓", "¼", "¾", "‰", "%", "f(x)", "f′(x)", "log", "ln", "sen", "cos", "tg"}},
            {N_("Greek"),
             {"α", "β", "γ", "δ", "ε", "ζ", "η", "θ", "ι", "κ", "λ", "μ", "ν", "ξ", "π", "ρ", "σ", "τ", "υ", "φ",
              "χ", "ψ", "ω", "Γ", "Δ", "Θ", "Λ", "Ξ", "Π", "Σ", "Φ", "Ψ", "Ω"}},
    };
    return g;
}

/// Physical constants, inserted as a line of text
const std::vector<std::pair<const char*, const char*>>& constants() {
    static const std::vector<std::pair<const char*, const char*>> c = {
            {N_("Gravity on Earth"), "g = 9,8 m/s²"},
            {N_("Speed of light"), "c = 3,00·10⁸ m/s"},
            {N_("Gravitational constant"), "G = 6,67·10⁻¹¹ N·m²/kg²"},
            {N_("Coulomb constant"), "k = 9,0·10⁹ N·m²/C²"},
            {N_("Elementary charge"), "e = 1,60·10⁻¹⁹ C"},
            {N_("Electron mass"), "mₑ = 9,11·10⁻³¹ kg"},
            {N_("Proton mass"), "mₚ = 1,67·10⁻²⁷ kg"},
            {N_("Planck constant"), "h = 6,63·10⁻³⁴ J·s"},
            {N_("Avogadro number"), "Nₐ = 6,022·10²³ mol⁻¹"},
            {N_("Gas constant"), "R = 8,314 J/(mol·K) = 0,082 atm·L/(mol·K)"},
            {N_("Boltzmann constant"), "k_B = 1,38·10⁻²³ J/K"},
            {N_("Speed of sound in air"), "v = 340 m/s"},
            {N_("Density of water"), "ρ = 1000 kg/m³"},
            {N_("Atmospheric pressure"), "1 atm = 101 325 Pa = 760 mmHg"},
    };
    return c;
}

class SymbolsWindow {
public:
    explicit SymbolsWindow(Control* ctrl): ctrl(ctrl) {
        window = GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL));
        gtk_window_set_title(window, _("Symbols and formulas"));
        gtk_window_set_transient_for(window, ctrl->getGtkWindow());
        gtk_window_set_type_hint(window, GDK_WINDOW_TYPE_HINT_UTILITY);
        gtk_window_set_keep_above(window, true);
        gtk_window_set_default_size(window, 440, 520);
        // It must not take the keyboard from a text being edited when clicked
        gtk_window_set_accept_focus(window, true);
        g_signal_connect(window, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), nullptr);

        GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_set_border_width(GTK_CONTAINER(box), 10);
        gtk_container_add(GTK_CONTAINER(window), box);

        // Formula
        GtkWidget* l = gtk_label_new(_("Formula (H2SO4, Fe3+, SO4 2-, 2H2 + O2 -> 2H2O, x^2, v_0, 10^-19):"));
        gtk_label_set_wrap(GTK_LABEL(l), true);
        gtk_label_set_xalign(GTK_LABEL(l), 0);
        gtk_box_append(GTK_BOX(box), l);
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        entry = GTK_ENTRY(gtk_entry_new());
        gtk_widget_set_hexpand(GTK_WIDGET(entry), true);
        gtk_entry_set_placeholder_text(entry, "CuSO4*5H2O");
        GtkWidget* insert = gtk_button_new_with_label(_("Insert"));
        gtk_widget_add_css_class(insert, "suggested-action");
        gtk_box_append(GTK_BOX(row), GTK_WIDGET(entry));
        gtk_box_append(GTK_BOX(row), insert);
        gtk_box_append(GTK_BOX(box), row);
        preview = GTK_LABEL(gtk_label_new(""));
        gtk_label_set_selectable(preview, true);
        gtk_label_set_xalign(preview, 0);
        gtk_box_append(GTK_BOX(box), GTK_WIDGET(preview));

        g_signal_connect_swapped(entry, "changed", G_CALLBACK(+[](SymbolsWindow* self) { self->updatePreview(); }),
                                 this);
        auto doInsert = +[](SymbolsWindow* self) {
            const std::string f = formatFormula(gtk_entry_get_text(self->entry));
            if (!f.empty()) {
                insertTextInPage(self->ctrl, f);
            }
        };
        g_signal_connect_swapped(insert, "clicked", G_CALLBACK(doInsert), this);
        g_signal_connect_swapped(entry, "activate", G_CALLBACK(doInsert), this);

        // Symbols
        GtkWidget* notebook = gtk_notebook_new();
        gtk_widget_set_vexpand(notebook, true);
        for (const auto& g: groups()) {
            GtkWidget* flow = gtk_flow_box_new();
            gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(flow), GTK_SELECTION_NONE);
            gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(flow), 20);
            gtk_widget_set_valign(flow, GTK_ALIGN_START);
            for (const char* s: g.symbols) {
                GtkWidget* b = gtk_button_new_with_label(s);
                gtk_widget_set_size_request(b, 40, 34);
                g_object_set_data(G_OBJECT(b), "symbol", const_cast<char*>(s));
                g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton* b, SymbolsWindow* self) {
                                     insertTextInPage(self->ctrl,
                                                      static_cast<const char*>(g_object_get_data(G_OBJECT(b), "symbol")));
                                 }),
                                 this);
                gtk_container_add(GTK_CONTAINER(flow), b);
            }
            GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
            gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
            gtk_container_add(GTK_CONTAINER(scroll), flow);
            gtk_notebook_append_page(GTK_NOTEBOOK(notebook), scroll, gtk_label_new(_(g.title)));
        }
        // Constants
        GtkWidget* list = gtk_list_box_new();
        gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_NONE);
        for (const auto& [name, value]: constants()) {
            GtkWidget* b = gtk_button_new();
            gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
            GtkWidget* r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
            GtkWidget* n = gtk_label_new(_(name));
            gtk_widget_set_hexpand(n, true);
            gtk_label_set_xalign(GTK_LABEL(n), 0);
            gtk_widget_add_css_class(n, "dim-label");
            gtk_box_append(GTK_BOX(r), n);
            gtk_box_append(GTK_BOX(r), gtk_label_new(value));
            gtk_container_add(GTK_CONTAINER(b), r);
            g_object_set_data(G_OBJECT(b), "symbol", const_cast<char*>(value));
            g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton* b, SymbolsWindow* self) {
                                 insertTextInPage(self->ctrl,
                                                  static_cast<const char*>(g_object_get_data(G_OBJECT(b), "symbol")));
                             }),
                             this);
            gtk_container_add(GTK_CONTAINER(list), b);
        }
        GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
        gtk_container_add(GTK_CONTAINER(scroll), list);
        gtk_notebook_append_page(GTK_NOTEBOOK(notebook), scroll, gtk_label_new(_("Constants")));
        gtk_box_append(GTK_BOX(box), notebook);

        GtkWidget* hint = gtk_label_new(
                _("The symbol goes into the text you are editing; if you are not editing one, a new text is "
                  "created in the page, ready to be moved."));
        gtk_label_set_wrap(GTK_LABEL(hint), true);
        gtk_label_set_xalign(GTK_LABEL(hint), 0);
        gtk_widget_add_css_class(hint, "dim-label");
        gtk_box_append(GTK_BOX(box), hint);

        gtk_widget_show_all(box);
        updatePreview();
    }

    void updatePreview() {
        const std::string f = formatFormula(gtk_entry_get_text(entry));
        gchar* esc = g_markup_escape_text(f.c_str(), -1);
        gchar* markup = g_strdup_printf("<span size='20000'>%s</span>", esc);
        gtk_label_set_markup(preview, markup);
        g_free(markup);
        g_free(esc);
    }

    GtkWindow* window;

private:
    Control* ctrl;
    GtkEntry* entry;
    GtkLabel* preview;
};

SymbolsWindow* instance = nullptr;
}  // namespace

void insertTextInPage(Control* ctrl, const std::string& text) {
    if (!ctrl->getWindow()) {
        return;
    }
    if (TextEditor* te = ctrl->getWindow()->getXournal()->getTextEditor()) {
        te->insertText(text);
        return;
    }
    auto t = std::make_unique<Text>();
    t->setText(text);
    t->setFont(ctrl->getSettings()->getFont());
    t->setColor(ctrl->getToolHandler()->getColor());
    std::vector<ElementPtr> elements;
    elements.push_back(std::move(t));
    insertAsSelection(ctrl, std::move(elements));
}

void showSymbols(Control* ctrl) {
    if (!instance) {
        instance = new SymbolsWindow(ctrl);
    }
    gtk_window_present(instance->window);
}

}  // namespace xoj::aula
