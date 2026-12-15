/*
 * Xournal++
 *
 * Handles the XournalppCursor
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <array>   // for array
#include <memory>  // for unique_ptr
#include <string>  // for string

#include <gdk/gdk.h>  // for GdkCursor
#include <glib.h>     // for guint, gulong

#include "control/tools/CursorSelectionType.h"  // for CursorSelectionType
#include "gui/handcursor/HandCursor.h"           // for HandCursorSettings, HandImage
#include "gui/inputdevices/InputEvents.h"       // for InputDeviceClass, INP...

#include "filesystem.h"  // for path

class Control;

class XournalppCursor {
public:
    XournalppCursor(Control* control);
    virtual ~XournalppCursor();

    void setCursorBusy(bool busy);
    void updateCursor();

    void setMouseSelectionType(CursorSelectionType selectionType);

    void setMouseDown(bool mouseDown);
    void setInvisible(bool invisible);
    void setInsidePage(bool insidePage);
    void setIsLinkHighlighted(bool higlighted);
    void activateDrawDirCursor(bool enable, bool shift = false, bool ctrl = false);
    void setInputDeviceClass(InputDeviceClass inputDevice);
    void setRotationAngle(double angle);
    void setMirror(bool mirror);

    /// Settings of the "hand with pen" cursor
    auto getHandCursorSettings() const -> const xoj::handcursor::HandCursorSettings& { return handSettings; }
    /// Apply (and save) new settings of the hand cursor
    void setHandCursorSettings(xoj::handcursor::HandCursorSettings settings);
    /// The default hand image of a tool, shipped with Xournal++
    auto getDefaultHandFile(xoj::handcursor::HandKind kind = xoj::handcursor::HandKind::PEN) const -> fs::path;

private:
    void setCursor(guint id);

    GdkCursor* getPenCursor();

    GdkCursor* getEraserCursor();
    GdkCursor* getHighlighterCursor();
    GdkCursor* getResizeCursor(double deltaAngle);

    GdkCursor* createHighlighterOrPenCursor(double alpha);
    /// Whether the hand is shown for this tool now (settings, and pen down if "only while writing")
    auto isHandShown(xoj::handcursor::HandKind kind) const -> bool;
    /// Hand holding the tool, with its tip on the hotspot
    GdkCursor* getHandCursor(xoj::handcursor::HandKind kind);
    /// Fallback drawing if the hand image cannot be loaded
    GdkCursor* createBuiltinHandCursor(bool leftHand, Color color);
    /// Load the hand image of a tool (the user's own one for the pen, if set), if not done yet
    auto ensureHandImage(xoj::handcursor::HandKind kind) -> const xoj::handcursor::HandImage*;
    GdkCursor* createCustomDrawDirCursor(int size, bool shift, bool ctrl);

private:
    InputDeviceClass inputDevice = INPUT_DEVICE_MOUSE;

    Control* control = nullptr;
    bool busy = false;
    bool insidePage = false;
    CursorSelectionType selectionType = CURSOR_SELECTION_NONE;

    bool mouseDown = false;
    bool invisible = false;
    bool linkHighlighted = false;

    // One shot drawDir custom cursor -drawn instead of pen/stylus then cleared.
    bool drawDirActive = false;
    bool drawDirShift = false;
    bool drawDirCtrl = false;

    // avoid re-assigning same cursor
    guint currentCursor = 0;        // enum AVAILABLECURSORS
    gulong currentCursorFlavour{};  // for different flavours of a cursor (i.e. drawdir, pen and highlighter custom
                                    // cursors)

    // for resizing rotated/mirrored selections
    double angle = 0;
    bool mirror = false;

    xoj::handcursor::HandCursorSettings handSettings;
    std::array<std::unique_ptr<xoj::handcursor::HandImage>, 3> handImages;
    std::array<bool, 3> handImageFailed{};
    unsigned handVersion = 0;  ///< Incremented when the settings change, to rebuild the cursor
};
