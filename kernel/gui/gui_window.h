/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_WINDOW_H_
#define _GUI_WINDOW_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_mdi.h"
#include "gui_region.h"
#include "gui_rgn.h"
#include "gui_scrollbar.h"
#include "gui_text_store.h"
#include "object_pool.h"
#include "user32_abi.h"

/*
 * Windows, top-level and child. An HWND is global: any process may name any window, and
 * each operation decides what a foreign one may do (documents/02 §6.1,
 * Q08SCOPE). It is never a pointer:
 *
 *   bits 31..16  the slot's generation
 *   bits 15..0   0x280 + 4 * slot + 2, past slot 199 4 * 21 higher
 *
 * so it is never a multiple of 4 as every KERNEL32 handle is, never a small
 * number a message argument could hold, as Windows 95's own are not (Q07HANDL
 * saw 0x288), and a destroyed window's HWND names nothing again until its slot
 * has been reused 65536 times (ADR-073). The step past slot 199 leaves the 21
 * values from 0x5A2 to 0x5F2 to the part region a WM_NCPAINT names and to the
 * stock objects, which have Windows 95's own values (ADR-214).
 */
#define GUI_WINDOW_CAPACITY 256U
/* The first slot past the stock objects' values, and how far it steps over them. */
#define GUI_WINDOW_SECOND_BAND 200U
#define GUI_WINDOW_BAND_GAP 21U
/*
 * The system's menu window keeps the slot it had in a table of 64, so the
 * HWND traces name it by, 0x37E, stays (ADR-210).
 */
#define GUI_WINDOW_MENU_SLOT 63U
/* Alt+Tab's window takes the table's last slot, which programs' windows reach last (ADR-218). */
#define GUI_WINDOW_SWITCH_SLOT (GUI_WINDOW_CAPACITY - 1U)
#define GUI_WINDOW_TITLE_SIZE 128U
/*
 * The longest text a window keeps (ADR-284; Q102WTXT kept 30,001 characters
 * and left 40,000 empty): a longer one, or one the store has no room for,
 * is left empty and the call still succeeds. PROVISIONAL between the two.
 * Up to GUI_WINDOW_TITLE_SIZE - 1 characters a text is the window's title,
 * past that a run of the windows' text store.
 */
#define GUI_WINDOW_TEXT_MOST 32767U

/* What a single-line edit keeps: a longer text is cut to it, not left empty (Q102WTXT). */
#define GUI_EDIT_TEXT_MOST 32766U
/*
 * GuiWindow.dialog_flags: made from a template, ended, run modally, its owner
 * disabled for it, and its font made for it, which goes with it.
 */
#define GUI_DIALOG_MANAGED 0x1U
#define GUI_DIALOG_ENDED 0x2U
#define GUI_DIALOG_MODAL 0x4U
#define GUI_DIALOG_OWNER_DISABLED 0x8U
#define GUI_DIALOG_OWN_FONT 0x10U

/*
 * The most extra bytes a window keeps: as many as Windows 95 lets a 32-bit
 * program ask for (Q121CLS extras). A class asking for more has only these;
 * a 16-bit program's may ask for thousands there (Q121X16).
 */
#define GUI_WINDOW_EXTRA_SIZE 40U

/* Pool type of a window; a later group's DCs and brushes get others. */
#define GUI_OBJECT_WINDOW 1U
/* Who owns the system's own window in the pool: no process, as no process is 0. */
#define GUI_WINDOW_SYSTEM_OWNER 0U
/* How deep owned windows are raised with their owner: no program nests them deeper. */
#define GUI_WINDOW_OWNED_LEVELS 8U

/*
 * What one thread's call wants done to another's window: the window's own
 * thread does it at its next look at its messages, so that a window is never
 * another size before its program has been asked (ADR-728).
 */
typedef struct GuiHanded
{
    /* A command of ShowWindow's to follow first, plus one; 0 for none. */
    uint32_t command;
    /* Whether a placement waits, the one the rest describes. */
    bool waits;
    /* Its program says where it goes, and @p placed is only where it would go unasked. */
    bool asked;
    /* WS_MINIMIZE and WS_MAXIMIZE as it is to be then: shown another way, it stays as it is. */
    uint32_t shown;
    /* SetWindowPos's flags. */
    uint32_t flags;
    /* On the screen. */
    RECT placed;
} GuiHanded;

typedef struct GuiWindow
{
    uint32_t hwnd;
    uint32_t owner_pid;
    uint32_t owner_tid;
    /* The creating class, as its atom and its module's instance within the owner's classes. */
    uint16_t class_atom;
    uint32_t class_instance;
    /* The class's CS_ style, which decides what a change of size repaints. */
    uint32_t class_style;
    /* It kept the pixels under it when shown (CS_SAVEBITS), to put back when it goes. */
    bool bits_saved;
    uint32_t wndproc;
    uint32_t instance;
    /* The module that instance names was made for a Windows before 4.0 (ADR-829). */
    bool before_95;
    uint32_t style;
    uint32_t ex_style;
    uint32_t background;
    /* The parent's HWND, or 0 for a top-level window. */
    uint32_t parent;
    /*
     * The top-level window that owns this one, or 0: an owned window is
     * always stacked above its owner, and goes with it (Q24FIND).
     */
    uint32_t owner_hwnd;
    /* On a window nobody owns, the last activated of it and all it owns, itself with 0. */
    uint32_t last_active;
    /* A child's id: the hMenu it was created with. */
    uint32_t id;
    /* SetWindowContextHelpId's, 0 to start with. */
    uint32_t help_id;
    /* A top-level window's menu, or 0. */
    uint32_t menu;
    /* The icons WM_SETICON gave it, small and big, or 0: its class's show otherwise. */
    uint32_t icon_small;
    uint32_t icon_big;
    /* The big one's small picture, made for its caption, or 0. */
    uint32_t icon_made;
    /*
     * The window's own copy of the system menu, made by GetSystemMenu, as
     * the outer menu gui_menu_system_create makes; 0 while it uses a fresh
     * one each time.
     */
    uint32_t system_menu;
    /* The menu bar item drawn highlighted, as its position plus one, or 0. */
    uint32_t menu_highlight;
    /* A dialog's base units, which MapDialogRect converts with; 0 for any other window. */
    int32_t dialog_base_x;
    int32_t dialog_base_y;
    /*
     * What the dialog manager keeps about a dialog it made (GUI_DIALOG_*), the
     * result EndDialog gave, the id DM_SETDEFID gave (0 while none did), and
     * the control that had the focus when the dialog last lost it.
     */
    uint32_t dialog_flags;
    uint32_t dialog_result;
    uint32_t dialog_default_id;
    uint32_t dialog_focus;
    /*
     * The font WM_SETFONT gave a system class's window, which it draws and
     * measures its text in, or a dialog's, which its controls were told; 0
     * for none, the System font (Q35FONT ctlf: WM_GETFONT answers NULL).
     */
    uint32_t font;
    /*
     * What a system class's procedure keeps about the window: a button's BST_*
     * state.
     */
    uint32_t control_state;
    /* A push button's picture, BM_SETIMAGE's bitmap or icon (ADR-220). */
    uint32_t image;
    /* Both in screen coordinates, a child's too. */
    RECT window;
    RECT client;
    /*
     * How much further in than its styles put it each side of the client is,
     * as the window's procedure last answered WM_NCCALCSIZE: a frame of its
     * own, as COMCTL32's toolbar keeps 2 pixels at its top for its divider
     * (run 11's SHOTSW14). Less than 0 where the client covers the frame of
     * its styles, as a player's does that draws its own caption (Q100NCP).
     */
    RECT frame_own;
    /*
     * The same of its bar while it is minimized. Another thread, the
     * taskbar's, may open the window without asking it, so what it last
     * answered for its normal size must not be forgotten meanwhile.
     */
    RECT bar_own;
    /*
     * The shape SetWindowRgn gave it, in its own coordinates, and the window
     * system's name for that shape's rectangles; NULL and 0 while it shows
     * whole. The program's region object goes with the shape, and is
     * remembered for that.
     */
    const GuiRgn *shape;
    uint32_t shape_region;
    uint32_t shape_object;
    /* The DC it has for life (CS_OWNDC), from the first time that it is wanted; 0 before. */
    uint32_t own_dc;
    /* The text, when it fits; empty while text_run holds a longer one (gui_window_text). */
    char title[GUI_WINDOW_TITLE_SIZE];
    GuiTextRun text_run;
    /* A single-line edit: a text past GUI_EDIT_TEXT_MOST is cut to it. */
    bool text_cut;
    /* WS_VISIBLE: a child is seen only while every window above it is too. */
    bool visible;
    /* Between its WM_NCCREATE and CreateWindowExA's return (the silent show, ADR-243). */
    bool creating;
    /* Its system menu's Close is grayed: so is its close box, which takes no press. */
    bool close_grayed;
    /* Whether its caption is drawn active: what WM_NCACTIVATE last said. */
    bool active;
    /* A pop-up is told WM_SIZE and WM_MOVE as it is made, not when first shown (Q28DLG, Q28B). */
    bool size_told;
    /* Its family is going: set on a window and its children when DestroyWindow takes it. */
    bool destroying;
    /*
     * DestroyWindow took this very window; a child its parent's call marked
     * destroying may still be destroyed on its own until it is told WM_DESTROY.
     */
    bool destroy_started;
    /* Told WM_DESTROY: from then on it is not placed any more. */
    bool destroy_told;
    /*
     * The update region, in client coordinates, as its bounding box; and,
     * when it is more than that box, its rectangles exactly, by the window
     * system's name for them (0 otherwise; ADR-147).
     */
    RECT update;
    uint32_t update_region;
    bool update_erase;
    /*
     * What made the frame owed, in screen coordinates: the box of the areas
     * that touched it, which WM_NCPAINT's region holds (Q36RGN ncpaint: a
     * window that went, its whole rectangle, not cut to the frame).
     */
    RECT frame_area;
    /*
     * Part of the frame was uncovered while the window's thread was not the
     * one running, so it could not be told then: its next BeginPaint sends
     * WM_NCPAINT first (Q09EXPOS, child_runs).
     */
    bool frame_dirty;
    /*
     * The whole frame is owed: the next BeginPaint sends WM_NCPAINT(1), as a
     * child's first paint and a child invalidated with its parent do
     * (Q10CHILD, Q11CLICK), even with no frame to draw.
     */
    bool frame_whole;
    /*
     * Invalidated with no client to paint: WM_PAINT is still owed, with an
     * empty rcPaint (Q15NCWIN, size_corner).
     */
    bool paint_owed;
    /*
     * RedrawWindow's RDW_INTERNALPAINT: a WM_PAINT owed with nothing to
     * paint, which the update area does not show, retrieved once.
     */
    bool internal_paint;
    /* The caption button held down while the mouse tracks it, as its HT code, or 0. */
    uint32_t caption_pushed;
    /* Where a maximized window goes back to, in screen coordinates. */
    RECT restored;
    /*
     * Where the window was last put maximized, which GetWindowPlacement keeps
     * telling once it has been (Q29BASE place); -1,-1 before.
     */
    POINT maximized_at;
    /*
     * Where the window was last put minimized, which GetWindowPlacement
     * tells (Q41MDIB, mintop: min=0,456); -1,-1 before.
     */
    POINT minimized_at;
    /* What another thread's call wants of the window, until its own has done it. */
    GuiHanded handed;
    /* Whether a minimized window was maximized, and goes back maximized. */
    bool restore_maximized;
    /* It was an icon when it was maximized, and is one again once another MDI child is. */
    bool maximized_from_icon;
    /* A popup hidden as its owner was minimized, which comes back with it. */
    bool hidden_with_owner;
    /* An EDIT's selection: where it was started and where the caret is, in characters. */
    uint32_t edit_anchor;
    uint32_t edit_caret;
    /* The first character a one-line box shows, 0 but where ES_AUTOHSCROLL lets it scroll. */
    uint32_t edit_first;
    /* A single-line box's undo: its text before its last change, while it has one. */
    GuiTextRun edit_undo_run;
    /*
     * An EDIT's text apart from the box's own, which is what another process
     * reads and sets (Q100DLGX): the text it was made with, until another
     * process sets it.
     */
    GuiTextRun edit_kept_run;
    bool edit_keeps;
    bool edit_can_undo;
    /* The last change was a character typed, which the next one joins. */
    bool edit_typing;
    /* EM_LIMITTEXT's limit on a single-line box's characters, 0 while none was set. */
    uint32_t edit_limit;
    /*
     * An EDIT made with WS_BORDER and no client edge, which drew its border
     * inside its client and took the style off its window.
     */
    bool edit_border;
    /* An MDI frame's client window: what it keeps of its children. */
    GuiMdiClient mdi;
    /*
     * A placement under way is about to bring this child up: asked again
     * from inside its WM_CHILDACTIVATE, that changes nothing (Q40MDI act_msg).
     */
    bool raising;
    /* GWL_USERDATA: whatever the program keeps there. */
    uint32_t user_data;
    /*
     * The class's cbWndExtra bytes, which the positive GetWindowLongA
     * indexes reach, zeroed when the window is made; extra_size is how many
     * the class asked for, up to GUI_WINDOW_EXTRA_SIZE.
     */
    uint8_t extra[GUI_WINDOW_EXTRA_SIZE];
    uint32_t extra_size;
    /*
     * Its scroll bars, SB_HORZ then SB_VERT, kept whether or not WS_HSCROLL
     * and WS_VSCROLL show them, as Windows 95 keeps a hidden bar's range;
     * then SB_CTL's, the bar a scroll bar control is, used by no other window.
     */
    GuiScrollBar scroll[3];
    /* The part of a bar a press holds down, drawn pushed; which bar is scroll_held_bar. */
    gui_scroll_part_t scroll_held;
    uint32_t scroll_held_bar;
    /* Where a dragged thumb is drawn while it is held, from the bar's top or left. */
    int32_t scroll_thumb_top;
    /*
     * The brush a scroll bar control's parent last answered for its track,
     * which the control's loop draws with without asking again.
     */
    uint32_t scroll_brush;
    /*
     * The arrows a scroll bar control's last SetScrollInfo left it wanting:
     * its own arrows change only by SBM_ENABLE_ARROWS, which the window's
     * enabling sends when the change is drawn.
     */
    uint32_t scroll_wanted;
    /*
     * When the window was made, counted from boot: a list of windows made
     * before it does not name it, though it took one of their slots.
     */
    uint32_t made;
} GuiWindow;

typedef struct GuiWindows
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_WINDOW_CAPACITY];
    GuiWindow storage[GUI_WINDOW_CAPACITY];
    /*
     * The stacking order of every window, hidden ones included, as slot
     * indices from the top down. It is one order for the whole system: which
     * process owns a window does not change where it sits (ADR-076).
     */
    uint8_t order[GUI_WINDOW_CAPACITY];
    uint32_t order_len;
    /*
     * Every child window, as slot indices from the top down. A child is
     * stacked among its siblings only: its parent's place in the system's
     * order is where the whole family sits.
     */
    uint8_t children[GUI_WINDOW_CAPACITY];
    uint32_t children_len;
    /* How many windows CW_USEDEFAULT has placed since the desktop was empty. */
    uint32_t default_placed;
    /* The window the system itself keeps, which no process owns, or 0. */
    uint32_t system_window;
    /* Alt+Tab's window, the system's too, or 0. */
    uint32_t switch_window;
    /* The next window's GuiWindow.made. */
    uint32_t next_made;
    /*
     * The order as a family is worked out in it, with the slot of each
     * window's nearest owner there, and the order and children as they were
     * before a raise that is only asked about: kept here, off the kernel
     * stack, as neither calls anything that could change the order again.
     */
    uint8_t family_order[GUI_WINDOW_CAPACITY];
    uint16_t family_owner[GUI_WINDOW_CAPACITY];
    uint8_t changes_order[GUI_WINDOW_CAPACITY];
    uint8_t changes_children[GUI_WINDOW_CAPACITY];
    /* Where texts longer than a title are kept: no room until it is given one. */
    GuiTextStore texts;
} GuiWindows;

/*
 * Windows listed by slot, held while the program they belong to is called:
 * a call may destroy any of them and make others in their slots. A slot
 * names its window only while that window is one the list was made before,
 * as an HWND names its window only while its generation is the slot's. A
 * byte a window keeps the list as small as the HWNDs of the 64 windows it
 * once held, whatever the table holds now.
 */
typedef struct GuiWindowList
{
    uint32_t made_before;
    uint32_t count;
    uint8_t slots[GUI_WINDOW_CAPACITY];
} GuiWindowList;

_Static_assert(GUI_WINDOW_CAPACITY <= 256U, "a slot index fits a byte");

/**
 * @brief Empty the table
 */
void gui_windows_init(GuiWindows *windows);

/**
 * @brief Give the table @p size bytes at @p bytes to keep long texts in
 */
void gui_window_texts_give(GuiWindows *windows, char *bytes, uint32_t size);

/** @brief A window's text, whichever way it is kept */
const char *gui_window_text(const GuiWindows *windows, const GuiWindow *window);

/**
 * @brief Where a text of @p length characters goes, @p length + 1 bytes to
 *        fill and terminate; the text is whatever is written there
 *
 * @return NULL when the window keeps no text that long or the store has no
 *         room, the text then left empty (Q102WTXT)
 */
char *gui_window_text_room(GuiWindows *windows, GuiWindow *window, uint32_t length);

/** @brief Make a window's text empty, giving back any run it held */
void gui_window_text_clear(GuiWindows *windows, GuiWindow *window);

/**
 * @brief A copy of @p text as the window's text, empty when it does not fit
 *
 * @return whether the whole text was kept
 */
bool gui_window_text_set(GuiWindows *windows, GuiWindow *window, const char *text);

/**
 * @brief The window's text made room for @p length characters, what it held
 *        kept as far as it fits: a text that grows past the title moves into a
 *        run, and one that shrinks into it moves back
 *
 * @return where the text now is, NULL when the store has no room (the text
 *         unchanged)
 */
char *gui_window_text_resize(GuiWindows *windows, GuiWindow *window, uint32_t length);

/** @brief What a window's other run holds (an edit's undo or kept text): "" for none */
const char *gui_window_run_text(const GuiWindows *windows, GuiTextRun run);

/**
 * @brief @p run made room for @p length characters and a terminator
 *
 * @return where to write them, NULL with @p run given back when the store
 *         has no room
 */
char *gui_window_run_room(GuiWindows *windows, GuiTextRun *run, uint32_t length);

/** @brief @p length characters of @p text as what @p run holds; false as gui_window_run_room */
bool gui_window_run_set(GuiWindows *windows, GuiTextRun *run, const char *text, uint32_t length);

void gui_window_run_release(GuiWindows *windows, GuiTextRun *run);

/** @brief How many blocks of the text store windows hold, for the census of what is left */
uint32_t gui_window_text_blocks(const GuiWindows *windows);

/**
 * @brief A new, zeroed window owned by a thread of a process
 *
 * It goes on top of the stacking order, as a new top-level window does.
 *
 * @return The window, its hwnd already set, or NULL when the table is full
 */
GuiWindow *gui_window_create(GuiWindows *windows, uint32_t owner_pid, uint32_t owner_tid);

/**
 * @brief The system's own window, made once: no process's, so no process's
 *        end frees it, and not counted among the live windows
 *
 * It takes GUI_WINDOW_MENU_SLOT, the last slot of the table of 64 it was made
 * for, so the HWND the traces name it by stays. It is not in the stacking
 * order until gui_window_stack puts it there.
 *
 * @return The window, or NULL when that slot is taken or one was made
 */
GuiWindow *gui_window_create_system(GuiWindows *windows);

/**
 * @brief Make Alt+Tab's window, the system's, in GUI_WINDOW_SWITCH_SLOT
 *
 * Out of the stacking order like the menu's (ADR-218).
 *
 * @return The window, or NULL when that slot is taken or one was made
 */
GuiWindow *gui_window_create_switch(GuiWindows *windows);

/** @brief Whether a top-level window is in the stacking order */
bool gui_window_stacked(const GuiWindows *windows, const GuiWindow *window);

/**
 * @brief Put a top-level window on top of its band in the stacking order,
 *        or take it out of the order, where nothing places, uncovers or
 *        activates by it
 */
void gui_window_stack(GuiWindows *windows, GuiWindow *window, bool stacked);

/**
 * @brief A new, zeroed child window of a parent
 *
 * It goes below its siblings, as Win32 links a new child last, so that
 * controls stay in the order they were created.
 *
 * @return The window, its hwnd and parent already set, or NULL when the
 * table is full
 */
GuiWindow *gui_window_create_child(GuiWindows *windows, uint32_t owner_pid, uint32_t owner_tid,
                                   const GuiWindow *parent);

/**
 * @brief Move a window to another family, as SetParent does
 *
 * The window leaves its place and goes on top of its new family: its new
 * parent's children, or the system's order for @p parent NULL, the
 * desktop. Its rectangles stay where they are on the screen; placing it is
 * the caller's. A window cannot go under itself or under one of its own
 * descendants.
 *
 * @return false, and nothing changed, for a parent that would make a cycle
 */
bool gui_window_set_parent(GuiWindows *windows, GuiWindow *window, const GuiWindow *parent);

/**
 * @brief A window's parent, or NULL for a top-level window or an orphan
 */
GuiWindow *gui_window_parent(GuiWindows *windows, const GuiWindow *window);

/* SB_HORZ, SB_VERT and SB_CTL, which index GuiWindow.scroll. */
#define GUI_SB_HORZ 0U
#define GUI_SB_VERT 1U
#define GUI_SB_CTL 2U

/**
 * @brief Where a window's scroll bar is, on the screen, beside its client
 *
 * The vertical bar is right of the client and the horizontal one below it,
 * each as thick as an arrow, inside any client edge (Q23SCROL, Q22MEMO).
 *
 * @return Whether the style shows the bar
 */
bool gui_window_scroll_rect(const GuiWindow *window, uint32_t bar, RECT *rect_out);

/** @brief The size box where both bars meet; false unless both are shown */
bool gui_window_size_box(const GuiWindow *window, RECT *rect_out);

/**
 * @brief The window a window's size box sizes, or NULL: the box then shows
 *        the size grip and answers as that window's bottom right corner
 *
 * The window itself when it has a sizing frame; otherwise the first sizable
 * window up through its parents, not past a window with a caption, whose
 * client's bottom right corner is within an edge of the window's own. A
 * maximized window sizes nothing (Windows 95 shots N01 and N14: Notepad's
 * text box shows the grip where it meets its window's corner, and none
 * while Notepad is maximized; the edge, two pixels, and the caption were
 * measured there too, by WM_NCHITTEST's answers).
 */
const GuiWindow *gui_window_box_sizes(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief The window a window's bottom right corner sizes, or NULL
 *
 * As gui_window_box_sizes, for a window that need not have a size box: one
 * that answers HTBOTTOMRIGHT where it meets that window's corner, as
 * COMCTL32's status bar does at its grip (Q48CCA, status_grip).
 */
const GuiWindow *gui_window_corner_sizes(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief The top-level window a window belongs to; itself when it is one
 */
GuiWindow *gui_window_root(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief A parent's child at a depth among its siblings, 0 being the top
 *
 * @return The child, or NULL past the bottom
 */
GuiWindow *gui_window_child_at(GuiWindows *windows, const GuiWindow *parent, uint32_t depth);

/**
 * @brief Whether a window can be seen at all: it and every parent visible
 */
bool gui_window_shown(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief Whether a window has anything to draw on: it is shown, and none of
 *        its parents is minimized
 */
bool gui_window_drawn(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief The next window after @p window in painting order, or NULL
 *
 * Top-level windows from the top of the stack down, each followed by its
 * children, depth first and each family from the top down: a parent is
 * painted before what sits on it. Start with NULL.
 */
GuiWindow *gui_window_next_in_paint_order(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief The window an HWND names, or NULL
 *
 * NULL for anything that is not a live window's current HWND.
 */
GuiWindow *gui_window_find(GuiWindows *windows, uint32_t hwnd);

/**
 * @brief Destroy a window's record; its HWND names nothing afterwards
 *
 * @return false when the HWND named nothing
 */
bool gui_window_free(GuiWindows *windows, uint32_t hwnd);

/**
 * @brief Destroy every window a process owns, calling nothing in it
 *
 * @return How many there were
 */
uint32_t gui_window_release_owner(GuiWindows *windows, uint32_t owner_pid);

/**
 * @brief The next live window after cursor, in slot order
 *
 * Start with *cursor at 0; NULL when there are no more.
 */
GuiWindow *gui_window_next(GuiWindows *windows, uint32_t *cursor);

/**
 * @brief How many windows exist, in every process together
 */
uint32_t gui_window_live(const GuiWindows *windows);

/**
 * @brief An empty list, naming only windows made before now
 */
void gui_window_list_start(const GuiWindows *windows, GuiWindowList *list);

/**
 * @brief Add a live window to the end of a list
 */
void gui_window_list_add(const GuiWindows *windows, GuiWindowList *list, const GuiWindow *window);

/**
 * @brief The window a list's entry names, or NULL
 *
 * NULL when the window listed is gone, whether its slot is free or has a
 * window made after the list.
 */
GuiWindow *gui_window_list_at(GuiWindows *windows, const GuiWindowList *list, uint32_t index);

/**
 * @brief The HWND of the window a list's entry names, or 0 when it is gone
 *
 * 0 names no window, as the HWND of a window gone names none.
 */
uint32_t gui_window_list_hwnd(GuiWindows *windows, const GuiWindowList *list, uint32_t index);

/**
 * @brief Which place in CW_USEDEFAULT's cascade the window just created takes
 *
 * Windows 95 cascades from the top left for as long as it runs (Q06METR).
 * Here the cascade starts again whenever the new window is the only one, so
 * where a program's first window lands never depends on what ran before it
 * (FOREVER95_CHOICE, ADR-078).
 */
uint32_t gui_window_default_place(GuiWindows *windows);

/**
 * @brief Put a window on top of every other in its band, or a child on top of its siblings
 *
 * A window that is not topmost stays under every topmost one. A top-level
 * window goes up with its family, as gui_window_place() has it: the windows it
 * owns above it and whatever owns it below, as Windows 95 activates an owned
 * window and its owner together (Q24FIND). An owner that is not in the
 * stacking order stays out of it.
 */
void gui_window_raise(GuiWindows *windows, const GuiWindow *window);

/* Where a window is put in its order: SetWindowPos's hWndInsertAfter. */
typedef enum
{
    GuiPlaceTop,
    GuiPlaceBottom,
    GuiPlaceTopmost,
    GuiPlaceNotTopmost,
    GuiPlaceBehind
} gui_place_t;

/**
 * @brief The windows that go along when a top-level window is put somewhere in
 *        the order, from the top down as they lie then; the order is not yet
 *        changed, but the marks of the topmost band are
 *
 * A family is every window with the same one at the end of its owners. It goes
 * in one piece: over each window those it owns, in the order they have once
 * the window itself has gone where it is to and its owners have followed it.
 * But a window that owns nothing goes alone, right behind its owner, or behind
 * any of the family that lies over its owner (Q121ORD).
 *
 * A window goes topmost with those it owns, behind a topmost one too, and
 * stops being so with its whole family. Where a family is topmost only in
 * part, Windows 95 mixes it with the others and is not followed (Q121ORD).
 *
 * @param after For GuiPlaceBehind, another top-level window
 * @return What the first of them goes behind, 0 for nothing at all: @p after,
 *         or the window over the family where that is one of it
 */
uint32_t gui_window_place(GuiWindows *windows, GuiWindow *window, gui_place_t place,
                          const GuiWindow *after, GuiWindowList *family);

/**
 * @brief What a top-level window goes behind that is put somewhere by itself:
 *        its family stays where it is, always on top or not, and only the mark
 *        of the window changes (Q121ALO)
 *
 * @param after For GuiPlaceBehind, another top-level window
 * @return 0 for nothing at all
 */
uint32_t gui_window_place_alone(GuiWindows *windows, GuiWindow *window, gui_place_t place,
                                const GuiWindow *after);

/**
 * @brief Put one window right behind another, the ones it owns left where they
 *        are: a child behind a sibling, a top-level window no further than the
 *        edge of its band
 *
 * @param after The other's handle, or 0 to go over them all, as behind a window
 *              that is not in the stacking order
 * @return false when it lay there already
 */
bool gui_window_put_behind(GuiWindows *windows, const GuiWindow *window, uint32_t after);

/**
 * @brief Put a window under every other, among its siblings when it is a child
 *
 * Its own windows stay where they are, above it. A topmost window stops being
 * topmost.
 */
void gui_window_lower(GuiWindows *windows, GuiWindow *window);

/**
 * @brief Put a top-level window alone on top of its band, its owners and its
 * own windows left where they are
 */
void gui_window_settle(GuiWindows *windows, const GuiWindow *window);

/* A minimized window's size: SM_CXMINIMIZED, SM_CYMINIMIZED (Q06METR; Q41MDIB, minmet). */
#define GUI_MINIMIZED_WIDTH 160
#define GUI_MINIMIZED_HEIGHT 24

/**
 * @brief Where a window being minimized goes: the first place no other
 * minimized top-level window holds, from the bottom left of @p work_area,
 * left to right, then a row up
 */
POINT gui_window_icon_place(GuiWindows *windows, RECT work_area, const GuiWindow *window);

/**
 * @brief Where a child being minimized goes, in its parent's client
 * coordinates: the first place no minimized sibling holds, from the bottom
 * left of a client @p width by @p height, as gui_window_icon_place() fills
 * the screen (Q80SHL close: the first at 0,99 in a 123-high client;
 * PROVISIONAL past it)
 */
POINT gui_window_child_icon_place(GuiWindows *windows, const GuiWindow *parent, int32_t width,
                                  int32_t height, const GuiWindow *window);

/**
 * @brief Whether a top-level window is in the topmost band (WS_EX_TOPMOST)
 */
bool gui_window_topmost(const GuiWindow *window);

/**
 * @brief The window that a top-level one goes behind to be on top of its band:
 *        the last of the topmost, or NULL for one that is topmost too
 */
const GuiWindow *gui_window_band_above(const GuiWindows *windows, const GuiWindow *window);

/**
 * @brief Marks a top-level window, and the windows it owns, topmost; or it and
 *        its whole family not topmost
 *
 * The order is left as it is: gui_window_raise() then puts the window at the
 * top of its band.
 */
void gui_window_set_topmost(GuiWindows *windows, GuiWindow *window, bool topmost);

/**
 * @brief Whether gui_window_raise() would change the stacking order
 *
 * It would not for a window that only its own owned windows lie above.
 */
bool gui_window_raise_changes(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief Whether @p owner owns @p window, directly or through other owned windows
 */
bool gui_window_owns(GuiWindows *windows, uint32_t owner, const GuiWindow *window);

/**
 * @brief Give a top-level window an owner, or none with 0
 *
 * No window is ever among its own owners, however far up: whoever follows a
 * window's owners counts on coming to the last of them.
 *
 * @return false, with the window left as it was, where @p owner is the window
 *         itself or one that it owns
 */
bool gui_window_set_owner(GuiWindows *windows, GuiWindow *window, uint32_t owner);

/**
 * @brief Whether gui_window_raise() takes two top-level windows up together
 *
 * It does when the same window is at the end of their owners.
 */
bool gui_window_grouped(GuiWindows *windows, const GuiWindow *window, const GuiWindow *other);

/**
 * @brief The window at a depth in the stacking order, 0 being the top
 *
 * @return The window, or NULL past the bottom
 */
GuiWindow *gui_window_at_depth(GuiWindows *windows, uint32_t depth);

/**
 * @brief How many windows are above this one, hidden ones included
 */
uint32_t gui_window_depth(const GuiWindows *windows, const GuiWindow *window);

/**
 * @brief Whether a window is at a point of the screen: in its rectangle, and in its shape
 */
bool gui_window_holds(const GuiWindow *window, int32_t x, int32_t y);

/**
 * @brief What a window would show inside @p limit with nothing over it: its
 *        rectangle there, or its shape's part of it
 */
void gui_window_own_region(const GuiWindow *window, RECT limit, GuiRegion *region_out);

/**
 * @brief What of a window can be seen: its rectangle on the screen, less
 *        every visible window above it
 *
 * A window with a shape shows, and covers, only what the shape holds. A
 * child is also kept inside every parent's client area. Siblings above it
 * are taken out when it has WS_CLIPSIBLINGS, and its own children when it
 * has WS_CLIPCHILDREN; otherwise it draws over them, as Windows 95's do, and
 * they repaint. Empty for a window that is not shown. Computed afresh on
 * each call, since any callback may move or destroy what is above.
 *
 * @param limit The screen's rectangle, or the part of it that is asked
 *        about: a region of fewer pieces, and made sooner
 */
/* What clips a visible region: the window's own styles, or a DC's flags (GetDCEx). */
#define GUI_VISIBLE_STYLES 0U
#define GUI_VISIBLE_CHILDREN 0x0008U
#define GUI_VISIBLE_SIBLINGS 0x0010U
#define GUI_VISIBLE_EXPLICIT 0x80000000U

/**
 * @brief gui_window_visible_region, with the window's own siblings and
 *        children taken out by @p flags rather than by its styles when
 *        GUI_VISIBLE_EXPLICIT is set (GetDCEx's DCX_CLIPSIBLINGS and
 *        DCX_CLIPCHILDREN, Q36RGN dcex)
 */
void gui_window_visible_region_flags(GuiWindows *windows, const GuiWindow *window, RECT limit,
                                     uint32_t flags, GuiRegion *region_out);

void gui_window_visible_region(GuiWindows *windows, const GuiWindow *window, RECT limit,
                               GuiRegion *region_out);

/**
 * @brief The window a point on the screen is over: the top visible window
 *        whose rectangle holds it, then the top child holding it, and so on
 *        down, a child only where its parent's client is
 *
 * @return NULL where only the desktop is
 */
GuiWindow *gui_window_from_point(GuiWindows *windows, int32_t x, int32_t y);

/**
 * @brief Where the point goes past a child that lets it through
 *
 * The next sibling below @p window that holds the point, and the deepest of
 * its children that holds it, as gui_window_from_point descends; NULL when
 * no sibling below holds it, or the one that does is disabled, and the
 * point is the parent's.
 */
GuiWindow *gui_window_below_at(GuiWindows *windows, const GuiWindow *window, int32_t x, int32_t y);

/**
 * @brief What of an area the desktop shows: the area on the screen, less
 *        every visible top-level window
 *
 * Where a window went, only this is painted with the desktop's colour; what
 * the windows under it show there, they repaint themselves.
 */
void gui_window_desktop_region(GuiWindows *windows, RECT area, RECT screen, GuiRegion *region_out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_WINDOW_H_ */
