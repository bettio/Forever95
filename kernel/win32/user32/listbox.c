/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "gui_gdi.h"
#include "gui_listbox.h"
#include "gui_paint.h"
#include "gui_scrollbar.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * The LISTBOX system class, single selection only: the Calculator's
 * Statistics box keeps its numbers in one (ADR-128). Its items and view are
 * gui_listbox's; what it sends its parent, and how often it asks for its
 * colours, are Windows 95's (Q28DLG):
 *
 * - adding, inserting and deleting only invalidate; a selection drawn by a
 *   message is drawn at once, an item at a time, each asking
 *   WM_CTLCOLORLISTBOX once, and a scroll draws the whole view, asking twice,
 *   as WM_PAINT does;
 * - a press takes the focus (LBN_SETFOCUS), tells the parent
 *   WM_LBTRACKPOINT, selects and holds the pointer; the release sends
 *   LBN_SELCHANGE; a double-click only LBN_DBLCLK;
 * - the arrows, PgUp, PgDn, Home and End move the selection, LBN_SELCHANGE;
 * - deleting an item that holds a value tells the parent WM_DELETEITEM;
 * - the bar is hidden while every item fits, unless LBS_DISABLENOSCROLL;
 * - the height is cut to whole items, reckoned in the font it has when it
 *   is made, and again when WM_SETFONT changes it, which also posts the box
 *   a WM_SIZE (Q28DLG: a box made 81 pixels tall in the system font kept 4
 *   rows, 4 x 13 once the dialog's font came; `G SIZE lb size=0,0`).
 *
 * Items are drawn in Spleen; a row is as high as Windows 95's font for it:
 * 16 for the system font, 13 for a dialog's MS Sans Serif 8.
 */

#define LISTBOX_CAPACITY 4U
#define LISTBOX_TEXT_SIZE 256U
#define LISTBOX_SYSTEM_HEIGHT 16
#define LISTBOX_DIALOG_HEIGHT 13
/* Where an item's text starts in its row (PROVISIONAL: Q28DLG's font decides). */
#define LISTBOX_TEXT_X 2

#define LBS_NOTIFY 0x0001U
#define LBS_NOINTEGRALHEIGHT 0x0100U
#define LBS_DISABLENOSCROLL 0x1000U

#define LB_ADDSTRING 0x0180U
#define LB_INSERTSTRING 0x0181U
#define LB_DELETESTRING 0x0182U
#define LB_RESETCONTENT 0x0184U
#define LB_SETCURSEL 0x0186U
#define LB_GETCURSEL 0x0188U
#define LB_GETTEXT 0x0189U
#define LB_GETTEXTLEN 0x018AU
#define LB_GETCOUNT 0x018BU
#define LB_GETTOPINDEX 0x018EU
#define LB_FINDSTRING 0x018FU
#define LB_SETTOPINDEX 0x0197U
#define LB_GETITEMRECT 0x0198U
#define LB_GETITEMDATA 0x0199U
#define LB_SETITEMDATA 0x019AU
#define LB_GETCARETINDEX 0x019FU
#define LB_GETITEMHEIGHT 0x01A1U
#define LB_FINDSTRINGEXACT 0x01A2U

#define LBN_SELCHANGE 1U
#define LBN_DBLCLK 2U
#define LBN_SETFOCUS 4U
#define LBN_KILLFOCUS 5U

#define WM_SETFONT 0x0030U
#define WM_GETFONT 0x0031U
#define WM_DELETEITEM 0x002DU
#define WM_LBTRACKPOINT 0x0131U
#define ODT_LISTBOX 2U

#define LISTBOX_DLGCODE (DLGC_WANTARROWS | DLGC_WANTCHARS)

typedef struct ListBox
{
    /* 0 while the slot is free. */
    uint32_t hwnd;
    uint32_t owner_pid;
    uint32_t font;
    /* A press holds the pointer, and its release tells the parent. */
    bool tracking;
    /* The background the parent last named, for the focus rectangle, which asks for none. */
    GfxColor fill;
    GuiListBox list;
} ListBox;

typedef struct DELETEITEMSTRUCT
{
    uint32_t CtlType;
    uint32_t CtlID;
    uint32_t itemID;
    uint32_t hwndItem;
    uint32_t itemData;
} DELETEITEMSTRUCT;

static ListBox boxes[LISTBOX_CAPACITY];

static ListBox *box_of(uint32_t hwnd)
{
    for (uint32_t index = 0; index < LISTBOX_CAPACITY; index++) {
        if (hwnd != 0 && boxes[index].hwnd == hwnd) {
            return &boxes[index];
        }
    }

    return NULL;
}

void user32_listbox_forget(uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box != NULL) {
        memset(box, 0, sizeof(*box));
    }
}

void user32_listbox_release_owner(uint32_t pid)
{
    for (uint32_t index = 0; index < LISTBOX_CAPACITY; index++) {
        if (boxes[index].hwnd != 0 && boxes[index].owner_pid == pid) {
            memset(&boxes[index], 0, sizeof(boxes[index]));
        }
    }
}

uint32_t user32_listbox_live(void)
{
    uint32_t live = 0;

    for (uint32_t index = 0; index < LISTBOX_CAPACITY; index++) {
        live += boxes[index].hwnd != 0 ? 1U : 0U;
    }

    return live;
}

static int32_t client_height(const GuiWindow *window)
{
    return window->client.bottom - window->client.top;
}

static void notify(const GuiCall *call, uint32_t hwnd, uint32_t code)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->parent != 0 && (window->style & LBS_NOTIFY) != 0) {
        user32_send(call, window->parent, WM_COMMAND, (window->id & 0xFFFFU) | (code << 16), hwnd,
                    NULL);
    }
}

static bool focused(uint32_t hwnd)
{
    return user32_desktop()->focus == hwnd;
}

/* The brush the parent answers WM_CTLCOLORLISTBOX with, as a colour. */
static GfxColor ask_colours(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t brush = 0;
    GfxColor fill;

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_CTLCOLORLISTBOX, hdc, hwnd, &brush);
    }
    if (!user32_brush_color(brush, &fill)) {
        fill = gui_system_color(GUI_COLOR_WINDOW);
    }

    return fill;
}

/*
 * The dotted focus rectangle round a row: dots where the offsets from the
 * row's top left add up odd, as Windows 95's on a selected row (Q28DLG,
 * focused); its colour over a row that is not selected is PROVISIONAL.
 */
static void draw_focus(GfxSurface *surface, const GuiRegion *clip, RECT row, bool selected)
{
    GfxColor color = selected ? GFX_RGB(0xFF, 0xFF, 0x00) : GFX_RGB(0x00, 0x00, 0x00);

    for (int32_t y = row.top; y < row.bottom; y++) {
        for (int32_t x = row.left; x < row.right; x++) {
            bool edge = y == row.top || y == row.bottom - 1 || x == row.left || x == row.right - 1;

            if (edge && ((x - row.left) + (y - row.top)) % 2 == 1) {
                RECT dot = {x, y, x + 1, y + 1};

                gui_paint_fill(surface, clip, dot, color);
            }
        }
    }
}

/* One row, on the screen: highlighted when selected, framed when it has the caret and focus. */
static void draw_row(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                     const ListBox *box, int32_t index, GfxColor fill, GfxColor text_color)
{
    const GuiListBox *list = &box->list;
    int32_t top = window->client.top + gui_listbox_item_top(list, index);
    RECT row = {window->client.left, top, window->client.right, top + list->item_height};
    uint32_t length = 0;
    const char *text = gui_listbox_text(list, index, &length);
    bool selected = index == list->selection;
    GfxColor background = selected ? gui_system_color(GUI_COLOR_HIGHLIGHT) : fill;

    gui_paint_fill(surface, clip, row, background);
    if (text != NULL) {
        gui_paint_text(surface, clip, row.left + LISTBOX_TEXT_X, row.top, text, length,
                       selected ? gui_system_color(GUI_COLOR_HIGHLIGHTTEXT) : text_color,
                       &background);
    }
    if (focused(window->hwnd) && index == list->caret) {
        draw_focus(surface, clip, row, selected);
    }
}

typedef enum
{
    ListDrawRow,
    ListDrawWhole
} list_draw_t;

/*
 * The whole view (the client in the parent's colours, then each row shown),
 * asking twice as Windows 95 does, or one row, asking once.
 */
static bool row_shown(const ListBox *box, int32_t index)
{
    return index >= box->list.top && index < box->list.top + box->list.rows &&
           index < (int32_t) box->list.count;
}

static void draw_in(const GuiCall *call, uint32_t hwnd, uint32_t hdc, list_draw_t what,
                    int32_t index)
{
    const ListBox *shown = box_of(hwnd);

    if (shown == NULL || (what == ListDrawRow && !row_shown(shown, index))) {
        return;
    }

    GfxColor fill = ask_colours(call, hwnd, hdc);

    if (what == ListDrawWhole) {
        (void) ask_colours(call, hwnd, hdc);
    }

    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || box == NULL || dc == NULL || surface == NULL) {
        return;
    }

    const GuiListBox *list = &box->list;
    GuiRegion visible;

    box->fill = fill;
    user32_visible(window, dc->clip, &visible);
    gui_region_intersect(&visible, window->client);
    user32_draw_begin(&visible);
    if (what == ListDrawWhole) {
        gui_paint_fill(surface, &visible, window->client, fill);
        for (int32_t row = 0; row <= list->rows; row++) {
            int32_t at = list->top + row;

            if (at < (int32_t) list->count) {
                draw_row(surface, &visible, window, box, at, fill, dc->text_color);
            }
        }
    } else {
        draw_row(surface, &visible, window, box, index, fill, dc->text_color);
    }
    user32_draw_end();
}

static void draw_now(const GuiCall *call, uint32_t hwnd, list_draw_t what, int32_t index)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    uint32_t hdc = user32_window_dc(call, hwnd);

    if (hdc != 0) {
        draw_in(call, hwnd, hdc, what, index);
        user32_end_paint(call, hdc);
    }

    /* The whole view drawn leaves nothing owed (Q28DLG, list_fill: no WM_PAINT after). */
    GuiWindow *drawn = user32_window(hwnd);

    if (what == ListDrawWhole && drawn != NULL) {
        drawn->update = (RECT) {0, 0, 0, 0};
        drawn->update_erase = false;
    }
}

static void invalidate(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        user32_invalidate(window, window->client, true, false);
    }
}

/* The bar follows the items; it shows only while they do not all fit. */
/* From Wine's LISTBOX_UpdateScroll (user32/listbox.c), changed November 2026. */
static void update_bar(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return;
    }

    int32_t max;
    int32_t page;
    int32_t pos;

    (void) gui_listbox_bar(&box->list, &max, &page, &pos);

    GuiScrollChange change = {GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS, 0, max, (uint32_t) page,
                              pos};

    if ((window->style & LBS_DISABLENOSCROLL) != 0) {
        change.mask |= GUI_SIF_DISABLENOSCROLL;
    }

    uint32_t bar_before = window->style & WS_VSCROLL;
    uint32_t parent = window->parent;

    user32_scroll_change(call, hwnd, GUI_SB_VERT, &change);

    /*
     * A bar that comes or goes changes the box's frame, and the parent behind
     * it is erased at once; one that goes also leaves the parent a WM_PAINT
     * (Q28DLG: ins_tail and list_fill leave none, del0 does).
     */
    window = user32_window(hwnd);
    GuiWindow *behind = user32_window(parent);

    if (window != NULL && behind != NULL && (window->style & WS_VSCROLL) != bar_before &&
        gui_window_shown(&user32_desktop()->windows, window)) {
        bool shown = bar_before == 0;
        RECT owed = behind->update;
        bool owed_erase = behind->update_erase;

        user32_invalidate(behind, window->window, true, false);
        (void) user32_erase(call, parent);
        behind = user32_window(parent);
        if (behind != NULL) {
            behind->update_erase = owed_erase;
            if (shown) {
                behind->update = owed;
            }
        }
    }
}

/* The rows the client shows, its height cut to whole ones unless LBS_NOINTEGRALHEIGHT. */
static void fit(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return;
    }

    int32_t height = client_height(window);
    int32_t item_height = box->list.item_height;

    if ((window->style & LBS_NOINTEGRALHEIGHT) == 0) {
        int32_t whole = gui_listbox_integral_height(height, item_height);

        if (whole != height) {
            RECT placed = window->window;

            placed.bottom -= height - whole;
            user32_place_window(call, hwnd, placed, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            window = user32_window(hwnd);
            box = box_of(hwnd);
            if (window == NULL || box == NULL) {
                return;
            }
            height = client_height(window);
        }
    }
    gui_listbox_set_rows(&box->list, gui_listbox_rows_for(height, item_height));
    update_bar(call, hwnd);
}

static uint32_t on_create(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    for (uint32_t index = 0; window != NULL && index < LISTBOX_CAPACITY; index++) {
        ListBox *box = &boxes[index];

        if (box->hwnd == 0) {
            memset(box, 0, sizeof(*box));
            box->hwnd = hwnd;
            box->owner_pid = window->owner_pid;
            gui_listbox_init(&box->list, LISTBOX_SYSTEM_HEIGHT);
            fit(call, hwnd);
            return 0;
        }
    }

    return 0xFFFFFFFFU;
}

/*
 * A dialog's font makes the rows 13 high, and the box fits itself to them;
 * it also posts itself a WM_SIZE, as Windows 95's does (Q28DLG, modeless:
 * `G SIZE lb size=0,0`).
 */
static uint32_t on_set_font(const GuiCall *call, uint32_t hwnd, uint32_t font, uint32_t redraw)
{
    ListBox *box = box_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (box == NULL || window == NULL) {
        return 0;
    }

    bool dialog_font = font != 0 && (font == gui_gdi_stock(GUI_STOCK_DEFAULT_GUI_FONT) ||
                                     font == gui_gdi_stock(GUI_STOCK_ANSI_VAR_FONT));

    box->font = font;
    box->list.item_height = dialog_font ? LISTBOX_DIALOG_HEIGHT : LISTBOX_SYSTEM_HEIGHT;

    fit(call, hwnd);
    if ((window->style & LBS_NOINTEGRALHEIGHT) == 0) {
        MSG size = {hwnd, WM_SIZE, 0, 0, 0, {0, 0}};

        (void) user32_post(call, &size);
    }
    if (redraw != 0) {
        invalidate(hwnd);
    }

    return 0;
}

/*
 * A new selection drawn: the row that had it and the row that has it, each
 * on its own, or, when the view had to move, the whole view and then the
 * new row (Q28DLG: SETCURSEL 2 then 3 asks twice; End, 11 rows down, three
 * times).
 */
static void show_selection(const GuiCall *call, uint32_t hwnd, int32_t old, int32_t old_top)
{
    const ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return;
    }

    int32_t now = box->list.selection;

    if (box->list.top != old_top) {
        draw_now(call, hwnd, ListDrawWhole, 0);
        update_bar(call, hwnd);
    } else if (old >= 0 && old != now) {
        draw_now(call, hwnd, ListDrawRow, old);
    }
    if (now >= 0 && now != old) {
        draw_now(call, hwnd, ListDrawRow, now);
    }
}

static void select_item(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return;
    }

    int32_t old = box->list.selection;
    int32_t old_top = box->list.top;
    int32_t old_caret = box->list.caret;

    (void) gui_listbox_select(&box->list, index);
    if (old_caret != box->list.caret && old_caret != old && old_caret >= 0) {
        draw_now(call, hwnd, ListDrawRow, old_caret);
    }
    show_selection(call, hwnd, old, old_top);
}

/* A deleted item that held a value: the parent hears of it (Q28DLG, del_sel). */
static void tell_deleted(const GuiCall *call, uint32_t hwnd, int32_t index, uint32_t data)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->parent == 0 || data == 0) {
        return;
    }

    DELETEITEMSTRUCT item = {ODT_LISTBOX, window->id & 0xFFFFU, (uint32_t) index, hwnd, data};

    user32_send_with(call, window->parent, WM_DELETEITEM, window->id & 0xFFFFU, &item, sizeof(item),
                     NULL, NULL);
}

static uint32_t to_result(int32_t value)
{
    return (uint32_t) value;
}

static bool program_text(uint32_t address, char *out, uint32_t *length_out)
{
    if (address == 0) {
        return false;
    }

    user_access_result_t access =
        process_user_string(out, LISTBOX_TEXT_SIZE, (const char *) (uintptr_t) address);

    if (access == UserAccessFault) {
        return false;
    }
    *length_out = (uint32_t) strlen(out);

    return true;
}

static uint32_t on_insert(const GuiCall *call, uint32_t hwnd, int32_t index, uint32_t address)
{
    ListBox *box = box_of(hwnd);
    char text[LISTBOX_TEXT_SIZE];
    uint32_t length = 0;

    if (box == NULL || !program_text(address, text, &length)) {
        return to_result(GUI_LB_ERR);
    }

    int32_t at = gui_listbox_insert(&box->list, index, text, length);

    if (at >= 0) {
        invalidate(hwnd);
        update_bar(call, hwnd);
    }

    return to_result(at);
}

static uint32_t on_delete(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    ListBox *box = box_of(hwnd);
    uint32_t data = 0;

    if (box == NULL) {
        return to_result(GUI_LB_ERR);
    }

    int32_t count = gui_listbox_delete(&box->list, index, &data);

    if (count >= 0) {
        tell_deleted(call, hwnd, index, data);
        invalidate(hwnd);
        update_bar(call, hwnd);
    }

    return to_result(count);
}

static uint32_t on_reset(const GuiCall *call, uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return to_result(GUI_LB_ERR);
    }
    for (int32_t index = 0; index < (int32_t) box->list.count; index++) {
        uint32_t data = (uint32_t) gui_listbox_data(&box->list, index);

        if (data != 0) {
            tell_deleted(call, hwnd, index, data);
            box = box_of(hwnd);
            if (box == NULL) {
                return TRUE;
            }
        }
    }
    gui_listbox_reset(&box->list);
    invalidate(hwnd);
    update_bar(call, hwnd);

    return TRUE;
}

static uint32_t on_get_text(uint32_t hwnd, int32_t index, uint32_t address)
{
    const ListBox *box = box_of(hwnd);
    uint32_t length = 0;
    const char *text = box != NULL ? gui_listbox_text(&box->list, index, &length) : NULL;
    char copy[LISTBOX_TEXT_SIZE + 1];

    if (text == NULL || length > LISTBOX_TEXT_SIZE) {
        return to_result(GUI_LB_ERR);
    }

    memcpy(copy, text, length);
    copy[length] = '\0';

    return process_copy_out((void *) (uintptr_t) address, copy, length + 1) ? length
                                                                            : to_result(GUI_LB_ERR);
}

static uint32_t on_find(uint32_t hwnd, int32_t after, uint32_t address, bool exact)
{
    const ListBox *box = box_of(hwnd);
    char text[LISTBOX_TEXT_SIZE];
    uint32_t length = 0;

    if (box == NULL || !program_text(address, text, &length)) {
        return to_result(GUI_LB_ERR);
    }

    return to_result(gui_listbox_find(&box->list, after, text, length, exact));
}

static uint32_t on_item_rect(uint32_t hwnd, int32_t index, uint32_t address)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL || index < 0 || index >= (int32_t) box->list.count) {
        return to_result(GUI_LB_ERR);
    }

    int32_t top = gui_listbox_item_top(&box->list, index);
    RECT rect = {0, top, window->client.right - window->client.left, top + box->list.item_height};

    return process_copy_out((void *) (uintptr_t) address, &rect, sizeof(rect))
               ? 1U
               : to_result(GUI_LB_ERR);
}

static uint32_t on_set_top(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return to_result(GUI_LB_ERR);
    }

    int32_t old_top = box->list.top;
    int32_t answer = gui_listbox_set_top(&box->list, index);

    if (answer == 0 && box->list.top != old_top) {
        draw_now(call, hwnd, ListDrawWhole, 0);
        update_bar(call, hwnd);
    }

    return to_result(answer);
}

static uint32_t on_paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    if (hdc != 0) {
        draw_in(call, hwnd, hdc, ListDrawWhole, 0);
        user32_end_paint(call, hdc);
    }

    return 0;
}

/*
 * The focus rectangle comes and goes with the focus, drawn over the caret's
 * row as it was, without asking the parent for colours (Q28DLG, list_click:
 * none before LBN_SETFOCUS); the parent is told.
 */
static uint32_t on_focus(const GuiCall *call, uint32_t hwnd, bool gained)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);
    GfxSurface *surface = user32_surface();

    if (window != NULL && box != NULL && surface != NULL && row_shown(box, box->list.caret) &&
        gui_window_shown(&user32_desktop()->windows, window)) {
        GuiRegion visible;

        user32_visible(window, window->client, &visible);
        user32_draw_begin(&visible);
        draw_row(surface, &visible, window, box, box->list.caret, box->fill,
                 gui_system_color(GUI_COLOR_WINDOWTEXT));
        user32_draw_end();
    }
    notify(call, hwnd, gained ? LBN_SETFOCUS : LBN_KILLFOCUS);

    return 0;
}

static int32_t point_y(uint32_t lparam)
{
    return (int32_t) (int16_t) (lparam >> 16);
}

static uint32_t on_button_down(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t took = 0;

    if (window == NULL) {
        return 0;
    }
    if (!focused(hwnd)) {
        user32_set_focus(call, hwnd);
        took = 1;
    }
    window = user32_window(hwnd);
    if (window == NULL) {
        return 0;
    }
    if (window->parent != 0) {
        user32_send(call, window->parent, WM_LBTRACKPOINT, took, lparam, NULL);
    }

    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }

    int32_t index = gui_listbox_item_at(&box->list, point_y(lparam));

    if (index >= 0 && index != box->list.selection) {
        select_item(call, hwnd, index);
    }
    box = box_of(hwnd);
    if (box != NULL) {
        box->tracking = true;
        user32_desktop()->capture = hwnd;
    }

    return 0;
}

static uint32_t on_mouse_move(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL || !box->tracking) {
        return 0;
    }

    int32_t index = gui_listbox_item_at(&box->list, point_y(lparam));

    if (index >= 0 && index != box->list.selection) {
        select_item(call, hwnd, index);
    }

    return 0;
}

static uint32_t on_button_up(const GuiCall *call, uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL || !box->tracking) {
        return 0;
    }

    box->tracking = false;
    if (user32_desktop()->capture == hwnd) {
        user32_release_capture(call);
    }
    notify(call, hwnd, LBN_SELCHANGE);

    return 0;
}

static uint32_t on_key_down(const GuiCall *call, uint32_t hwnd, uint32_t vk)
{
    const ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }

    int32_t target = gui_listbox_key_target(&box->list, vk);

    if (target >= 0 && target != box->list.selection) {
        select_item(call, hwnd, target);
        notify(call, hwnd, LBN_SELCHANGE);
    }

    return 0;
}

/* From Wine's LISTBOX_HandleVScroll (user32/listbox.c), changed November 2026. */
static uint32_t on_vscroll(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    const ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }

    int32_t top = box->list.top;
    int32_t page = box->list.rows > 1 ? box->list.rows - 1 : 1;

    switch (wparam & 0xFFFFU) {
    case GUI_SB_LINEUP:
        top--;
        break;
    case GUI_SB_LINEDOWN:
        top++;
        break;
    case GUI_SB_PAGEUP:
        top -= page;
        break;
    case GUI_SB_PAGEDOWN:
        top += page;
        break;
    case GUI_SB_THUMBTRACK:
    case GUI_SB_THUMBPOSITION:
        top = (int32_t) (int16_t) (wparam >> 16);
        break;
    case GUI_SB_TOP:
        top = 0;
        break;
    case GUI_SB_BOTTOM:
        top = (int32_t) box->list.count;
        break;
    default:
        return 0;
    }

    int32_t last = (int32_t) box->list.count - box->list.rows;

    if (top > last) {
        top = last;
    }
    if (top < 0) {
        top = 0;
    }
    if (top != box->list.top) {
        (void) on_set_top(call, hwnd, top);
    }

    return 0;
}

uint32_t user32_listbox_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                  uint32_t wparam, uint32_t lparam)
{
    const ListBox *box = box_of(hwnd);

    switch (message) {
    case WM_CREATE:
        return on_create(call, hwnd);
    case WM_NCDESTROY:
        user32_listbox_forget(hwnd);
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case WM_SETFONT:
        return on_set_font(call, hwnd, wparam, lparam);
    case WM_GETFONT:
        return box != NULL ? box->font : 0;
    case WM_SETREDRAW:
        /* A box keeps drawing as it changes (PROVISIONAL); it never hides for it. */
        return 0;
    case WM_SIZE:
        fit(call, hwnd);
        return 0;
    case WM_PAINT:
        return on_paint(call, hwnd);
    case WM_ERASEBKGND:
        return TRUE;
    case WM_GETDLGCODE:
        return LISTBOX_DLGCODE;
    case WM_SETFOCUS:
        return on_focus(call, hwnd, true);
    case WM_KILLFOCUS:
        return on_focus(call, hwnd, false);
    case WM_LBUTTONDOWN:
        return on_button_down(call, hwnd, lparam);
    case WM_MOUSEMOVE:
        return on_mouse_move(call, hwnd, lparam);
    case WM_LBUTTONUP:
        return on_button_up(call, hwnd);
    case WM_LBUTTONDBLCLK:
        notify(call, hwnd, LBN_DBLCLK);
        return 0;
    case WM_KEYDOWN:
        return on_key_down(call, hwnd, wparam);
    case WM_VSCROLL:
        return on_vscroll(call, hwnd, wparam);
    case LB_ADDSTRING:
        return on_insert(call, hwnd, -1, lparam);
    case LB_INSERTSTRING:
        return on_insert(call, hwnd, (int32_t) wparam, lparam);
    case LB_DELETESTRING:
        return on_delete(call, hwnd, (int32_t) wparam);
    case LB_RESETCONTENT:
        return on_reset(call, hwnd);
    case LB_SETCURSEL: {
        ListBox *list_box = box_of(hwnd);

        if (list_box == NULL) {
            return to_result(GUI_LB_ERR);
        }

        int32_t old = list_box->list.selection;
        int32_t old_top = list_box->list.top;
        int32_t answer = gui_listbox_select(&list_box->list, (int32_t) wparam);

        show_selection(call, hwnd, old, old_top);
        return to_result(answer);
    }
    case LB_GETCURSEL:
        return box != NULL ? to_result(box->list.selection) : to_result(GUI_LB_ERR);
    case LB_GETTEXT:
        return on_get_text(hwnd, (int32_t) wparam, lparam);
    case LB_GETTEXTLEN:
        return box != NULL ? to_result(gui_listbox_text_length(&box->list, (int32_t) wparam))
                           : to_result(GUI_LB_ERR);
    case LB_GETCOUNT:
        return box != NULL ? box->list.count : 0;
    case LB_GETTOPINDEX:
        return box != NULL ? to_result(box->list.top) : 0;
    case LB_FINDSTRING:
        return on_find(hwnd, (int32_t) wparam, lparam, false);
    case LB_FINDSTRINGEXACT:
        return on_find(hwnd, (int32_t) wparam, lparam, true);
    case LB_SETTOPINDEX:
        return on_set_top(call, hwnd, (int32_t) wparam);
    case LB_GETITEMRECT:
        return on_item_rect(hwnd, (int32_t) wparam, lparam);
    case LB_GETITEMDATA:
        return box != NULL ? to_result(gui_listbox_data(&box->list, (int32_t) wparam))
                           : to_result(GUI_LB_ERR);
    case LB_SETITEMDATA: {
        ListBox *list_box = box_of(hwnd);

        return list_box != NULL
                   ? to_result(gui_listbox_set_data(&list_box->list, (int32_t) wparam, lparam))
                   : to_result(GUI_LB_ERR);
    }
    case LB_GETCARETINDEX:
        return box != NULL ? to_result(box->list.caret) : 0;
    case LB_GETITEMHEIGHT:
        return box != NULL ? (uint32_t) box->list.item_height : 0;
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
