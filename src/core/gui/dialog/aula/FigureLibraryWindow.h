/*
 * Xournal++
 *
 * Window of the library of figures: thumbnails by category, click to insert, save the selection, import,
 * export as SVG. It stays open beside the page while working (only one instance).
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <map>     // for map
#include <string>  // for string
#include <vector>  // for vector

#include <gtk/gtk.h>

#include "control/aula/FigureLibrary.h"  // for Figure

class Control;

namespace xoj::aula {

class FigureLibraryWindow {
public:
    /// Show the window (created on first use)
    static void show(Control* ctrl);
    /// Ask for a name and save the current selection as a figure
    static void saveSelection(Control* ctrl, GtkWindow* parent);

    ~FigureLibraryWindow();

private:
    explicit FigureLibraryWindow(Control* ctrl);
    void reload();
    void fillFlowBox();
    void insertFigure(const Figure& f);
    void showFigureMenu(const Figure& f, GdkEvent* event);
    void exportFigure(const Figure& f);
    void deleteFigure(const Figure& f);
    void importFiles();
    auto thumbnail(const Figure& f) -> cairo_surface_t*;

    static void openUri(const fs::path& p);

private:
    Control* ctrl;
    GtkWindow* window;
    GtkComboBoxText* categoryCombo;
    GtkEntry* searchEntry;
    GtkFlowBox* flowBox;
    GtkLabel* statusLabel;

    std::vector<Figure> figures;
    /// Thumbnails by file, with the modification time they were made for
    std::map<std::string, std::pair<fs::file_time_type, cairo_surface_t*>> thumbnails;
};

}  // namespace xoj::aula
