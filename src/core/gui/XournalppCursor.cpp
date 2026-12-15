#include "XournalppCursor.h"

#include <cmath>             // for cos, sin, M_PI, NAN, fmod
#include <cstdint>           // for uint32_t
#include <initializer_list>  // for initializer_list

#include <cairo.h>                  // for cairo_move_to, cairo_lin...
#include <gdk-pixbuf/gdk-pixbuf.h>  // for GdkPixbuf
#include <glib-object.h>            // for g_object_unref
#include <gtk/gtk.h>                // for gtk_widget_get_window

#include "control/Control.h"                 // for Control
#include "control/ToolEnums.h"               // for TOOL_HAND, TOOL_PEN, TOO...
#include "control/ToolHandler.h"             // for ToolHandler
#include "control/settings/Settings.h"       // for Settings
#include "control/settings/SettingsEnums.h"  // for STYLUS_CURSOR_BIG, STYLU...
#include "control/zoom/ZoomControl.h"        // for ZoomControl
#include "gui/GladeSearchpath.h"             // for GladeSearchpath
#include "gui/MainWindow.h"                  // for MainWindow
#include "util/Color.h"                      // for argb_to_GdkRGBA, rgb_to_...
#include "util/StringUtils.h"                // for char_cast
#include "util/safe_casts.h"                 // for ceil_cast

#include "XournalView.h"  // for XournalView


// NOTE:  Every cursor change must result in the setting of this->currentCursor to the new cursor type even for custom
// cursors.
// Custom cursors can also compare then set this->currentCursorFlavour to notice changes in colour or size etc. The
// flavour calculation is specific to each cursor type and is calculated differently within each type.


//  All the cursors we want to use. WARNING Make sure to set their css names in cssCursors[] below WARNING
enum AVAILABLECURSORS {
    CRSR_nullptr = 0,  // <--- Do Not Modify
    CRSR_BUSY,
    CRSR_MOVE,
    CRSR_MOVING,
    CRSR_GRAB,
    CRSR_GRABBING,
    CRSR_TOP_LEFT_CORNER,
    CRSR_TOP_RIGHT_CORNER,
    CRSR_BOTTOM_LEFT_CORNER,
    CRSR_BOTTOM_RIGHT_CORNER,
    CRSR_SB_H_DOUBLE_ARROW,
    CRSR_EXCHANGE,
    CRSR_PIRATE,
    CRSR_SB_V_DOUBLE_ARROW,
    CRSR_ARROW,
    CRSR_BLANK_CURSOR,
    CRSR_XTERM,
    CRSR_DEFAULT,
    CRSR_HAND2,
    CRSR_TCROSS,
    CRSR_PENORHIGHLIGHTER,
    CRSR_ERASER,
    CRSR_DRAWDIRNONE,       // drawdir* keep these consecutive and in order: none,shift,ctrl,shiftctrl
    CRSR_DRAWDIRSHIFT,      // "
    CRSR_DRAWDIRCTRL,       // "
    CRSR_DRAWDIRSHIFTCTRL,  // "
    CRSR_RESIZE,
    CRSR_ALIAS,
    CRSR_HAND_WITH_PEN,

    CRSR_END_OF_CURSORS
};


struct cursorStruct {
    const gchar* cssName;
    const gchar* cssBackupName;
};


//  our enum mapped to css name and a place to store the cursor pointer.
// Note: including enum as error check (for now?)
cursorStruct cssCursors[CRSR_END_OF_CURSORS];


XournalppCursor::XournalppCursor(Control* control): control(control) {
    handSettings.load(xoj::handcursor::HandCursorSettings::defaultFile());

    // clang-format off
	// NOTE: Go ahead and use a fancy css cursor... but specify a common backup cursor.
	cssCursors[CRSR_nullptr                ] = 	{"",""};
	cssCursors[CRSR_BUSY                ] = 	{"wait", 		""					};
	cssCursors[CRSR_MOVE                ] = 	{"all-scroll", 	""					};
	cssCursors[CRSR_MOVING              ] = 	{"grabbing", 	""					};
	cssCursors[CRSR_GRAB                ] = 	{"grab", 		""					};
	cssCursors[CRSR_GRABBING            ] = 	{"grabbing", 	""					};
	cssCursors[CRSR_TOP_LEFT_CORNER     ] = 	{"nw-resize", 	""					};
	cssCursors[CRSR_TOP_RIGHT_CORNER    ] = 	{"ne-resize", 	""					};
	cssCursors[CRSR_BOTTOM_LEFT_CORNER  ] = 	{"sw-resize", 	""					};
	cssCursors[CRSR_BOTTOM_RIGHT_CORNER ] = 	{"se-resize", 	""					};
	cssCursors[CRSR_SB_H_DOUBLE_ARROW   ] = 	{"ew-resize", 	""					};
	cssCursors[CRSR_EXCHANGE            ] = 	{"exchange", 	"arrow"				};
	cssCursors[CRSR_PIRATE              ] = 	{"pirate", 		"arrow" 			};
	cssCursors[CRSR_SB_V_DOUBLE_ARROW   ] = 	{"ns-resize", 	""					};
	cssCursors[CRSR_ARROW               ] = 	{"default", 	""					};
	cssCursors[CRSR_BLANK_CURSOR        ] = 	{"none", 		""					};
	cssCursors[CRSR_XTERM               ] = 	{"text", 		""					};
	cssCursors[CRSR_DEFAULT             ] = 	{"default", 	""					};
	cssCursors[CRSR_HAND2               ] = 	{"hand2", 		""					};
	cssCursors[CRSR_TCROSS              ] = 	{"crosshair", 	""					};
	cssCursors[CRSR_PENORHIGHLIGHTER    ] = 	{"",""};			// custom cursors - enum used only for check
	cssCursors[CRSR_ERASER              ] = 	{"",""};			// "
	cssCursors[CRSR_DRAWDIRNONE         ] = 	{"",""};			// "
	cssCursors[CRSR_DRAWDIRSHIFT        ] = 	{"",""};			// "
	cssCursors[CRSR_DRAWDIRCTRL         ] = 	{"",""};			// "
	cssCursors[CRSR_DRAWDIRSHIFTCTRL    ] = 	{"",""};			// "
    cssCursors[CRSR_RESIZE              ] =     {"",""};            // "
    cssCursors[CRSR_ALIAS               ] =     {"alias", ""};
    cssCursors[CRSR_HAND_WITH_PEN       ] =     {"",""};            // custom cursor
};
// clang-format on

constexpr auto RESIZE_CURSOR_SIZE = 16;
constexpr auto DELTA_ANGLE_ARROW_HEAD = M_PI / 6.0;
constexpr auto LENGTH_ARROW_HEAD = 0.7;
constexpr auto RESIZE_CURSOR_HASH_PRECISION = 1000;


XournalppCursor::~XournalppCursor() = default;


void XournalppCursor::setInputDeviceClass(InputDeviceClass device) { this->inputDevice = device; }


// pen or hi-light cursor will be a DrawDir cursor instead
void XournalppCursor::activateDrawDirCursor(bool enable, bool shift, bool ctrl) {
    this->drawDirActive = enable;
    this->drawDirShift = shift;
    this->drawDirCtrl = ctrl;
}


void XournalppCursor::setMouseDown(bool mouseDown) {
    if (this->mouseDown == mouseDown) {
        return;
    }

    this->mouseDown = mouseDown;
    ToolHandler* handler = control->getToolHandler();
    ToolType type = handler->getToolType();

    // Not always an update is needed
    const auto stylusCursor = control->getSettings()->getStylusCursorType();
    const bool handMode = (stylusCursor == STYLUS_CURSOR_HAND || stylusCursor == STYLUS_CURSOR_HAND_LEFT) &&
                          handSettings.onlyWhileWriting;
    if (type == TOOL_HAND || type == TOOL_VERTICAL_SPACE || type == TOOL_ERASER ||
        (handMode && (type == TOOL_PEN || type == TOOL_HIGHLIGHTER || type == TOOL_LASER_POINTER_PEN ||
                      type == TOOL_LASER_POINTER_HIGHLIGHTER))) {
        updateCursor();
    }
}


void XournalppCursor::setMouseSelectionType(CursorSelectionType selectionType) {
    if (this->selectionType == selectionType) {
        return;
    }
    this->selectionType = selectionType;
    updateCursor();
}

void XournalppCursor::setRotationAngle(double angle) { this->angle = angle; }
void XournalppCursor::setMirror(bool mirror) { this->mirror = mirror; }

/*This handles setting the busy cursor for the main window and calls
 * updateCursor to set the busy cursor for the XournalWidget region.
 */
void XournalppCursor::setCursorBusy(bool busy) {
    MainWindow* win = control->getWindow();
    if (!win) {
        return;
    }

    if (this->busy == busy) {
        return;
    }

    this->busy = busy;

    if (busy) {
        GdkWindow* window = gtk_widget_get_window(win->getWindow());
        xoj::util::GObjectSPtr<GdkCursor> cursor(
                gdk_cursor_new_from_name(gdk_window_get_display(window), cssCursors[CRSR_BUSY].cssName),
                xoj::util::adopt);
        gdk_window_set_cursor(window, cursor.get());
    } else {
        if (gtk_widget_get_window(win->getWindow())) {
            gdk_window_set_cursor(gtk_widget_get_window(win->getWindow()), nullptr);
        }
    }

    updateCursor();
}


void XournalppCursor::setInsidePage(bool insidePage) {
    if (this->insidePage == insidePage) {
        return;
    }

    this->insidePage = insidePage;

    updateCursor();
}

void XournalppCursor::setIsLinkHighlighted(bool highlighted) {
    if (this->linkHighlighted == highlighted) {
        return;
    }
    this->linkHighlighted = highlighted;

    updateCursor();
}

void XournalppCursor::setInvisible(bool invisible) {
    if (this->invisible == invisible) {
        return;
    }

    this->invisible = invisible;

    updateCursor();
}


void XournalppCursor::updateCursor() {
    MainWindow* win = control->getWindow();
    if (!win) {
        return;
    }

    XournalView* xournal = win->getXournal();
    if (!xournal) {
        return;
    }

    GdkCursor* cursor = nullptr;


    if (this->busy) {
        setCursor(CRSR_BUSY);
    } else {
        ToolHandler* handler = control->getToolHandler();
        ToolType type = handler->getToolType();


        if (type == TOOL_HAND) {
            if (this->mouseDown) {
                setCursor(CRSR_GRABBING);
            } else {
                setCursor(CRSR_GRAB);
            }
        } else if (this->selectionType) {
            switch (this->selectionType) {
                case CURSOR_SELECTION_MOVE:
                    if (this->mouseDown) {
                        setCursor(CRSR_MOVING);
                    } else {
                        setCursor(CRSR_MOVE);
                    }
                    break;
                case CURSOR_SELECTION_TOP_LEFT:
                    [[fallthrough]];
                case CURSOR_SELECTION_BOTTOM_RIGHT:
                    cursor = getResizeCursor(45);
                    break;
                case CURSOR_SELECTION_TOP_RIGHT:
                    [[fallthrough]];
                case CURSOR_SELECTION_BOTTOM_LEFT:
                    cursor = getResizeCursor(135);
                    break;
                case CURSOR_SELECTION_LEFT:
                    [[fallthrough]];
                case CURSOR_SELECTION_RIGHT:
                    cursor = getResizeCursor(180);
                    break;
                case CURSOR_SELECTION_TOP:
                    [[fallthrough]];
                case CURSOR_SELECTION_BOTTOM:
                    cursor = getResizeCursor(90);
                    break;
                case CURSOR_SELECTION_ROTATE:
                    setCursor(CRSR_EXCHANGE);
                    break;
                case CURSOR_SELECTION_DELETE:
                    setCursor(CRSR_PIRATE);
                    break;
                default:
                    break;
            }
        } else if (!this->insidePage) {
            setCursor(CRSR_DEFAULT);
        } else if (type == TOOL_PEN || type == TOOL_HIGHLIGHTER || type == TOOL_LASER_POINTER_PEN ||
                   type == TOOL_LASER_POINTER_HIGHLIGHTER) {
            const bool isPen = type == TOOL_PEN || type == TOOL_LASER_POINTER_PEN;
            const auto kind = isPen ? xoj::handcursor::HandKind::PEN : xoj::handcursor::HandKind::HIGHLIGHTER;
            if (isHandShown(kind)) {
                cursor = getHandCursor(kind);
            } else if (this->inputDevice == INPUT_DEVICE_MOUSE && !this->mouseDown) {
                // mouse and not pressed
                setCursor(CRSR_ARROW);
            } else {
                if (type == TOOL_PEN || type == TOOL_LASER_POINTER_PEN) {
                    cursor = getPenCursor();
                } else  // must be:  if (type == TOOL_HIGHLIGHTER || type == TOOL_LASER_POINTER_HIGHLIGHTER)
                {
                    cursor = getHighlighterCursor();
                }
            }
        } else if (type == TOOL_ERASER) {
            EraserVisibility visibility = control->getSettings()->getEraserVisibility();
            if ((this->inputDevice == INPUT_DEVICE_PEN || this->inputDevice == INPUT_DEVICE_ERASER) &&
                (visibility == ERASER_VISIBILITY_NEVER || (visibility == ERASER_VISIBILITY_HOVER && this->mouseDown) ||
                 (visibility == ERASER_VISIBILITY_TOUCH && !this->mouseDown))) {
                setCursor(CRSR_BLANK_CURSOR);
            } else if (isHandShown(xoj::handcursor::HandKind::ERASER)) {
                cursor = getHandCursor(xoj::handcursor::HandKind::ERASER);
            } else {
                cursor = getEraserCursor();
            }
        } else if (type == TOOL_TEXT) {
            if (this->invisible) {
                setCursor(CRSR_BLANK_CURSOR);
            } else {
                setCursor(CRSR_XTERM);
            }
        } else if (type == TOOL_LINK) {
            if (this->linkHighlighted) {
                setCursor(CRSR_ALIAS);
            } else {
                setCursor(CRSR_HAND2);
            }
        } else if (type == TOOL_LATEX) {
            setCursor(CRSR_XTERM);
        } else if (type == TOOL_IMAGE) {
            setCursor(CRSR_TCROSS);
        } else if (type == TOOL_FLOATING_TOOLBOX) {
            setCursor(CRSR_DEFAULT);
        } else if (type == TOOL_VERTICAL_SPACE) {
            setCursor(CRSR_SB_V_DOUBLE_ARROW);
        } else if (type == TOOL_SELECT_OBJECT) {
            setCursor(CRSR_DEFAULT);
        } else if (type == TOOL_PLAY_OBJECT) {
            setCursor(CRSR_HAND2);
        } else if (type == TOOL_SELECT_PDF_TEXT_LINEAR) {
            setCursor(CRSR_XTERM);
        } else  // other selections are handled before anyway, because you can move a selection with every tool
        {
            setCursor(CRSR_TCROSS);
        }
    }

    GdkWindow* window = gtk_widget_get_window(xournal->getWidget());
    if (window) {
        if (cursor != nullptr) {
            gdk_window_set_cursor(window, cursor);
        }
        gtk_widget_set_sensitive(xournal->getWidget(), !this->busy);
    }
    // Performance removal!
    // If this line is ever required, make sure this function is never called, when the cursor is not set.
    // gdk_display_sync(gdk_display_get_default());

    if (cursor != nullptr) {
        g_object_unref(cursor);
    }
}

auto XournalppCursor::getResizeCursor(double deltaAngle) -> GdkCursor* {
    if (this->mirror) {
        deltaAngle = -deltaAngle;
    }
    gulong flavour = static_cast<gulong>(RESIZE_CURSOR_HASH_PRECISION * fmod(angle + deltaAngle, 180.0));
    if (CRSR_RESIZE == this->currentCursor && flavour == this->currentCursorFlavour) {
        return nullptr;
    }
    this->currentCursor = CRSR_RESIZE;
    this->currentCursorFlavour = flavour;

    double a = (this->angle + deltaAngle) * M_PI / 180;
    cairo_surface_t* crCursor = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, RESIZE_CURSOR_SIZE, RESIZE_CURSOR_SIZE);
    cairo_t* cr = cairo_create(crCursor);
    cairo_set_source_rgba(cr, 0.1, 0.1, 0.1, 1);
    cairo_translate(cr, RESIZE_CURSOR_SIZE / 2, RESIZE_CURSOR_SIZE / 2);
    cairo_scale(cr, RESIZE_CURSOR_SIZE / 2, RESIZE_CURSOR_SIZE / 2);
    cairo_set_line_width(cr, 0.2);
    // draw double headed arrow rotated accordingly
    cairo_move_to(cr, cos(a), sin(a));
    cairo_line_to(cr, -cos(a), -sin(a));
    cairo_stroke(cr);
    // head and tail
    for (auto s: {-1, 1}) {
        cairo_move_to(cr, s * cos(a), s * sin(a));
        cairo_rel_line_to(cr, s * cos(a + M_PI + DELTA_ANGLE_ARROW_HEAD) * LENGTH_ARROW_HEAD,
                          s * sin(a + M_PI + DELTA_ANGLE_ARROW_HEAD) * LENGTH_ARROW_HEAD);
        cairo_move_to(cr, s * cos(a), s * sin(a));
        cairo_rel_line_to(cr, s * cos(a + M_PI - DELTA_ANGLE_ARROW_HEAD) * LENGTH_ARROW_HEAD,
                          s * sin(a + M_PI - DELTA_ANGLE_ARROW_HEAD) * LENGTH_ARROW_HEAD);
        cairo_stroke(cr);
    }

    cairo_destroy(cr);
    GdkPixbuf* pixbuf = gdk_pixbuf_get_from_surface(crCursor, 0, 0, RESIZE_CURSOR_SIZE, RESIZE_CURSOR_SIZE);
    cairo_surface_destroy(crCursor);
    GdkCursor* cursor =
            gdk_cursor_new_from_pixbuf(gtk_widget_get_display(control->getWindow()->getXournal()->getWidget()), pixbuf,
                                       RESIZE_CURSOR_SIZE / 2, RESIZE_CURSOR_SIZE / 2);
    g_object_unref(pixbuf);
    return cursor;
}

auto XournalppCursor::getEraserCursor() -> GdkCursor* {

    // Eraser's size follow a quadratic increment, so the cursor will do the same
    double cursorSize = control->getToolHandler()->getThickness() * 2.0 * control->getZoomControl()->getZoom();
    gulong flavour = static_cast<gulong>(64 * cursorSize);

    if (CRSR_ERASER == this->currentCursor && flavour == this->currentCursorFlavour) {
        return nullptr;  // cursor already set
    }
    this->currentCursor = CRSR_ERASER;
    this->currentCursorFlavour = flavour;

    cairo_surface_t* surface =
            cairo_image_surface_create(CAIRO_FORMAT_ARGB32, ceil_cast<int>(cursorSize), ceil_cast<int>(cursorSize));
    cairo_t* cr = cairo_create(surface);
    cairo_rectangle(cr, 0, 0, cursorSize, cursorSize);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_fill(cr);
    cairo_rectangle(cr, 0, 0, cursorSize, cursorSize);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_stroke(cr);
    cairo_destroy(cr);
    GdkCursor* cursor =
            gdk_cursor_new_from_surface(gdk_display_get_default(), surface, cursorSize / 2.0, cursorSize / 2.0);
    cairo_surface_destroy(surface);
    return cursor;
}


auto XournalppCursor::getHighlighterCursor() -> GdkCursor* {
    if (this->drawDirActive) {
        return createCustomDrawDirCursor(48, this->drawDirShift, this->drawDirCtrl);
    }

    return createHighlighterOrPenCursor(120 / 255.0);
}


auto XournalppCursor::getPenCursor() -> GdkCursor* {
    if ((control->getSettings()->getStylusCursorType() == STYLUS_CURSOR_NONE) &&
        !control->getSettings()->isHighlightPosition()) {
        setCursor(CRSR_BLANK_CURSOR);
        return nullptr;
    }
    if (control->getSettings()->getStylusCursorType() == STYLUS_CURSOR_ARROW) {
        setCursor(CRSR_ARROW);
        return nullptr;
    }
    if ((control->getSettings()->getStylusCursorType() != STYLUS_CURSOR_NONE) && this->drawDirActive) {
        return createCustomDrawDirCursor(48, this->drawDirShift, this->drawDirCtrl);
    }

    return createHighlighterOrPenCursor(1.0);
}

namespace {
/// Rounded segment from (x1, y1) to (x2, y2), of radius r
void addCapsule(cairo_t* cr, double x1, double y1, double x2, double y2, double r) {
    const double a = std::atan2(y2 - y1, x2 - x1);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x2, y2, r, a - M_PI / 2, a + M_PI / 2);
    cairo_arc(cr, x1, y1, r, a + M_PI / 2, a + 3 * M_PI / 2);
    cairo_close_path(cr);
}

void fillAndOutline(cairo_t* cr, double r, double g, double b, double lineWidth) {
    cairo_set_source_rgb(cr, r, g, b);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.30, 0.20, 0.15);
    cairo_set_line_width(cr, lineWidth);
    cairo_stroke(cr);
}

/**
 * Draw a right hand holding a pen, in a 128x128 box. The pen tip is at (HAND_TIP, 128 - HAND_TIP).
 * Original drawing made for Xournal++.
 */
constexpr double HAND_BOX = 128;
constexpr double HAND_TIP = 4;

void drawHandWithPen(cairo_t* cr, double tipR, double tipG, double tipB) {
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    const double ang = -44.0 * M_PI / 180.0;  // direction of the pen, from the tip
    const double ux = std::cos(ang), uy = std::sin(ang);
    const double px = -uy, py = ux;
    const double tx = HAND_TIP, ty = HAND_BOX - HAND_TIP;
    // Point at distance d along the pen and offset o across it
    auto X = [&](double d, double o) { return tx + ux * d + px * o; };
    auto Y = [&](double d, double o) { return ty + uy * d + py * o; };

    const double skin[3] = {0.98, 0.80, 0.66};
    const double skinShadow[3] = {0.90, 0.68, 0.54};

    // Sleeve
    cairo_save(cr);
    cairo_translate(cr, X(116, 16), Y(116, 16));
    cairo_rotate(cr, ang - 10.0 * M_PI / 180.0);
    cairo_rectangle(cr, -4, -19, 20, 38);
    cairo_restore(cr);
    fillAndOutline(cr, 0.20, 0.42, 0.75, 2.0);

    // Back of the hand
    cairo_save(cr);
    cairo_translate(cr, X(86, 13), Y(86, 13));
    cairo_rotate(cr, ang - 8.0 * M_PI / 180.0);
    cairo_scale(cr, 31, 23);
    cairo_arc(cr, 0, 0, 1, 0, 2 * M_PI);
    cairo_restore(cr);
    fillAndOutline(cr, skin[0], skin[1], skin[2], 2.0);

    // Pen body, grip and cone
    auto quad = [&](double d1, double d2, double half) {
        cairo_move_to(cr, X(d1, -half), Y(d1, -half));
        cairo_line_to(cr, X(d2, -half), Y(d2, -half));
        cairo_line_to(cr, X(d2, half), Y(d2, half));
        cairo_line_to(cr, X(d1, half), Y(d1, half));
        cairo_close_path(cr);
    };
    quad(20, 104, 5);
    fillAndOutline(cr, 0.12, 0.25, 0.55, 1.6);
    quad(20, 34, 5);
    fillAndOutline(cr, 0.75, 0.78, 0.82, 1.6);
    cairo_move_to(cr, X(0, 0), Y(0, 0));
    cairo_line_to(cr, X(20, -5), Y(20, -5));
    cairo_line_to(cr, X(20, 5), Y(20, 5));
    cairo_close_path(cr);
    fillAndOutline(cr, 0.93, 0.86, 0.72, 1.6);
    // Tip in the color of the tool
    cairo_move_to(cr, X(0, 0), Y(0, 0));
    cairo_line_to(cr, X(7, -1.9), Y(7, -1.9));
    cairo_line_to(cr, X(7, 1.9), Y(7, 1.9));
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, tipR, tipG, tipB);
    cairo_fill(cr);

    // Fingers: middle finger below the pen, thumb above, index finger on top of the pen
    addCapsule(cr, X(72, 20), Y(72, 20), X(42, 9), Y(42, 9), 7.0);
    fillAndOutline(cr, skinShadow[0], skinShadow[1], skinShadow[2], 1.8);
    addCapsule(cr, X(70, -10), Y(70, -10), X(46, -8), Y(46, -8), 6.5);
    fillAndOutline(cr, skin[0], skin[1], skin[2], 1.8);
    addCapsule(cr, X(80, 0), Y(80, 0), X(38, 0), Y(38, 0), 7.5);
    fillAndOutline(cr, skin[0], skin[1], skin[2], 1.8);

    // Nail
    cairo_save(cr);
    cairo_translate(cr, X(43, 0), Y(43, 0));
    cairo_rotate(cr, ang);
    cairo_scale(cr, 4.0, 3.2);
    cairo_arc(cr, 0, 0, 1, 0, 2 * M_PI);
    cairo_restore(cr);
    fillAndOutline(cr, 1.0, 0.92, 0.88, 1.0);
}
}  // namespace

auto XournalppCursor::getDefaultHandFile(xoj::handcursor::HandKind kind) const -> fs::path {
    if (auto* glade = control->getGladeSearchPath()) {
        return glade->getFirstSearchPath() / ".." / "resources" / "cursors" /
               xoj::handcursor::defaultHandFileName(kind);
    }
    return {};
}

void XournalppCursor::setHandCursorSettings(xoj::handcursor::HandCursorSettings settings) {
    handSettings = std::move(settings);
    handSettings.save(xoj::handcursor::HandCursorSettings::defaultFile());
    for (auto& img: handImages) {
        img.reset();
    }
    handImageFailed.fill(false);
    handVersion++;
    updateCursor();
}

auto XournalppCursor::isHandShown(xoj::handcursor::HandKind kind) const -> bool {
    using xoj::handcursor::HandKind;
    const auto type = control->getSettings()->getStylusCursorType();
    if (type != STYLUS_CURSOR_HAND && type != STYLUS_CURSOR_HAND_LEFT) {
        return false;
    }
    if ((kind == HandKind::HIGHLIGHTER && !handSettings.handForHighlighter) ||
        (kind == HandKind::ERASER && !handSettings.handForEraser)) {
        return false;
    }
    // By default, the hand appears while writing only; otherwise the usual cursor of Xournal++ is kept
    return !handSettings.onlyWhileWriting || this->mouseDown;
}

auto XournalppCursor::ensureHandImage(xoj::handcursor::HandKind kind) -> const xoj::handcursor::HandImage* {
    const auto idx = static_cast<size_t>(kind);
    if (handImages[idx] || handImageFailed[idx]) {
        return handImages[idx].get();
    }
    std::string error;
    // The user's own hand replaces the hand holding a pen
    const bool custom = kind == xoj::handcursor::HandKind::PEN && !handSettings.file.empty();
    const fs::path file = custom ? handSettings.file : getDefaultHandFile(kind);
    handImages[idx] = xoj::handcursor::HandImage::load(file, error);
    if (!handImages[idx] && custom) {
        g_warning("Hand cursor: could not load %s (%s), using the default hand", char_cast(file.u8string().c_str()),
                  error.c_str());
        handImages[idx] = xoj::handcursor::HandImage::load(getDefaultHandFile(kind), error);
    }
    if (!handImages[idx]) {
        g_warning("Hand cursor: could not load the hand image (%s), using the built-in drawing", error.c_str());
        handImageFailed[idx] = true;
    }
    return handImages[idx].get();
}

auto XournalppCursor::getHandCursor(xoj::handcursor::HandKind kind) -> GdkCursor* {
    using xoj::handcursor::HandKind;
    Settings* settings = control->getSettings();
    const bool leftHand = settings->getStylusCursorType() == STYLUS_CURSOR_HAND_LEFT;

    auto irgb = control->getToolHandler()->getColor();
    if (const auto& params = settings->getRecolorParameters(); params.recolorizeMainView) {
        irgb = params.recolor.convertColor(irgb);
    }
    const bool highlight = settings->isHighlightPosition();
    // Size of the area erased, as shown by the usual eraser cursor
    const double eraserSize = kind == HandKind::ERASER ?
                                      control->getToolHandler()->getThickness() * 2.0 *
                                              control->getZoomControl()->getZoom() :
                                      0.0;

    // Everything that changes the picture goes into the flavour (gulong may be 32 bits wide: use a hash)
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&h](uint64_t v) { h = (h ^ v) * 1099511628211ULL; };
    mix(static_cast<uint32_t>(irgb));
    mix(static_cast<uint64_t>(kind));
    mix(leftHand);
    mix(handVersion);
    mix(highlight);
    mix(static_cast<uint64_t>(eraserSize * 16));
    if (highlight) {
        mix(static_cast<uint32_t>(settings->getCursorHighlightColor()));
        mix(static_cast<uint32_t>(settings->getCursorHighlightBorderColor()));
        mix(static_cast<uint64_t>(settings->getCursorHighlightRadius() * 16));
        mix(static_cast<uint64_t>(settings->getCursorHighlightBorderWidth() * 16));
    }
    const gulong flavour = static_cast<gulong>(h ^ (h >> 32U));
    if (CRSR_HAND_WITH_PEN == this->currentCursor && flavour == this->currentCursorFlavour) {
        return nullptr;  // cursor already set
    }
    this->currentCursor = CRSR_HAND_WITH_PEN;
    this->currentCursorFlavour = flavour;

    const auto* image = ensureHandImage(kind);
    if (!image) {
        return createBuiltinHandCursor(leftHand, irgb);
    }
    // The eraser has no color: its hand keeps the colors of the drawing
    const bool colorBody = kind != HandKind::ERASER && handSettings.colorBody;
    auto hand = image->render(handSettings.size, irgb, colorBody,
                              kind == HandKind::PEN ? handSettings.tip : std::nullopt, leftHand);

    // Extras around the tip: circle of "highlight cursor position" (behind the hand), area of the eraser (above)
    const double radius = highlight ? settings->getCursorHighlightRadius() : 0.0;
    const double extent = std::max(radius + settings->getCursorHighlightBorderWidth(), eraserSize / 2) + 1;
    const double left = std::min(0.0, hand.tipX - extent);
    const double top = std::min(0.0, hand.tipY - extent);
    const double right = std::max(static_cast<double>(hand.width), hand.tipX + extent);
    const double bottom = std::max(static_cast<double>(hand.height), hand.tipY + extent);
    // GTK 3 on Windows turns a cursor into a square bitmap, centering the picture but not moving the hotspot: the
    // tip would be off by (width - height) / 2. Making the cursor square ourselves avoids this on every platform.
    const int side = static_cast<int>(std::ceil(std::max(right - left, bottom - top)));
    const int width = side;
    const int height = side;
    const double tipX = hand.tipX - left;
    const double tipY = hand.tipY - top;

    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    if (highlight && radius > 0) {
        const auto fill = Util::argb_to_GdkRGBA(settings->getCursorHighlightColor());
        const auto border = Util::argb_to_GdkRGBA(settings->getCursorHighlightBorderColor());
        cairo_arc(cr, tipX, tipY, radius, 0, 2 * M_PI);
        gdk_cairo_set_source_rgba(cr, &fill);
        cairo_fill_preserve(cr);
        cairo_set_line_width(cr, settings->getCursorHighlightBorderWidth());
        gdk_cairo_set_source_rgba(cr, &border);
        cairo_stroke(cr);
    }
    cairo_set_source_surface(cr, hand.surface.get(), -left, -top);
    cairo_paint(cr);
    if (eraserSize > 0) {
        cairo_rectangle(cr, tipX - eraserSize / 2, tipY - eraserSize / 2, eraserSize, eraserSize);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.5);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0, 0, 0);
        cairo_set_line_width(cr, 1);
        cairo_stroke(cr);
    }
    cairo_destroy(cr);

    // The hotspot is the tip, so that the ink starts (or the eraser works) exactly under it
    GdkCursor* cursor = gdk_cursor_new_from_surface(gdk_display_get_default(), surface, tipX, tipY);
    cairo_surface_destroy(surface);
    return cursor;
}

GdkCursor* XournalppCursor::createBuiltinHandCursor(bool leftHand, Color irgb) {
    constexpr int SIZE = 96;  // pixels
    constexpr double SCALE = SIZE / HAND_BOX;
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, SIZE, SIZE);
    cairo_t* cr = cairo_create(surface);
    if (leftHand) {
        // Mirror image: the tip is at the bottom right
        cairo_translate(cr, SIZE, 0);
        cairo_scale(cr, -1, 1);
    }
    cairo_scale(cr, SCALE, SCALE);
    const auto drgb = Util::rgb_to_GdkRGBA(irgb);
    drawHandWithPen(cr, drgb.red, drgb.green, drgb.blue);
    cairo_destroy(cr);

    const double tipX = leftHand ? SIZE - HAND_TIP * SCALE : HAND_TIP * SCALE;
    const double tipY = SIZE - HAND_TIP * SCALE;
    GdkCursor* cursor = gdk_cursor_new_from_surface(gdk_display_get_default(), surface, tipX, tipY);
    cairo_surface_destroy(surface);
    return cursor;
}

auto XournalppCursor::createHighlighterOrPenCursor(double alpha) -> GdkCursor* {
    auto irgb = control->getToolHandler()->getColor();
    if (const auto& params = control->getSettings()->getRecolorParameters(); params.recolorizeMainView) {
        irgb = params.recolor.convertColor(irgb);
    }
    auto drgb = Util::rgb_to_GdkRGBA(irgb);
    auto cursorType = control->getSettings()->getStylusCursorType();
    auto cursor = (cursorType == STYLUS_CURSOR_NONE) ? CRSR_BLANK_CURSOR : CRSR_PENORHIGHLIGHTER;
    bool bright = control->getSettings()->isHighlightPosition();
    double cursorSize = std::min(90., control->getToolHandler()->getThickness() * control->getZoomControl()->getZoom());
    int height = ceil_cast<int>(cursorSize);
    int width = height;

    // create a hash of variables so we notice if one changes despite being the same cursor type:
    gulong flavour = (cursorType == STYLUS_CURSOR_DOT ? 1U : 0U) | (cursorType == STYLUS_CURSOR_BIG ? 2U : 0U) |
                     (bright ? 4U : 0U) | static_cast<gulong>(64 * alpha) << 3U |
                     static_cast<gulong>(cursorSize) << 10U | static_cast<gulong>(uint32_t(irgb)) << 15U;

    if ((cursor == this->currentCursor) && (flavour == this->currentCursorFlavour)) {
        return nullptr;
    }
    this->currentCursor = cursor;
    this->currentCursorFlavour = flavour;

    if ((cursorType == STYLUS_CURSOR_BIG) || bright) {
        height = width = 90;
    }

    // We change the drawing method, now the center with the colored dot of the pen
    // is at the center of the cairo surface, and when we load the cursor, we load it
    // with the relative offset
    int centerX = width / 2;
    int centerY = height / 2;
    cairo_surface_t* crCursor = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(crCursor);

    if (cursorType == STYLUS_CURSOR_BIG) {
        // When using highlighter, paint the icon with the current color
        if (alpha != 1.0) {
            gdk_cairo_set_source_rgba(cr, &drgb);
        } else {
            cairo_set_source_rgb(cr, 1, 1, 1);
        }
        cairo_set_line_width(cr, 1.2);

        // Starting point
        cairo_move_to(cr, centerX + 2, centerY);
        // Pencil cursor
        cairo_line_to(cr, centerX + 2, centerY - 4);
        cairo_line_to(cr, centerX + 15, centerY - 17.5);
        cairo_line_to(cr, centerX + 19, centerY - 14);
        cairo_line_to(cr, centerX + 6, centerY);

        cairo_close_path(cr);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0, 0, 0);
        cairo_stroke(cr);

        cairo_fill_preserve(cr);
    }

    if (bright) {
        // Highlight cursor with a circle
        auto&& color = Util::argb_to_GdkRGBA(control->getSettings()->getCursorHighlightColor());
        gdk_cairo_set_source_rgba(cr, &color);
        cairo_arc(cr, centerX, centerY, control->getSettings()->getCursorHighlightRadius(), 0, 2 * M_PI);
        cairo_fill_preserve(cr);
        auto&& borderColor = Util::argb_to_GdkRGBA(control->getSettings()->getCursorHighlightBorderColor());
        gdk_cairo_set_source_rgba(cr, &borderColor);
        cairo_set_line_width(cr, control->getSettings()->getCursorHighlightBorderWidth());
        cairo_stroke(cr);
    }

    if (cursorType != STYLUS_CURSOR_NONE) {
        auto drgbCopy = drgb;
        drgbCopy.alpha = alpha;
        gdk_cairo_set_source_rgba(cr, &drgbCopy);
        cairo_arc(cr, centerX, centerY, cursorSize / 2., 0, 2. * M_PI);
        cairo_fill(cr);
    }

    cairo_destroy(cr);
    GdkPixbuf* pixbuf = gdk_pixbuf_get_from_surface(crCursor, 0, 0, width, height);
    cairo_surface_destroy(crCursor);
    GdkCursor* gdkCursor = gdk_cursor_new_from_pixbuf(
            gtk_widget_get_display(control->getWindow()->getXournal()->getWidget()), pixbuf, centerX, centerY);
    g_object_unref(pixbuf);
    return gdkCursor;
}


void XournalppCursor::setCursor(guint cursorID) {
    if (cursorID == this->currentCursor) {
        return;
    }

    MainWindow* win = control->getWindow();
    if (!win) {
        return;
    }

    XournalView* xournal = win->getXournal();
    if (!xournal) {
        return;
    }

    GdkWindow* window = gtk_widget_get_window(xournal->getWidget());
    if (!window) {
        return;
    }

    GdkCursor* cursor = gdk_cursor_new_from_name(gdk_window_get_display(window), cssCursors[cursorID].cssName);
    if (cursor == nullptr)  // failed to get a cursor, try backup cursor.
    {
        if (cursorID != CRSR_nullptr) {
            cursor = gdk_cursor_new_from_name(gdk_window_get_display(window), cssCursors[cursorID].cssBackupName);

            // Null cursor is ok but not wanted ... warn user
            if (cursor == nullptr) {
                if (CRSR_nullptr == this->currentCursor) {
                    return;  // We've already been here
                }
                g_warning("CSS Cursor and backup not valid '%s', '%s'", cssCursors[cursorID].cssName,
                          cssCursors[cursorID].cssBackupName);
            }
        }
        cursorID = cursor == nullptr ? CRSR_nullptr : cursorID;
    }

    this->currentCursor = cursorID;
    gdk_window_set_cursor(gtk_widget_get_window(xournal->getWidget()), cursor);
    gdk_window_set_cursor(window, cursor);
    if (cursor) {
        g_object_unref(cursor);
    }
}


auto XournalppCursor::createCustomDrawDirCursor(int size, bool shift, bool ctrl) -> GdkCursor* {
    bool big = control->getSettings()->getStylusCursorType() == STYLUS_CURSOR_BIG;
    bool bright = control->getSettings()->isHighlightPosition();

    guint newCursorID = CRSR_DRAWDIRNONE + (shift ? 1 : 0) + (ctrl ? 2 : 0);
    gulong flavour =
            (big ? 1 : 0) | (bright ? 2 : 0) | static_cast<gulong>(size) << 2;  // hash of variables for comparison only

    if (newCursorID == this->currentCursor && flavour == this->currentCursorFlavour) {
        return nullptr;
    }
    this->currentCursor = newCursorID;
    this->currentCursorFlavour = flavour;

    int height = size;
    int width = size;
    int fontSize = 8;
    if (big || bright) {
        height = width = 60;
        fontSize = 12;
    }
    int centerX = width - width / 4;
    int centerY = height - height / 4;


    cairo_surface_t* crCursor = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(crCursor);
    cairo_set_line_width(cr, 1.2);

    // Starting point
    cairo_move_to(cr, centerX, height / 2);
    cairo_line_to(cr, centerX, height);
    cairo_stroke(cr);

    cairo_move_to(cr, width / 2, centerY);
    cairo_line_to(cr, width, centerY);
    cairo_stroke(cr);

    if (ctrl) {
        cairo_text_extents_t extents;
        const char* utf8 = "CONTROL";
        double x = NAN, y = NAN;
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, fontSize);
        cairo_text_extents(cr, utf8, &extents);
        x = 0;
        y = extents.height;
        cairo_move_to(cr, x, y);
        cairo_show_text(cr, utf8);
    }

    if (shift) {
        cairo_text_extents_t extents;
        const char* utf8 = "SHIFT";
        double x = NAN, y = NAN;
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, fontSize);
        cairo_text_extents(cr, utf8, &extents);
        x = 0;
        y = extents.height * 2.5;
        cairo_move_to(cr, x, y);
        cairo_show_text(cr, utf8);
    }

    cairo_destroy(cr);
    GdkPixbuf* pixbuf = gdk_pixbuf_get_from_surface(crCursor, 0, 0, width, height);
    cairo_surface_destroy(crCursor);
    GdkCursor* cursor = gdk_cursor_new_from_pixbuf(
            gtk_widget_get_display(control->getWindow()->getXournal()->getWidget()), pixbuf, centerX, centerY);
    g_object_unref(pixbuf);

    return cursor;
}
