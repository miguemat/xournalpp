/*
 * Xournal++
 *
 * Replay of the writing of a page, stroke by stroke, as it was drawn (in the order of the layers and of the
 * strokes): to go over the solution of an exercise again, or to record it with a screen recorder.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <vector>  // for vector

#include <gtk/gtk.h>

#include "model/Element.h"  // for ElementPtr
#include "model/PageRef.h"  // for PageRef

class Control;

namespace xoj::aula {

class InkReplayWindow {
public:
    /// Open a replay of the current page
    static void show(Control* ctrl);

    ~InkReplayWindow();

    /// Time needed to draw a stroke of this length at speed 1, in seconds (exposed for tests)
    static auto strokeDuration(double lengthPt) -> double;

private:
    InkReplayWindow(Control* ctrl, PageRef page);

    void tick(double dt);
    void setPlaying(bool play);
    void restart();
    void seek(size_t elementIndex);
    void invalidateCache();
    void updateProgress();
    void draw(cairo_t* cr, int width, int height);

private:
    GtkWindow* window;
    GtkWidget* area;
    GtkWidget* playButton;
    GtkRange* progress;
    GtkComboBoxText* speedCombo;
    gulong progressHandler = 0;

    PageRef page;                       ///< for the background
    std::vector<ElementPtr> elements;   ///< copies of the elements, in drawing order
    std::vector<double> lengths;        ///< length of each element (0 for texts and images)

    size_t done = 0;     ///< number of elements completely drawn
    double partial = 0;  ///< length of the current stroke already drawn
    double pause = 0;    ///< seconds to wait before the next element
    bool playing = false;
    gint64 lastTick = 0;
    guint timer = 0;

    cairo_surface_t* cache = nullptr;  ///< background and the elements before `done`, at the size of the area
    size_t cacheDone = 0;
    int cacheW = 0, cacheH = 0;
    double scale = 1, offX = 0, offY = 0;
};

}  // namespace xoj::aula
