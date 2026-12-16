#include "FigureLibraryWindow.h"

#include <memory>  // for unique_ptr
#include <set>     // for set

#include "control/Control.h"              // for Control
#include "control/aula/InsertElements.h"  // for insertAsSelection
#include "control/tools/EditSelection.h"  // for EditSelection
#include "gui/MainWindow.h"               // for MainWindow
#include "gui/XournalView.h"              // for XournalView
#include "util/StringUtils.h"             // for char_cast
#include "util/gtk4_helper.h"             // for gtk_box_append
#include "util/i18n.h"                    // for _

namespace xoj::aula {

namespace {
/// The only window; never destroyed (it is hidden when closed), so that nothing runs after GTK has ended
FigureLibraryWindow* instance = nullptr;
constexpr int THUMB = 88;

/// Name of a category as shown ("" is the root folder of the user)
auto categoryLabel(const Figure& f) -> std::string {
    if (f.category.empty()) {
        return _("My figures");
    }
    return f.category;
}

/// The figure that a menu item was made for
auto findFigure(GtkMenuItem* it, const std::vector<Figure>& figures) -> const Figure* {
    const char* file = static_cast<const char*>(g_object_get_data(G_OBJECT(it), "figure-file"));
    for (const auto& fig: figures) {
        if (file && char_cast(fig.file.u8string()) == file) {
            return &fig;
        }
    }
    return nullptr;
}

auto lower(const std::string& s) -> std::string {
    gchar* l = g_utf8_strdown(s.c_str(), -1);
    std::string r(l);
    g_free(l);
    return r;
}
}  // namespace

void FigureLibraryWindow::show(Control* ctrl) {
    if (!instance) {
        instance = new FigureLibraryWindow(ctrl);
    } else {
        instance->reload();
    }
    gtk_window_present(instance->window);
}

FigureLibraryWindow::FigureLibraryWindow(Control* ctrl): ctrl(ctrl) {
    window = GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL));
    gtk_window_set_title(window, _("Figure library"));
    gtk_window_set_default_size(window, 430, 600);
    gtk_window_set_transient_for(window, ctrl->getGtkWindow());
    gtk_window_set_type_hint(window, GDK_WINDOW_TYPE_HINT_UTILITY);
    // Closing only hides it: it opens again as it was
    g_signal_connect(window, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), nullptr);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_container_add(GTK_CONTAINER(window), box);

    GtkWidget* top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    categoryCombo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_box_append(GTK_BOX(top), GTK_WIDGET(categoryCombo));
    searchEntry = GTK_ENTRY(gtk_search_entry_new());
    gtk_entry_set_placeholder_text(searchEntry, _("Search"));
    gtk_widget_set_hexpand(GTK_WIDGET(searchEntry), true);
    gtk_box_append(GTK_BOX(top), GTK_WIDGET(searchEntry));
    gtk_box_append(GTK_BOX(box), top);

    GtkWidget* hint = gtk_label_new(_("Click a figure to insert it in the page. Right click for more options."));
    gtk_label_set_wrap(GTK_LABEL(hint), true);
    gtk_label_set_xalign(GTK_LABEL(hint), 0);
    gtk_widget_add_css_class(hint, "dim-label");
    gtk_box_append(GTK_BOX(box), hint);

    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scroll, true);
    flowBox = GTK_FLOW_BOX(gtk_flow_box_new());
    gtk_flow_box_set_selection_mode(flowBox, GTK_SELECTION_NONE);
    gtk_flow_box_set_homogeneous(flowBox, true);
    gtk_flow_box_set_max_children_per_line(flowBox, 12);
    gtk_flow_box_set_row_spacing(flowBox, 4);
    gtk_flow_box_set_column_spacing(flowBox, 4);
    gtk_widget_set_valign(GTK_WIDGET(flowBox), GTK_ALIGN_START);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(flowBox));
    gtk_box_append(GTK_BOX(box), scroll);

    statusLabel = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_xalign(statusLabel, 0);
    gtk_label_set_ellipsize(statusLabel, PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(statusLabel));

    GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget* save = gtk_button_new_with_label(_("Save selection…"));
    GtkWidget* import = gtk_button_new_with_label(_("Import…"));
    GtkWidget* folder = gtk_button_new_with_label(_("Open folder"));
    gtk_widget_set_tooltip_text(save, _("Save the selected drawing as a new figure"));
    gtk_widget_set_tooltip_text(import, _("Add .xopp figures, SVG pictures or images"));
    gtk_box_append(GTK_BOX(buttons), save);
    gtk_box_append(GTK_BOX(buttons), import);
    gtk_box_append(GTK_BOX(buttons), folder);
    gtk_box_append(GTK_BOX(box), buttons);

    g_signal_connect_swapped(save, "clicked", G_CALLBACK(+[](FigureLibraryWindow* self) {
                                 saveSelection(self->ctrl, self->window);
                                 self->reload();
                             }),
                             this);
    g_signal_connect_swapped(import, "clicked", G_CALLBACK(+[](FigureLibraryWindow* self) { self->importFiles(); }),
                             this);
    g_signal_connect_swapped(folder, "clicked",
                             G_CALLBACK(+[](FigureLibraryWindow*) { openUri(FigureLibrary::userFolder()); }), this);
    g_signal_connect_swapped(categoryCombo, "changed",
                             G_CALLBACK(+[](FigureLibraryWindow* self) { self->fillFlowBox(); }), this);
    g_signal_connect_swapped(searchEntry, "changed",
                             G_CALLBACK(+[](FigureLibraryWindow* self) { self->fillFlowBox(); }), this);

    reload();
    gtk_widget_show_all(box);
}

FigureLibraryWindow::~FigureLibraryWindow() {
    for (auto& [file, t]: thumbnails) {
        cairo_surface_destroy(t.second);
    }
    gtk_widget_destroy(GTK_WIDGET(window));
}

void FigureLibraryWindow::reload() {
    figures = FigureLibrary::list(ctrl->getGladeSearchPath());

    // Categories: "All", then each one, keeping the current choice
    gchar* current = gtk_combo_box_text_get_active_text(categoryCombo);
    std::string keep = current ? current : "";
    g_free(current);
    g_signal_handlers_block_matched(categoryCombo, G_SIGNAL_MATCH_DATA, 0, 0, nullptr, nullptr, this);
    gtk_combo_box_text_remove_all(categoryCombo);
    gtk_combo_box_text_append_text(categoryCombo, _("All"));
    std::vector<std::string> cats;
    std::set<std::string> seen;
    for (const auto& f: figures) {
        if (seen.insert(categoryLabel(f)).second) {
            cats.push_back(categoryLabel(f));
        }
    }
    if (!seen.count(_("My figures"))) {
        cats.emplace_back(_("My figures"));
    }
    int active = 0;
    for (size_t i = 0; i < cats.size(); ++i) {
        gtk_combo_box_text_append_text(categoryCombo, cats[i].c_str());
        if (cats[i] == keep) {
            active = static_cast<int>(i) + 1;
        }
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(categoryCombo), active);
    g_signal_handlers_unblock_matched(categoryCombo, G_SIGNAL_MATCH_DATA, 0, 0, nullptr, nullptr, this);
    fillFlowBox();
}

auto FigureLibraryWindow::thumbnail(const Figure& f) -> cairo_surface_t* {
    std::error_code ec;
    const auto mtime = fs::last_write_time(f.file, ec);
    const std::string key(char_cast(f.file.u8string()));
    if (auto it = thumbnails.find(key); it != thumbnails.end()) {
        if (it->second.first == mtime) {
            return it->second.second;
        }
        cairo_surface_destroy(it->second.second);
        thumbnails.erase(it);
    }
    cairo_surface_t* s = FigureLibrary::renderThumbnail(f.file, THUMB);
    if (s) {
        thumbnails[key] = {mtime, s};
    }
    return s;
}

void FigureLibraryWindow::fillFlowBox() {
    GList* children = gtk_container_get_children(GTK_CONTAINER(flowBox));
    for (GList* c = children; c; c = c->next) {
        gtk_widget_destroy(GTK_WIDGET(c->data));
    }
    g_list_free(children);

    gchar* cat = gtk_combo_box_text_get_active_text(categoryCombo);
    const std::string category = cat ? cat : "";
    g_free(cat);
    const bool all = gtk_combo_box_get_active(GTK_COMBO_BOX(categoryCombo)) <= 0;
    const std::string search = lower(gtk_entry_get_text(searchEntry));

    int shown = 0;
    for (size_t i = 0; i < figures.size(); ++i) {
        const Figure& f = figures[i];
        if (!all && categoryLabel(f) != category) {
            continue;
        }
        if (!search.empty() && lower(f.name).find(search) == std::string::npos &&
            lower(categoryLabel(f)).find(search) == std::string::npos) {
            continue;
        }
        GtkWidget* button = gtk_button_new();
        gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
        GtkWidget* vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        if (cairo_surface_t* s = thumbnail(f)) {
            gtk_box_append(GTK_BOX(vbox), gtk_image_new_from_surface(s));
        }
        GtkWidget* name = gtk_label_new(f.name.c_str());
        gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(name), 12);
        gtk_box_append(GTK_BOX(vbox), name);
        gtk_container_add(GTK_CONTAINER(button), vbox);
        gtk_widget_set_tooltip_text(button, (categoryLabel(f) + " · " + f.name).c_str());
        g_object_set_data(G_OBJECT(button), "figure-index", GSIZE_TO_POINTER(i));
        g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkButton* b, FigureLibraryWindow* self) {
                             size_t idx = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(b), "figure-index"));
                             if (idx < self->figures.size()) {
                                 self->insertFigure(self->figures[idx]);
                             }
                         }),
                         this);
        g_signal_connect(button, "button-press-event",
                         G_CALLBACK(+[](GtkWidget* b, GdkEventButton* ev, FigureLibraryWindow* self) -> gboolean {
                             if (ev->button != 3) {
                                 return false;
                             }
                             size_t idx = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(b), "figure-index"));
                             if (idx < self->figures.size()) {
                                 self->showFigureMenu(self->figures[idx], reinterpret_cast<GdkEvent*>(ev));
                             }
                             return true;
                         }),
                         this);
        gtk_flow_box_insert(flowBox, button, -1);
        shown++;
    }
    gtk_widget_show_all(GTK_WIDGET(flowBox));
    if (shown == 0) {
        gtk_label_set_text(statusLabel, _("No figures here yet. Select a drawing and press \"Save selection…\"."));
    } else {
        gtk_label_set_text(statusLabel, "");
    }
}

void FigureLibraryWindow::insertFigure(const Figure& f) {
    auto elements = FigureLibrary::loadElements(f.file);
    if (elements.empty()) {
        gtk_label_set_text(statusLabel, _("The figure could not be read"));
        return;
    }
    insertAsSelection(ctrl, std::move(elements));
    gtk_label_set_text(statusLabel, (std::string(_("Inserted:")) + " " + f.name).c_str());
}

void FigureLibraryWindow::showFigureMenu(const Figure& f, GdkEvent* event) {
    GtkWidget* menu = gtk_menu_new();
    auto item = [&](const char* text, void (*cb)(GtkMenuItem*, FigureLibraryWindow*)) {
        GtkWidget* it = gtk_menu_item_new_with_label(text);
        g_object_set_data_full(G_OBJECT(it), "figure-file", g_strdup(char_cast(f.file.u8string().c_str())),
                               g_free);
        g_signal_connect(it, "activate", G_CALLBACK(cb), this);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), it);
        return it;
    };
    item(_("Insert"), +[](GtkMenuItem* it, FigureLibraryWindow* self) {
        if (const Figure* fig = findFigure(it, self->figures)) {
            self->insertFigure(*fig);
        }
    });
    item(_("Export as SVG…"), +[](GtkMenuItem* it, FigureLibraryWindow* self) {
        if (const Figure* fig = findFigure(it, self->figures)) {
            self->exportFigure(*fig);
        }
    });
    item(_("Open to edit"), +[](GtkMenuItem* it, FigureLibraryWindow* self) {
        if (const Figure* fig = findFigure(it, self->figures)) {
            openUri(fig->file);
        }
    });
    if (!f.builtin) {
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
        item(_("Delete"), +[](GtkMenuItem* it, FigureLibraryWindow* self) {
            if (const Figure* fig = findFigure(it, self->figures)) {
                self->deleteFigure(*fig);
            }
        });
    }
    gtk_widget_show_all(menu);
    g_signal_connect(menu, "deactivate", G_CALLBACK(+[](GtkWidget* m) {
                         g_idle_add(+[](gpointer m) -> gboolean {
                             gtk_widget_destroy(GTK_WIDGET(m));
                             return G_SOURCE_REMOVE;
                         },
                                    m);
                     }),
                     nullptr);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), event);
}

void FigureLibraryWindow::exportFigure(const Figure& f) {
    GtkWidget* chooser = gtk_file_chooser_dialog_new(_("Export as SVG"), window, GTK_FILE_CHOOSER_ACTION_SAVE,
                                                     _("_Cancel"), GTK_RESPONSE_CANCEL, _("_Save"),
                                                     GTK_RESPONSE_ACCEPT, nullptr);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(chooser), true);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(chooser), (f.name + ".svg").c_str());
    if (gtk_dialog_run(GTK_DIALOG(chooser)) == GTK_RESPONSE_ACCEPT) {
        gchar* file = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser));
        std::string error;
        if (file && FigureLibrary::exportSvg(f.file, fs::u8path(file), error)) {
            gtk_label_set_text(statusLabel, (std::string(_("Saved:")) + " " + file).c_str());
        } else {
            gtk_label_set_text(statusLabel, error.c_str());
        }
        g_free(file);
    }
    gtk_widget_destroy(chooser);
}

void FigureLibraryWindow::deleteFigure(const Figure& f) {
    GtkWidget* ask = gtk_message_dialog_new(window, GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO,
                                            _("Delete the figure \"%s\"? This cannot be undone."), f.name.c_str());
    const int res = gtk_dialog_run(GTK_DIALOG(ask));
    gtk_widget_destroy(ask);
    if (res != GTK_RESPONSE_YES) {
        return;
    }
    std::error_code ec;
    fs::remove(f.file, ec);
    reload();
}

void FigureLibraryWindow::importFiles() {
    GtkWidget* chooser = gtk_file_chooser_dialog_new(_("Import figures"), window, GTK_FILE_CHOOSER_ACTION_OPEN,
                                                     _("_Cancel"), GTK_RESPONSE_CANCEL, _("_Open"),
                                                     GTK_RESPONSE_ACCEPT, nullptr);
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(chooser), true);
    GtkFileFilter* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, _("Figures and pictures (xopp, svg, png, jpg)"));
    for (const char* p: {"*.xopp", "*.svg", "*.SVG", "*.png", "*.PNG", "*.jpg", "*.JPG", "*.jpeg"}) {
        gtk_file_filter_add_pattern(filter, p);
    }
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), filter);

    if (gtk_dialog_run(GTK_DIALOG(chooser)) == GTK_RESPONSE_ACCEPT) {
        GSList* files = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(chooser));
        int ok = 0;
        std::string lastError;
        for (GSList* l = files; l; l = l->next) {
            std::string error;
            if (FigureLibrary::importFile(fs::u8path(static_cast<char*>(l->data)), "", error)) {
                ok++;
            } else {
                lastError = error;
            }
            g_free(l->data);
        }
        g_slist_free(files);
        reload();
        gchar* msg = g_strdup_printf(_("%d figures imported"), ok);
        gtk_label_set_text(statusLabel, lastError.empty() ? msg : (std::string(msg) + " · " + lastError).c_str());
        g_free(msg);
    }
    gtk_widget_destroy(chooser);
}

void FigureLibraryWindow::openUri(const fs::path& p) {
    gchar* uri = g_filename_to_uri(char_cast(p.u8string().c_str()), nullptr, nullptr);
    if (uri) {
        g_app_info_launch_default_for_uri(uri, nullptr, nullptr);
        g_free(uri);
    }
}

void FigureLibraryWindow::saveSelection(Control* ctrl, GtkWindow* parent) {
    EditSelection* sel = ctrl->getWindow() ? ctrl->getWindow()->getXournal()->getSelection() : nullptr;
    if (!sel || sel->getElementsView().begin() == sel->getElementsView().end()) {
        GtkWidget* msg = gtk_message_dialog_new(
                parent, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s",
                _("First select the drawing with the selection tool (rectangle or lasso), then save it."));
        gtk_dialog_run(GTK_DIALOG(msg));
        gtk_widget_destroy(msg);
        return;
    }

    GtkWidget* dialog = gtk_dialog_new_with_buttons(_("Save as figure"), parent, GTK_DIALOG_MODAL, _("_Cancel"),
                                                    GTK_RESPONSE_CANCEL, _("_Save"), GTK_RESPONSE_ACCEPT, nullptr);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new(_("Name")), 0, 0, 1, 1);
    GtkWidget* name = gtk_entry_new();
    gtk_entry_set_activates_default(GTK_ENTRY(name), true);
    gtk_entry_set_placeholder_text(GTK_ENTRY(name), _("for example: Erlenmeyer flask"));
    gtk_grid_attach(GTK_GRID(grid), name, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new(_("Category")), 0, 1, 1, 1);
    GtkWidget* cat = gtk_combo_box_text_new_with_entry();
    std::set<std::string> cats;
    std::error_code ec;
    for (const auto& e: fs::directory_iterator(FigureLibrary::userFolder(), ec)) {
        if (e.is_directory()) {
            cats.insert(std::string(char_cast(e.path().filename().u8string())));
        }
    }
    for (const auto& c: cats) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(cat), c.c_str());
    }
    gtk_entry_set_placeholder_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(cat))), _("My figures"));
    gtk_grid_attach(GTK_GRID(grid), cat, 1, 1, 1, 1);
    gtk_box_append(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);
    gtk_widget_show_all(dialog);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        std::string n = gtk_entry_get_text(GTK_ENTRY(name));
        gchar* c = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(cat));
        std::string category = c ? c : "";
        g_free(c);
        if (n.find_first_not_of(' ') == std::string::npos) {
            n = _("Figure");
        }
        std::vector<const Element*> elements;
        for (const auto* e: sel->getElementsView()) {
            elements.push_back(e);
        }
        std::string error;
        if (!FigureLibrary::saveFigure(elements, n, category, error)) {
            GtkWidget* msg = gtk_message_dialog_new(parent, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
                                                    "%s", error.c_str());
            gtk_dialog_run(GTK_DIALOG(msg));
            gtk_widget_destroy(msg);
        }
    }
    gtk_widget_destroy(dialog);
    if (instance) {
        instance->reload();
    }
}

}  // namespace xoj::aula
