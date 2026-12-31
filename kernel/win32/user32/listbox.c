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

#include "gui_combo.h"
#include "gui_gdi.h"
#include "gui_listbox.h"
#include "gui_paint.h"
#include "gui_scrollbar.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "user32_internal.h"

/*
 * The LISTBOX system class: the Calculator's Statistics box keeps its
 * numbers in one (ADR-128), and a box may hold several selected items
 * (LBS_MULTIPLESEL, LBS_EXTENDEDSEL; ADR-151). Its items and view are
 * gui_listbox's; what it sends its parent, and how often it asks for its
 * colours, are Windows 95's (Q28DLG, Q38LBOX):
 *
 * - adding, inserting and deleting only invalidate; a selection drawn by a
 *   message is drawn at once, an item at a time, each asking
 *   WM_CTLCOLORLISTBOX once, and a scroll paints the whole view, its erase
 *   asking once and its paint once more;
 * - in a box of several selected items a press or a key draws each row
 *   whose selection changed, asking once for each, and moves the caret's
 *   dots by inverting them, asking nothing; LB_SETSEL and its kin only
 *   invalidate;
 * - LBS_MULTICOLUMN lays items down a column, then on, a horizontal bar
 *   moving a column at a time; LB_SETHORIZONTALEXTENT gives any other box a
 *   horizontal bar over that width; a box shows only the bars its style
 *   asked for;
 * - LBS_WANTKEYBOARDINPUT asks the parent about every key first
 *   (WM_VKEYTOITEM);
 * - a character picks the first item from the top that starts with it
 *   (Q46PROV, ta; Q38LBOX, s_letter), where a combo box's list goes on from
 *   its caret;
 * - a press takes the focus (LBN_SETFOCUS), tells the parent
 *   WM_LBTRACKPOINT, selects and holds the pointer; the release sends
 *   LBN_SELCHANGE; a double-click only LBN_DBLCLK;
 * - the arrows, PgUp, PgDn, Home and End move the selection, LBN_SELCHANGE;
 * - deleting an item that holds a value tells the parent WM_DELETEITEM, and
 *   emptying the box or destroying it tells it of each, from the last;
 * - an owner-drawn box (LBS_OWNERDRAWFIXED, LBS_OWNERDRAWVARIABLE; ADR-152)
 *   asks its parent the rows' heights (WM_MEASUREITEM), the order of items
 *   kept as values (WM_COMPAREITEM) and every row's picture (WM_DRAWITEM),
 *   in Windows 95's order: a selection drawn asks WM_CTLCOLORLISTBOX first,
 *   the focus alone does not (Q39ODRAW);
 * - the bar is hidden while every item fits, unless LBS_DISABLENOSCROLL;
 * - the height is cut to whole items, reckoned in the font it has when it
 *   is made, and again when WM_SETFONT changes it; a box cut to whole items,
 *   a combo box's list too, posts itself a WM_SIZE when it is made (Q28DLG: a
 *   box made 81 pixels tall in the system font kept 4 rows, 4 x 13 once the
 *   dialog's font came; `G SIZE lb size=0,0`; Q38LBOX, settle: one for each
 *   box but the one with LBS_NOINTEGRALHEIGHT; Q39ODRAW, settle: the combo
 *   box's list's; Q33COMBO: three in dlg, none in mstruct, whose boxes were
 *   destroyed before their posts were read).
 *
 * Items are drawn in the box's font, and a row is as high as it is: 16 for
 * the System font, 13 for MS Sans Serif 8, 20 for MS Sans Serif -16 (Q35FONT
 * ctlm).
 *
 * A box's items live in two frames of their own, taken when it is made and
 * given back when it goes, so that the boxes alive at once, a combo box's
 * lists among them, cost the kernel's image nothing (ADR-138). Sixty-four
 * are kept: seventeen folder windows hold an address box each (SHOTSV5).
 */

#define LISTBOX_CAPACITY 64U
#define LISTBOX_TEXT_SIZE 256U
/* Where an item's text starts in its row (PROVISIONAL: Q28DLG's font decides). */
#define LISTBOX_TEXT_X 2

#define LBS_NOTIFY 0x0001U
#define LBS_SORT 0x0002U
#define LBS_NOINTEGRALHEIGHT 0x0100U
#define LBS_WANTKEYBOARDINPUT 0x0400U
#define LBS_COMBOBOX 0x8000U
#define LBS_DISABLENOSCROLL 0x1000U
#define LBS_USETABSTOPS 0x0080U

#define LB_ADDSTRING 0x0180U
#define LB_INSERTSTRING 0x0181U
#define LB_DELETESTRING 0x0182U
#define LB_RESETCONTENT 0x0184U
#define LB_SETCURSEL 0x0186U
#define LB_GETCURSEL 0x0188U
#define LB_GETTEXT 0x0189U
#define LB_GETTEXTLEN 0x018AU
#define LB_GETCOUNT 0x018BU
#define LB_SELECTSTRING 0x018CU
#define LB_GETTOPINDEX 0x018EU
#define LB_FINDSTRING 0x018FU
#define LB_SETTOPINDEX 0x0197U
#define LB_GETITEMRECT 0x0198U
#define LB_GETITEMDATA 0x0199U
#define LB_SETITEMDATA 0x019AU
#define LB_SETCARETINDEX 0x019EU
#define LB_GETCARETINDEX 0x019FU
#define LB_SETITEMHEIGHT 0x01A0U
#define LB_GETITEMHEIGHT 0x01A1U
#define LB_FINDSTRINGEXACT 0x01A2U
#define LB_SELITEMRANGEEX 0x0183U
#define LB_SETSEL 0x0185U
#define LB_GETSEL 0x0187U
#define LB_GETSELCOUNT 0x0190U
#define LB_GETSELITEMS 0x0191U
#define LB_SELITEMRANGE 0x019BU
#define LB_SETANCHORINDEX 0x019CU
#define LB_GETANCHORINDEX 0x019DU
#define LB_GETHORIZONTALEXTENT 0x0193U
#define LB_SETHORIZONTALEXTENT 0x0194U
#define LB_SETCOLUMNWIDTH 0x0195U
#define LB_SETCOUNT 0x01A7U
#define LB_INITSTORAGE 0x01A8U
#define LB_ITEMFROMPOINT 0x01A9U
#define LB_SETTABSTOPS 0x0192U

/* The most stops LB_SETTABSTOPS keeps; a longer list is refused (PROVISIONAL). */
#define LISTBOX_TAB_LIMIT 16U

/* The locale WM_COMPAREITEM names (PROVISIONAL: Q39ODRAW does not print it; US English). */
#define LISTBOX_LOCALE 0x0409U

/* A column is fifteen of the System font's average characters wide until LB_SETCOLUMNWIDTH. */
#define LISTBOX_COLUMN_CHARACTERS 15

#define VK_F8 0x77U

#define LBN_SELCHANGE 1U
#define LBN_DBLCLK 2U
#define LBN_SETFOCUS 4U
#define LBN_KILLFOCUS 5U

#define WM_SETFONT 0x0030U
#define WM_GETFONT 0x0031U
#define WM_LBTRACKPOINT 0x0131U
#define MA_NOACTIVATE 3U
#define HTVSCROLL 7U
/* The tallest item LB_SETITEMHEIGHT takes. */
#define LISTBOX_MAX_ITEM_HEIGHT 255

#define LISTBOX_DLGCODE (DLGC_WANTARROWS | DLGC_WANTCHARS)

/*
 * Characters typed closer together than this make one start to look for
 * (PROVISIONAL: two seconds at 100 ticks a second; Q33COMBO's letters
 * milliseconds apart run together, three seconds apart they do not).
 */
#define LISTBOX_TYPED_TICKS 200U
#define LISTBOX_TYPED_SIZE 32U

typedef struct ListBox
{
    /* 0 while the slot is free. */
    uint32_t hwnd;
    uint32_t owner_pid;
    /* A press holds the pointer, and its release tells the parent. */
    bool tracking;
    /* A combo box's dropped list follows the pointer, holding the capture, until told to stop. */
    bool following;
    /* The selection it had when it started to follow, which it goes back to when told to stop
     * unchosen. */
    int32_t followed_from;
    /* A combo box's list shows its caret while the combo box has the focus (0x1A3 to 0x1A4). */
    bool caret_shown;
    /* Inside its own WM_PAINT, whose erase asks for the brush it fills with. */
    bool painting;
    /*
     * WM_SETREDRAW turned drawing off: nothing is drawn at once, and turning
     * it back on invalidates the box when something went undrawn meanwhile,
     * as NT's list box does (Q93OPEN nav: COMMDLG refills its folders with no
     * row drawn before its LBSELCHSTRING, every row at the next paint).
     */
    bool redraw_off;
    bool redraw_owed;
    /* WS_VSCROLL and WS_HSCROLL as it was made: the only bars it ever shows. */
    uint32_t bars;
    /* Its owner draws its items: LBS_OWNERDRAWFIXED or LBS_OWNERDRAWVARIABLE. */
    bool owner_drawn;
    /* The characters typed close together, the start of an item looked for, and when the last came.
     */
    char typed[LISTBOX_TYPED_SIZE];
    uint32_t typed_length;
    uint32_t typed_tick;
    /* The background the parent last named, for the focus rectangle, which asks for none. */
    GfxColor fill;
    /* The items and the memory they lie in, which grows with them. */
    PhysAllocator *allocator;
    PhysRange range;
    GuiListBox *list;
    GuiListBox model;
    /* A combo box's list: the combo box it tells, and which tells its own parent; else 0. */
    uint32_t combo;
    /* LB_SETTABSTOPS' stops, in quarters of the face's average width. */
    int32_t tabs[LISTBOX_TAB_LIMIT];
    uint32_t tab_count;
} ListBox;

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

/* What a box is made with: two frames for both. */
#define LISTBOX_ITEMS_FIRST 128U
#define LISTBOX_TEXT_FIRST 6144U

/* Memory for so many items and so much text, in the place of what the box has. */
static bool take_room(ListBox *box, uint32_t items, uint32_t text)
{
    PhysRange range;

    if (phys_allocate_aligned_range(box->allocator, items * sizeof(GuiListBoxItem) + text,
                                    PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }

    GuiListBoxItem *taken = phys_to_virt(range.base);

    gui_listbox_give(box->list, taken, items, (char *) &taken[items], text);
    if (box->range.size != 0) {
        phys_release_range(box->allocator, box->range);
    }
    box->range = range;

    return true;
}

/*
 * Memory for one more item, twice as much of what runs out. With none left
 * the item is LB_ERRSPACE, as one past the most a box takes is.
 */
static void make_room_for(ListBox *box, uint32_t length)
{
    const GuiListBox *list = box->list;

    if (gui_listbox_holds(list, length) || list->count >= GUI_LISTBOX_ITEMS_MOST) {
        return;
    }

    uint32_t items = list->items_held;
    uint32_t text = list->text_held;

    if (list->count == items) {
        items *= 2U;
    }
    while (length > text - list->text_used) {
        text *= 2U;
    }
    (void) take_room(box, items, text);
}

static void release(ListBox *box)
{
    phys_release_range(box->allocator, box->range);
    memset(box, 0, sizeof(*box));
}

void user32_listbox_forget(uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box != NULL) {
        release(box);
    }
}

void user32_listbox_release_owner(uint32_t pid)
{
    for (uint32_t index = 0; index < LISTBOX_CAPACITY; index++) {
        if (boxes[index].hwnd != 0 && boxes[index].owner_pid == pid) {
            release(&boxes[index]);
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

/* Who hears from the box: its combo box when it is one's list, else its parent. */
static uint32_t told(const GuiWindow *window)
{
    const ListBox *box = box_of(window->hwnd);

    return box != NULL && box->combo != 0 ? box->combo : window->parent;
}

void user32_listbox_attach(uint32_t hwnd, uint32_t combo)
{
    ListBox *box = box_of(hwnd);

    if (box != NULL) {
        box->combo = combo;
    }
}

int32_t user32_listbox_selection(uint32_t hwnd)
{
    const ListBox *box = box_of(hwnd);

    return box != NULL ? box->list->selection : GUI_LB_ERR;
}

uint32_t user32_listbox_count(uint32_t hwnd)
{
    const ListBox *box = box_of(hwnd);

    return box != NULL ? box->list->count : 0;
}

uint32_t user32_listbox_item_data(uint32_t hwnd, int32_t index)
{
    const ListBox *box = box_of(hwnd);

    return box != NULL ? (uint32_t) gui_listbox_data(box->list, index) : 0xFFFFFFFFU;
}

void user32_listbox_set_row_height(uint32_t hwnd, int32_t height)
{
    ListBox *box = box_of(hwnd);

    if (box != NULL) {
        (void) gui_listbox_set_item_height(box->list, 0, height);
    }
}

int32_t user32_listbox_item_height(uint32_t hwnd)
{
    const ListBox *box = box_of(hwnd);

    return box != NULL ? box->list->item_height : 0;
}

bool user32_listbox_item_text(uint32_t hwnd, int32_t index, char *out, uint32_t size)
{
    const ListBox *box = box_of(hwnd);
    uint32_t length = 0;
    const char *text = box != NULL ? gui_listbox_text(box->list, index, &length) : NULL;

    if (text == NULL || size == 0) {
        return false;
    }
    if (length > size - 1) {
        length = size - 1;
    }
    memcpy(out, text, length);
    out[length] = '\0';

    return true;
}

static bool in_combo(uint32_t hwnd)
{
    const ListBox *box = box_of(hwnd);

    return box != NULL && box->combo != 0;
}

static uint32_t box_combo(uint32_t hwnd)
{
    const ListBox *box = box_of(hwnd);

    return box != NULL ? box->combo : 0;
}

static void notify(const GuiCall *call, uint32_t hwnd, uint32_t code)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && told(window) != 0 && (window->style & LBS_NOTIFY) != 0) {
        user32_send(call, told(window), WM_COMMAND, (window->id & 0xFFFFU) | (code << 16), hwnd,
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

    user32_dc_select_window_font(hdc, window);
    if (window != NULL && told(window) != 0) {
        user32_send(call, told(window), WM_CTLCOLORLISTBOX, hdc, hwnd, &brush);
    }
    if (!user32_brush_color(gui_dc_find(&user32_desktop()->dcs, hdc), brush, &fill)) {
        fill = gui_system_color(GUI_COLOR_WINDOW);
    }

    return fill;
}

/*
 * The dotted focus rectangle round a row: dots where x+y counted from the
 * client's corner is odd, as DrawFocusRect places them (Q30DRAW), navy
 * inverted over a selected row (Q28DLG, focused; Q33COMBO, ll_l); its
 * colour over a row that is not selected is PROVISIONAL.
 */
static void draw_focus(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                       RECT row, bool selected)
{
    GfxColor color = selected ? GFX_RGB(0xFF, 0xFF, 0x7F) : GFX_RGB(0x00, 0x00, 0x00);

    for (int32_t y = row.top; y < row.bottom; y++) {
        for (int32_t x = row.left; x < row.right; x++) {
            bool edge = y == row.top || y == row.bottom - 1 || x == row.left || x == row.right - 1;

            if (edge && ((x - window->client.left) + (y - window->client.top)) % 2 == 1) {
                RECT dot = {x, y, x + 1, y + 1};

                gui_paint_fill(surface, clip, dot, color);
            }
        }
    }
}

/*
 * A row's text. An LBS_USETABSTOPS box sends each tab's run to the next stop,
 * counted from the text's start: LB_SETTABSTOPS' in quarters of the face's
 * average width, one every 32 until it is sent (Win32's documentation;
 * PROVISIONAL: Q100TABS). Without the style a tab is a character as any.
 */
static void draw_row_text(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                          const ListBox *box, int32_t x, int32_t y, const GfxFace *face,
                          const char *text, uint32_t length, GfxColor color,
                          const GfxColor *background)
{
    LONG stops[LISTBOX_TAB_LIMIT];
    int32_t average = gfx_face_average(face);
    int32_t offset = 0;
    uint32_t start = 0;

    if ((window->style & LBS_USETABSTOPS) == 0) {
        gui_paint_text(surface, clip, x, y, face, text, length, color, background);
        return;
    }
    for (uint32_t index = 0; index < box->tab_count; index++) {
        stops[index] = box->tabs[index] * average / 4;
    }
    for (uint32_t index = 0; index <= length; index++) {
        if (index != length && text[index] != '\t') {
            continue;
        }
        if (index > start) {
            gui_paint_text(surface, clip, x + offset, y, face, text + start, index - start, color,
                           background);
        }
        offset += gfx_text_width(face, text + start, index - start, NULL);
        if (index != length) {
            offset = user32_next_text_tab(offset, stops, box->tab_count, average);
        }
        start = index + 1;
    }
}

/* One row, on the screen: highlighted when selected, framed when it has the caret and focus. */
static void draw_row(GfxSurface *surface, const GuiRegion *clip, const GuiWindow *window,
                     const ListBox *box, int32_t index, GfxColor fill, GfxColor text_color)
{
    const GuiListBox *list = box->list;
    RECT item = gui_listbox_item_rect(list, index);
    RECT row = {window->client.left + item.left, window->client.top + item.top,
                window->client.left + item.right, window->client.top + item.bottom};
    uint32_t length = 0;
    const char *text = gui_listbox_text(list, index, &length);
    bool selected = gui_listbox_is_selected(list, index);
    GfxColor background = selected ? gui_system_color(GUI_COLOR_HIGHLIGHT) : fill;
    GfxFace face = user32_window_face(window);

    gui_paint_fill(surface, clip, row, background);
    if (text != NULL) {
        draw_row_text(surface, clip, window, box, row.left + LISTBOX_TEXT_X - list->left, row.top,
                      &face, text, length,
                      selected ? gui_system_color(GUI_COLOR_HIGHLIGHTTEXT) : text_color,
                      &background);
    }
    if ((focused(window->hwnd) || box->caret_shown) && index == list->caret) {
        draw_focus(surface, clip, window, row, selected);
    }
}

typedef enum
{
    ListDrawRow,
    /* The whole view from WM_PAINT, whose erase asked already. */
    ListDrawWhole
} list_draw_t;

/* Who an owner-drawn box asks, and as what. */
typedef struct ListOwner
{
    uint32_t owner;
    uint32_t type;
    uint32_t id;
    uint32_t item_window;
} ListOwner;

static ListOwner owner_of(const GuiWindow *window)
{
    ListOwner owner = {told(window), ODT_LISTBOX, window->id & 0xFFFFU, window->hwnd};

    return owner;
}

/* A row's state as its owner is told it: selected, and the focus on the caret's row. */
static uint32_t item_state(const ListBox *box, const GuiWindow *window, int32_t index)
{
    uint32_t state = gui_listbox_is_selected(box->list, index) ? ODS_SELECTED : 0U;

    if (index == box->list->caret && (focused(window->hwnd) || box->caret_shown)) {
        state |= ODS_FOCUS;
    }
    if ((window->style & WS_DISABLED) != 0) {
        state |= ODS_DISABLED;
    }

    return state;
}

/* One WM_DRAWITEM, in @p hdc, the row's rectangle in the box's client. */
static void send_draw(const GuiCall *call, uint32_t hwnd, uint32_t hdc, int32_t index,
                      uint32_t action, uint32_t state)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return;
    }

    ListOwner owner = owner_of(window);
    DRAWITEMSTRUCT item = {owner.type,
                           owner.id,
                           (uint32_t) index,
                           action,
                           state,
                           owner.item_window,
                           hdc,
                           gui_listbox_item_rect(box->list, index),
                           (uint32_t) gui_listbox_data(box->list, index)};

    user32_draw_item(call, owner.owner, &item);
}

/* The whole columns the client shows, at least one. */
static int32_t whole_columns(const GuiListBox *list)
{
    int32_t shown = list->column_width > 0 ? list->width / list->column_width : 1;

    return shown > 0 ? shown : 1;
}

/* One past the last item a view draws: a part row or a part column included. */
static int32_t view_end(const GuiListBox *list)
{
    int32_t end;

    if (list->columns) {
        int32_t columns = (list->width + list->column_width - 1) / list->column_width;

        end = list->top + list->rows * (columns > 0 ? columns : 1);
    } else {
        end = list->top;
        while (end < (int32_t) list->count && gui_listbox_item_rect(list, end).top < list->height) {
            end++;
        }
    }

    return end < (int32_t) list->count ? end : (int32_t) list->count;
}

/*
 * The whole view (the client in the parent's colours, then each row shown)
 * or one row, each asking once. A paint's erase asks first, so a view
 * painted asks twice in all (Q33COMBO, dlg and btn_click; Q38LBOX, a_api
 * and e_homeend: ERASEBKGND asks inside, PAINT asks after).
 */
/* A row is drawn on its own when any of it shows, a part row or a part column too. */
static bool row_shown(const ListBox *box, int32_t index)
{
    const GuiListBox *list = box->list;

    if (index < 0 || index >= (int32_t) list->count) {
        return false;
    }

    RECT item = gui_listbox_item_rect(list, index);

    return item.left < list->width && item.right > 0 && item.top < list->height && item.bottom > 0;
}

static void draw_in(const GuiCall *call, uint32_t hwnd, uint32_t hdc, list_draw_t what,
                    int32_t index)
{
    const ListBox *shown = box_of(hwnd);

    if (shown == NULL || (what == ListDrawRow && !row_shown(shown, index))) {
        return;
    }

    /*
     * An owner-drawn box shows its focus apart from its rows: off before the
     * paint asks for the colours, on after the last row (Q39ODRAW, cf_drop:
     * the dropped list's G PAINT).
     */
    bool focus_apart = what == ListDrawWhole && shown->owner_drawn &&
                       row_shown(shown, shown->list->caret) &&
                       (focused(hwnd) || shown->caret_shown);

    if (focus_apart) {
        uint32_t state =
            gui_listbox_is_selected(shown->list, shown->list->caret) ? ODS_SELECTED : 0U;

        send_draw(call, hwnd, hdc, shown->list->caret, ODA_FOCUS, state);
        shown = box_of(hwnd);
        if (shown == NULL) {
            return;
        }
    }

    GfxColor fill = ask_colours(call, hwnd, hdc);

    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || box == NULL || dc == NULL || surface == NULL) {
        return;
    }

    const GuiListBox *list = box->list;
    GuiRegion visible;

    box->fill = fill;
    user32_visible(window, dc->clip, &visible);
    gui_region_intersect(&visible, window->client);
    user32_draw_begin(&visible);
    if (what == ListDrawWhole && box->owner_drawn) {
        user32_fill_through(surface, dc, &visible, window->client, fill);
    } else if (what == ListDrawWhole) {
        gui_paint_fill(surface, &visible, window->client, fill);
        for (int32_t at = list->top; at < view_end(list); at++) {
            draw_row(surface, &visible, window, box, at, fill, dc->text_color);
        }
    } else if (!box->owner_drawn) {
        draw_row(surface, &visible, window, box, index, fill, dc->text_color);
    }
    user32_draw_end();

    /* The owner draws each row shown, every one whole (Q39ODRAW, lf_fill: five, after two asks). */
    if (!box->owner_drawn) {
        return;
    }
    if (what == ListDrawWhole) {
        int32_t end = view_end(list);

        for (int32_t at = list->top; at < end; at++) {
            box = box_of(hwnd);
            window = user32_window(hwnd);
            if (box == NULL || window == NULL) {
                return;
            }
            send_draw(call, hwnd, hdc, at, ODA_DRAWENTIRE,
                      item_state(box, window, at) & ~(focus_apart ? ODS_FOCUS : 0U));
        }
        box = box_of(hwnd);
        if (focus_apart && box != NULL) {
            uint32_t state =
                gui_listbox_is_selected(box->list, box->list->caret) ? ODS_SELECTED : 0U;

            send_draw(call, hwnd, hdc, box->list->caret, ODA_FOCUS, state | ODS_FOCUS);
        }
    } else {
        send_draw(call, hwnd, hdc, index, ODA_SELECT, item_state(box, window, index));
    }
}

/* Drawing at once is held back, and owed, while WM_SETREDRAW has it off. */
static bool drawing_held(uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL || !box->redraw_off) {
        return false;
    }
    box->redraw_owed = true;

    return true;
}

static void draw_now(const GuiCall *call, uint32_t hwnd, list_draw_t what, int32_t index)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || drawing_held(hwnd) ||
        !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    uint32_t hdc = user32_control_dc(call, hwnd);

    if (hdc != 0) {
        draw_in(call, hwnd, hdc, what, index);
        user32_end_paint(call, hdc);
    }
}

static void repaint_now(const GuiCall *call, uint32_t hwnd);
static void update_bar(const GuiCall *call, uint32_t hwnd);
static void invert_focus(const GuiCall *call, uint32_t hwnd, int32_t index);

/*
 * One row of an owner-drawn box drawn now: its selection asks for the
 * colours first, its focus does not (Q39ODRAW, lf_keys).
 */
static void owner_row(const GuiCall *call, uint32_t hwnd, int32_t index, uint32_t action,
                      uint32_t state)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL || !row_shown(box, index) || drawing_held(hwnd) ||
        !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    uint32_t hdc = user32_window_dc(call, hwnd);

    if (hdc == 0) {
        return;
    }
    if (action == ODA_SELECT) {
        (void) ask_colours(call, hwnd, hdc);
    }
    send_draw(call, hwnd, hdc, index, action, state);
    user32_end_paint(call, hdc);
}

/* The caret's focus drawn on or off its row, while the box shows its focus. */
static void owner_focus(const GuiCall *call, uint32_t hwnd, int32_t index, bool on)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL || index < 0 || (!focused(hwnd) && !box->caret_shown)) {
        return;
    }

    uint32_t state = gui_listbox_is_selected(box->list, index) ? ODS_SELECTED : 0U;

    owner_row(call, hwnd, index, ODA_FOCUS, on ? state | ODS_FOCUS : state);
}

/*
 * An owner-drawn box's selection moved to @p target, drawn in Windows 95's
 * order: the focus off the old caret; for a key, the focus on the new one
 * and off it again; the old selection drawn off and the new one on, each
 * asking for the colours, even when it did not move; the focus on (Q39ODRAW:
 * lf_keys and lv_char2 by keys, lf_click2 by a press).
 */
static void owner_move(const GuiCall *call, uint32_t hwnd, int32_t target, bool keyed)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return;
    }

    int32_t caret = box->list->caret;
    int32_t old = box->list->selection;
    int32_t old_top = box->list->top;

    owner_focus(call, hwnd, caret, false);
    box = box_of(hwnd);
    if (box == NULL) {
        return;
    }
    (void) gui_listbox_select(box->list, target);
    box->list->anchor = target;
    if (box->list->top != old_top) {
        /* The view moved: painted whole (PROVISIONAL: no owner-drawn box of Q39ODRAW scrolls). */
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
        return;
    }
    if (keyed) {
        box->list->selection = old;
        owner_focus(call, hwnd, target, true);
        owner_focus(call, hwnd, target, false);
        box = box_of(hwnd);
        if (box == NULL) {
            return;
        }
        box->list->selection = target;
    }
    if (old >= 0 && old != target) {
        owner_row(call, hwnd, old, ODA_SELECT, 0);
    }
    owner_row(call, hwnd, target, ODA_SELECT, ODS_SELECTED);
    owner_focus(call, hwnd, target, true);
}

static void invalidate(uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        user32_invalidate(window, window->client, true, false);
    }
}

/*
 * The whole view again after it moved: invalidated and painted at once, as
 * UpdateWindow paints, so it erases first (Q33COMBO, bar_click: VSCROLL,
 * then PAINT and ERASEBKGND inside it; Q38LBOX, e_homeend).
 */
static void repaint_now(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || drawing_held(hwnd) ||
        !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }
    user32_invalidate_client(window, window->client, true, false);
    user32_send(call, hwnd, WM_PAINT, 0, 0, NULL);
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

    uint32_t mask = GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS;
    int32_t max = 0;
    int32_t page = 1;
    int32_t pos = 0;

    if ((window->style & LBS_DISABLENOSCROLL) != 0) {
        mask |= GUI_SIF_DISABLENOSCROLL;
    }

    bool columns = box->list->columns;

    /* An LBS_MULTICOLUMN box scrolls across only. */
    if ((box->bars & WS_VSCROLL) != 0) {
        if (!columns) {
            (void) gui_listbox_bar(box->list, &max, &page, &pos);
        }

        GuiScrollChange change = {mask, 0, max, (uint32_t) page, pos};

        user32_scroll_change(call, hwnd, GUI_SB_VERT, &change);
    }
    box = box_of(hwnd);
    if (box != NULL && (box->bars & WS_HSCROLL) != 0) {
        if (columns) {
            (void) gui_listbox_column_bar(box->list, &max, &page, &pos);
        } else {
            (void) gui_listbox_extent_bar(box->list, &max, &page, &pos);
        }

        GuiScrollChange change = {mask, 0, max, (uint32_t) page, pos};

        user32_scroll_change(call, hwnd, GUI_SB_HORZ, &change);
    }

    /*
     * A bar that comes or goes changes the box's frame, which erases the
     * parent behind it at once and leaves the box its paint (the placement's
     * in-place frame change). PROVISIONAL: in a window that is not a dialog,
     * one that comes leaves a WM_PAINT too (Q38LBOX, n_geom; Q39ODRAW,
     * lf_fill), which nothing here explains yet.
     */
}

/*
 * Whether the box keeps to whole rows: not with LBS_NOINTEGRALHEIGHT, nor
 * where each row has a height of its own (LBS_OWNERDRAWVARIABLE), which the
 * SDK says enforces that style.
 */
static bool whole_rows(const GuiWindow *window)
{
    return (window->style & (LBS_NOINTEGRALHEIGHT | GUI_LBS_OWNERDRAWVARIABLE)) == 0;
}

/*
 * What a height is cut to: whole rows and the box's edges. In a program for
 * Windows 3.x the edges count as room for rows (Q121LBX, Q132LBH), so that a
 * box can come out higher than it was asked for; but one that its rows fill as
 * it is stays so, however low they are (Q121LBL). @p spare is what of the
 * height is no such room.
 */
static int32_t cut_height(const GuiWindow *window, int32_t height, int32_t spare,
                          int32_t item_height)
{
    int32_t edges = window->window.bottom - window->window.top - client_height(window);
    int32_t room = height - edges;

    if (window->before_95 && item_height > 0 && room % item_height != 0) {
        room = height - spare;
    }

    return edges + gui_listbox_integral_height(room > 0 ? room : 0, item_height);
}

int32_t user32_listbox_cut_height(uint32_t hwnd, int32_t height)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL || !whole_rows(window)) {
        return height;
    }

    return cut_height(window, height, 0, box->list->item_height);
}

/*
 * How much higher a box of a program for Windows 3.x stands than Windows 95
 * has it: a dialog here gives it a client edge for its border, 4 pixels and
 * not 2 (create_controls).
 */
static int32_t edge_over_border(const GuiWindow *window)
{
    if (window == NULL || !window->before_95 || (window->ex_style & WS_EX_CLIENTEDGE) == 0) {
        return 0;
    }

    const GuiWindow *parent = gui_window_parent(&user32_desktop()->windows, window);

    return parent != NULL && parent->dialog_base_x != 0 ? 2 : 0;
}

/*
 * The rows the client shows, its height cut to whole ones where the box
 * keeps to them, unless @p cut is false. A combo box's list is
 * cut only when it is made and from the WM_SIZE it posts itself, not as its
 * combo box places it, and is painted again when that cuts it (Q33COMBO,
 * dlg: cs's list placed 80 high with the dialog's font, cut to 69 at its
 * `G SIZE`, then `G PAINT`). @p spare is how much of the box's own height is
 * no room for rows.
 */
static void fit(const GuiCall *call, uint32_t hwnd, bool cut, int32_t spare)
{
    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return;
    }

    int32_t height = client_height(window);
    int32_t item_height = box->list->item_height;

    if (cut && whole_rows(window)) {
        int32_t tall = window->window.bottom - window->window.top;
        int32_t whole = cut_height(window, tall, spare, item_height);

        if (whole != tall) {
            RECT placed = window->window;

            placed.bottom += whole - tall;
            /* A combo box's list repaints itself alone: what it uncovers stays as it is. */
            uint32_t redraw = box->combo != 0 ? SWP_NOREDRAW : 0;

            user32_place_window(call, hwnd, placed,
                                SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | redraw);
            window = user32_window(hwnd);
            box = box_of(hwnd);
            if (window == NULL || box == NULL) {
                return;
            }
            /* Painted again without an erase: one WM_CTLCOLORLISTBOX (Q33COMBO, dlg). */
            if (box->combo != 0) {
                user32_invalidate(user32_window(hwnd), window->client, false, false);
            }
            height = client_height(window);
        }
    }
    gui_listbox_set_view(box->list, window->client.right - window->client.left, height);
    update_bar(call, hwnd);
}

/*
 * An LBS_OWNERDRAWFIXED box asks once, as it is made, how high its rows are,
 * before its parent hears it was made; the answer is every row's height
 * (Q39ODRAW, create: 16 asked, 18 answered).
 */
static void measure_rows(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return;
    }

    ListOwner owner = owner_of(window);
    MEASUREITEMSTRUCT item = {owner.type, owner.id, 0, 0, (uint32_t) box->list->item_height, 0};

    if (user32_measure_item(call, owner.owner, owner.id, &item)) {
        box = box_of(hwnd);
        if (box != NULL) {
            box->list->item_height = item.itemHeight != 0 ? (int32_t) item.itemHeight : 1;
        }
    }
}

/*
 * An LBS_OWNERDRAWVARIABLE box asks each item's height as it is added, once
 * its place is known (Q39ODRAW, lv_fill: after WM_COMPAREITEM).
 */
static void measure_item(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return;
    }

    ListOwner owner = owner_of(window);
    MEASUREITEMSTRUCT item = {owner.type,
                              owner.id,
                              (uint32_t) index,
                              0,
                              (uint32_t) box->list->item_height,
                              (uint32_t) gui_listbox_data(box->list, index)};

    if (user32_measure_item(call, owner.owner, owner.id, &item)) {
        box = box_of(hwnd);
        if (box != NULL) {
            (void) gui_listbox_set_item_height(
                box->list, index, item.itemHeight != 0 ? (int32_t) item.itemHeight : 1);
        }
    }
}

/* The System font's average character, which a column's width is reckoned in. */
static int32_t system_character_width(void)
{
    GuiFontRequest request;

    (void) gui_gdi_font_request(&user32_desktop()->gdi, gui_gdi_stock(GUI_STOCK_SYSTEM_FONT),
                                &request);

    GfxFace face = gui_font_choose(gfx_font_at(0), gfx_font_count(), &request);

    return gui_font_base_width(&face);
}

/*
 * In a program for Windows 3.x a box makes itself a pixel larger on every side
 * than it was asked for (Q121LBL). A combo box's list is not: it is where one
 * in a program for 4.0 is, and as wide (user.list_rows_310).
 */
static void grow_as_made(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !window->before_95 || (window->style & LBS_COMBOBOX) != 0) {
        return;
    }

    RECT grown = {window->window.left - 1, window->window.top - 1, window->window.right + 1,
                  window->window.bottom + 1};

    user32_place_window(call, hwnd, grown, SWP_NOZORDER | SWP_NOACTIVATE);
}

static uint32_t on_create(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    VmSpace *space = process_space();

    for (uint32_t index = 0; window != NULL && space != NULL && index < LISTBOX_CAPACITY; index++) {
        ListBox *box = &boxes[index];

        if (box->hwnd != 0) {
            continue;
        }

        memset(box, 0, sizeof(*box));
        GfxFace face = user32_window_face(window);

        box->allocator = space->allocator;
        box->list = &box->model;
        gui_listbox_init(box->list, gfx_face_height(&face));
        if (!take_room(box, LISTBOX_ITEMS_FIRST, LISTBOX_TEXT_FIRST)) {
            return 0xFFFFFFFFU;
        }
        box->hwnd = hwnd;
        box->owner_pid = window->owner_pid;

        gui_listbox_set_style(box->list,
                              window->style & (GUI_LBS_MULTIPLESEL | GUI_LBS_EXTENDEDSEL |
                                               GUI_LBS_MULTICOLUMN | GUI_LBS_OWNERDRAWFIXED |
                                               GUI_LBS_OWNERDRAWVARIABLE | GUI_LBS_HASSTRINGS));
        box->owner_drawn =
            (window->style & (GUI_LBS_OWNERDRAWFIXED | GUI_LBS_OWNERDRAWVARIABLE)) != 0;
        if ((window->style & (GUI_LBS_OWNERDRAWFIXED | LBS_COMBOBOX)) == GUI_LBS_OWNERDRAWFIXED) {
            measure_rows(call, hwnd);
            box = box_of(hwnd);
            if (box == NULL) {
                return 0xFFFFFFFFU;
            }
        }
        gui_listbox_set_column_width(box->list,
                                     LISTBOX_COLUMN_CHARACTERS * system_character_width());
        box->bars = window->style & (WS_VSCROLL | WS_HSCROLL);
        grow_as_made(call, hwnd);
        fit(call, hwnd, true, 0);

        const GuiWindow *made = user32_window(hwnd);

        if (made != NULL && whole_rows(made)) {
            MSG size = {hwnd, WM_SIZE, 0, 0, 0, {0, 0}};

            (void) user32_post(call, &size);
        }
        return 0;
    }

    return 0xFFFFFFFFU;
}

/*
 * A font makes the rows as high as it is, and the box fits itself to them
 * from the height it has (Q35FONT ctlh: 50, 41, then 22), but in a program
 * for Windows 3.x, where only the WM_SIZE it posts as it is made does, and a
 * later move (Q121LBX); an owner-drawn box keeps the heights its owner gave.
 */
static uint32_t on_set_font(const GuiCall *call, uint32_t hwnd, uint32_t font, uint32_t redraw)
{
    ListBox *box = box_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (box == NULL || window == NULL) {
        return 0;
    }

    user32_set_window_font(hwnd, font, false);

    GfxFace face = user32_window_face(window);

    if (!box->owner_drawn) {
        box->list->item_height = gfx_face_height(&face);
    }

    /*
     * A combo box's list fits itself to its rows only from the WM_SIZE it
     * posts, once its combo box has placed it again (Q33COMBO, dlg: cs's
     * list 80 high when the font came, 69 after `G SIZE`).
     */
    if (box->combo == 0) {
        fit(call, hwnd, !window->before_95, 0);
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
static void show_selection(const GuiCall *call, uint32_t hwnd, int32_t old, int32_t old_top,
                           bool keyed)
{
    const ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return;
    }

    int32_t now = box->list->selection;
    int32_t top = box->list->top;

    if (top != old_top && keyed) {
        /*
         * A key: the rows that had it and that have it are drawn where they
         * were, then the view moves and is painted whole (Q38LBOX, s_keys2:
         * one, then WM_PAINT; c_keys: two, then WM_PAINT; Q28DLG, End: three
         * in all).
         */
        box->list->top = old_top;
        if (old >= 0 && old != now) {
            draw_now(call, hwnd, ListDrawRow, old);
        }
        box = box_of(hwnd);
        if (box != NULL && now >= 0 && now != old) {
            draw_now(call, hwnd, ListDrawRow, now);
        }
        box = box_of(hwnd);
        if (box == NULL) {
            return;
        }
        box->list->top = top;
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
        return;
    }
    if (top != old_top) {
        /*
         * A call: the view moves and is painted whole first, then the new row
         * is drawn (Q38LBOX, s_order: LB_SELECTSTRING paints, then asks once;
         * Q28DLG, setcur11).
         */
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
        if (now >= 0 && now != old) {
            draw_now(call, hwnd, ListDrawRow, now);
        }
        return;
    }
    if (old >= 0 && old != now) {
        draw_now(call, hwnd, ListDrawRow, old);
    }
    if (now >= 0 && now != old) {
        draw_now(call, hwnd, ListDrawRow, now);
    }
}

static void select_item_as(const GuiCall *call, uint32_t hwnd, int32_t index, bool keyed)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return;
    }

    int32_t old = box->list->selection;
    int32_t old_top = box->list->top;
    int32_t old_caret = box->list->caret;

    (void) gui_listbox_select(box->list, index);

    /*
     * The caret's dots leave a row that was not selected by inverting them,
     * asking nothing (Q38LBOX, c_click: one ask for a click from item 0's
     * caret to item 5).
     */
    if (old_caret != box->list->caret && old_caret != old && old_caret >= 0) {
        int32_t top = box->list->top;

        box->list->top = old_top;
        invert_focus(call, hwnd, old_caret);
        box = box_of(hwnd);
        if (box == NULL) {
            return;
        }
        box->list->top = top;
    }
    show_selection(call, hwnd, old, old_top, keyed);
}

static bool several(const ListBox *box)
{
    return box->list->selecting != GuiListSingle;
}

static bool key_down(uint32_t vk)
{
    return (user32_desktop()->key_state[vk] & GUI_KEY_DOWN) != 0;
}

/* What a box of several selected items was before a press, a drag or a key changed it. */
typedef struct ListSnapshot
{
    int32_t caret;
    int32_t top;
} ListSnapshot;

/* Each item keeps whether it was selected itself. */
static void snapshot(ListBox *box, ListSnapshot *before)
{
    for (uint32_t index = 0; index < box->list->count; index++) {
        box->list->items[index].was_selected = box->list->items[index].selected;
    }
    before->caret = box->list->caret;
    before->top = box->list->top;
}

/* The caret's dots inverted where they are, as DrawFocusRect inverts them, asking nothing. */
static void invert_focus(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL || !row_shown(box, index) ||
        (!focused(hwnd) && !box->caret_shown) || drawing_held(hwnd) ||
        !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    uint32_t hdc = user32_window_dc(call, hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

    if (dc != NULL) {
        RECT item = gui_listbox_item_rect(box->list, index);
        RECT row = {window->client.left + item.left, window->client.top + item.top,
                    window->client.left + item.right, window->client.top + item.bottom};

        user32_draw_focus_rect(dc, row);
    }
    if (hdc != 0) {
        user32_end_paint(call, hdc);
    }
}

/*
 * The same for an owner-drawn box of several selected items: the focus off
 * the old caret, each changed row's selection, the focus on the new caret
 * (PROVISIONAL: Q39ODRAW has no such box; the order of its single-selection
 * box), then the view painted whole if it has to move.
 */
static void show_owner_changes(const GuiCall *call, uint32_t hwnd, const ListSnapshot *before,
                               int32_t top)
{
    ListBox *box = box_of(hwnd);
    int32_t caret = box != NULL ? box->list->caret : -1;

    if (box == NULL) {
        return;
    }
    box->list->caret = before->caret;
    owner_focus(call, hwnd, before->caret, false);
    box = box_of(hwnd);
    if (box == NULL) {
        return;
    }
    box->list->caret = caret;
    for (int32_t index = 0; index < (int32_t) box->list->count; index++) {
        if (box->list->items[index].selected != box->list->items[index].was_selected) {
            owner_row(call, hwnd, index, ODA_SELECT,
                      box->list->items[index].selected ? ODS_SELECTED : 0U);
        }
        box = box_of(hwnd);
        if (box == NULL) {
            return;
        }
    }
    owner_focus(call, hwnd, caret, true);
    box = box_of(hwnd);
    if (box == NULL) {
        return;
    }
    box->list->top = top;
    if (top != before->top) {
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
    }
}

/*
 * What a press, a drag or a key changed in a box of several selected
 * items, drawn as Windows 95 draws it (Q38LBOX): each row whose selection
 * changed on its own, asking once (a_click3: one; e_shift5: three; e_drag:
 * five, then three); the caret's dots moved by inverting them where no row
 * was drawn, asking nothing (a_keys: Down asks nothing); and a view that has
 * to move, painted whole after the rows it showed before (e_homeend: six
 * rows, then WM_PAINT).
 */
static void show_changes(const GuiCall *call, uint32_t hwnd, const ListSnapshot *before)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return;
    }

    int32_t top = box->list->top;
    int32_t caret = box->list->caret;
    bool caret_drawn = false;
    bool old_caret_drawn = false;

    box->list->top = before->top;
    if (box->owner_drawn) {
        show_owner_changes(call, hwnd, before, top);
        return;
    }
    for (int32_t index = 0; index < (int32_t) box->list->count; index++) {
        if (box->list->items[index].selected == box->list->items[index].was_selected) {
            continue;
        }
        draw_now(call, hwnd, ListDrawRow, index);
        box = box_of(hwnd);
        if (box == NULL) {
            return;
        }
        caret_drawn = caret_drawn || index == caret;
        old_caret_drawn = old_caret_drawn || index == before->caret;
    }
    if (caret != before->caret) {
        if (!old_caret_drawn && before->caret >= 0) {
            invert_focus(call, hwnd, before->caret);
        }
        if (!caret_drawn && caret >= 0) {
            invert_focus(call, hwnd, caret);
        }
    }
    box = box_of(hwnd);
    if (box == NULL) {
        return;
    }
    box->list->top = top;
    if (top != before->top) {
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
    }
}

/* A selection made by the user: by a key, a letter or a press. */
static void select_item(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    select_item_as(call, hwnd, index, true);
}

/* A deleted item that held a value: the parent hears of it (Q28DLG, del_sel). */
static void tell_deleted(const GuiCall *call, uint32_t hwnd, int32_t index, uint32_t data)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || told(window) == 0 || data == 0) {
        return;
    }

    ListOwner owner = owner_of(window);
    DELETEITEMSTRUCT item = {owner.type, owner.id, (uint32_t) index, owner.item_window, data};

    user32_delete_item(call, owner.owner, &item);
}

/*
 * Every item that held a value, from the last to the first, as emptying or
 * destroying the box tells them (Q39ODRAW, delete: lv's 5 to 1; end: cf's 3
 * to 0). False when the box went meanwhile.
 */
static bool tell_all_deleted(const GuiCall *call, uint32_t hwnd)
{
    const ListBox *box = box_of(hwnd);

    for (int32_t index = box != NULL ? (int32_t) box->list->count - 1 : -1; index >= 0; index--) {
        box = box_of(hwnd);
        if (box == NULL) {
            return false;
        }

        tell_deleted(call, hwnd, index, (uint32_t) gui_listbox_data(box->list, index));
    }

    return box_of(hwnd) != NULL;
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

/* A new value's place in a sorted box of values: the owner compares (WM_COMPAREITEM). */
typedef struct ListCompare
{
    const GuiCall *call;
    uint32_t hwnd;
    uint32_t data;
} ListCompare;

/* From Wine's LISTBOX_FindStringPos (user32/listbox.c), changed November 2026. */
static int32_t compare_value(void *context, const GuiListBox *list, int32_t index)
{
    const ListCompare *asked = context;
    const GuiWindow *window = user32_window(asked->hwnd);

    if (window == NULL) {
        return 0;
    }

    ListOwner owner = owner_of(window);
    COMPAREITEMSTRUCT item = {owner.type,
                              owner.id,
                              owner.item_window,
                              (uint32_t) index,
                              (uint32_t) gui_listbox_data(list, index),
                              0xFFFFFFFFU,
                              asked->data,
                              LISTBOX_LOCALE};

    return user32_compare_items(asked->call, owner.owner, &item);
}

/*
 * LB_ADDSTRING (@p index -1) puts the item in order in a sorted box;
 * LB_INSERTSTRING never does. A box of values keeps lParam itself; an
 * LBS_OWNERDRAWVARIABLE box then asks the new row's height.
 */
static uint32_t on_insert(const GuiCall *call, uint32_t hwnd, int32_t index, uint32_t address)
{
    ListBox *box = box_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    char text[LISTBOX_TEXT_SIZE];
    uint32_t length = 0;

    if (box == NULL || window == NULL ||
        (box->list->strings && !program_text(address, text, &length))) {
        return to_result(GUI_LB_ERR);
    }
    if (index == -1 && (window->style & LBS_SORT) != 0) {
        if (box->list->strings) {
            index = gui_listbox_sorted_index(box->list, text, length);
        } else {
            ListCompare asked = {call, hwnd, address};

            index = gui_listbox_sorted_position(box->list, compare_value, &asked);
            box = box_of(hwnd);
            if (box == NULL) {
                return to_result(GUI_LB_ERR);
            }
        }
        if ((uint32_t) index == box->list->count) {
            index = -1;
        }
    }

    make_room_for(box, length);

    int32_t at = box->list->strings ? gui_listbox_insert(box->list, index, text, length)
                                    : gui_listbox_insert_data(box->list, index, address);

    if (at >= 0) {
        if (box->list->variable) {
            measure_item(call, hwnd, at);
        }
        invalidate(hwnd);
        update_bar(call, hwnd);
    }

    return to_result(at);
}

int32_t user32_listbox_add_listed(const GuiCall *call, uint32_t hwnd, const char *text, bool placed)
{
    ListBox *box = box_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    uint32_t length = (uint32_t) strlen(text);
    int32_t index = -1;

    if (box == NULL || window == NULL || !box->list->strings) {
        return GUI_LB_ERR;
    }
    if (placed && (window->style & LBS_SORT) != 0) {
        index = gui_listbox_dir_index(box->list, text, length);
        if ((uint32_t) index == box->list->count) {
            index = -1;
        }
    }

    make_room_for(box, length);

    int32_t at = gui_listbox_insert(box->list, index, text, length);

    if (at >= 0) {
        if (box->list->variable) {
            measure_item(call, hwnd, at);
        }
        invalidate(hwnd);
        update_bar(call, hwnd);
    }

    return at;
}

static uint32_t on_delete(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    ListBox *box = box_of(hwnd);
    uint32_t data = 0;

    if (box == NULL) {
        return to_result(GUI_LB_ERR);
    }

    bool selected = index >= 0 && index == box->list->selection;
    int32_t count = gui_listbox_delete(box->list, index, &data);

    if (count >= 0) {
        tell_deleted(call, hwnd, index, data);
        invalidate(hwnd);
        update_bar(call, hwnd);
        /* A combo box shows at once that its selected item went (Q33COMBO, cb_reset: del_sel). */
        box = box_of(hwnd);
        if (selected && box != NULL && box->combo != 0) {
            user32_combo_selection_gone(call, box->combo);
        }
    }

    return to_result(count);
}

static uint32_t on_reset(const GuiCall *call, uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return to_result(GUI_LB_ERR);
    }
    if (!tell_all_deleted(call, hwnd)) {
        return TRUE;
    }
    box = box_of(hwnd);
    if (box == NULL) {
        return TRUE;
    }
    gui_listbox_reset(box->list);
    invalidate(hwnd);
    update_bar(call, hwnd);

    return TRUE;
}

static uint32_t on_get_text(uint32_t hwnd, int32_t index, uint32_t address)
{
    const ListBox *box = box_of(hwnd);

    /* A box of values hands back the value itself (PROVISIONAL: Wine's; not traced). */
    if (box != NULL && !box->list->strings) {
        uint32_t data = (uint32_t) gui_listbox_data(box->list, index);

        if (gui_listbox_get_sel(box->list, index) == GUI_LB_ERR ||
            !process_copy_out((void *) (uintptr_t) address, &data, sizeof(data))) {
            return to_result(GUI_LB_ERR);
        }
        return sizeof(data);
    }

    uint32_t length = 0;
    const char *text = box != NULL ? gui_listbox_text(box->list, index, &length) : NULL;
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

    /* A box of values looks for the value itself (PROVISIONAL: Wine's linear search). */
    if (box != NULL && !box->list->strings) {
        return to_result(gui_listbox_find_data(box->list, after, address));
    }
    if (box == NULL || !program_text(address, text, &length)) {
        return to_result(GUI_LB_ERR);
    }

    return to_result(gui_listbox_find(box->list, after, text, length, exact));
}

static uint32_t on_item_rect(uint32_t hwnd, int32_t index, uint32_t address)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL || index < 0 || index >= (int32_t) box->list->count) {
        return to_result(GUI_LB_ERR);
    }

    RECT rect = gui_listbox_item_rect(box->list, index);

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

    int32_t old_top = box->list->top;
    int32_t answer = gui_listbox_set_top(box->list, index);

    if (answer == 0 && box->list->top != old_top) {
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
    }

    return to_result(answer);
}

/*
 * LB_SETSEL, LB_SELITEMRANGE and LB_SELITEMRANGEEX change only what they
 * name and draw nothing at once: the box is painted later (Q38LBOX, a_api:
 * nine calls, then one WM_PAINT).
 */
static uint32_t on_selection_call(const GuiCall *call, uint32_t hwnd, bool select, int32_t first,
                                  int32_t last)
{
    ListBox *box = box_of(hwnd);

    (void) call;
    if (box == NULL) {
        return to_result(GUI_LB_ERR);
    }

    int32_t answer = first == last ? gui_listbox_set_sel(box->list, select, first)
                                   : gui_listbox_select_range(box->list, select, first, last);

    if (answer == 0) {
        invalidate(hwnd);
    }

    return to_result(answer);
}

void user32_listbox_unselect(uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box != NULL && gui_listbox_current(box->list) >= 0) {
        (void) gui_listbox_select(box->list, -1);
        invalidate(hwnd);
    }
}

#define SELECTED_AT_A_TIME 64

/* LB_GETSELITEMS: the selected items' indexes, as many as fit. */
static uint32_t on_get_selected(uint32_t hwnd, int32_t most, uint32_t address)
{
    const ListBox *box = box_of(hwnd);
    int32_t items[SELECTED_AT_A_TIME];
    int32_t written = 0;
    int32_t from = 0;
    int32_t found;

    if (box == NULL) {
        return to_result(GUI_LB_ERR);
    }
    do {
        int32_t left = most - written;

        found = gui_listbox_selected_items(box->list, from, items,
                                           left < SELECTED_AT_A_TIME ? left : SELECTED_AT_A_TIME);
        if (found < 0) {
            return to_result(GUI_LB_ERR);
        }
        if (found > 0) {
            if (!process_copy_out(
                    (void *) (uintptr_t) (address + (uint32_t) written * sizeof(items[0])), items,
                    (uint32_t) found * sizeof(items[0]))) {
                return to_result(GUI_LB_ERR);
            }
            from = items[found - 1] + 1;
            written += found;
        }
    } while (found == SELECTED_AT_A_TIME);

    return to_result(written);
}

static uint32_t on_paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    ListBox *box = box_of(hwnd);

    if (box != NULL) {
        box->painting = true;
    }

    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    box = box_of(hwnd);
    if (box != NULL) {
        box->painting = false;
    }

    if (hdc != 0) {
        draw_in(call, hwnd, hdc, ListDrawWhole, 0);
        user32_end_paint(call, hdc);
    }

    return 0;
}

/*
 * A list erases its background in the brush it asks for (Q33COMBO,
 * btn_click: ERASEBKGND ld; Q38LBOX, a_api: ERASEBKGND a asks inside its
 * paint). A list box's erase outside its own paint asks nothing: here a bar
 * coming or going erases its client at once, where Windows 95 leaves that to
 * the paint (Q28DLG, ins_tail: no WM_CTLCOLORLISTBOX before the dialog's
 * erase).
 */
static uint32_t on_erase(const GuiCall *call, uint32_t hwnd, uint32_t hdc)
{
    const ListBox *erased = box_of(hwnd);

    if (erased == NULL || (!in_combo(hwnd) && !erased->painting)) {
        return TRUE;
    }

    GfxColor fill = ask_colours(call, hwnd, hdc);
    const GuiWindow *window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window != NULL && dc != NULL && surface != NULL) {
        GuiRegion visible;

        user32_visible(window, dc->clip, &visible);
        user32_draw_begin(&visible);
        user32_fill_through(surface, dc, &visible, window->client, fill);
        user32_draw_end();
    }

    return TRUE;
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

    /* An owner-drawn box's owner draws the focus (Q39ODRAW, lf_click2 and lf_blur). */
    if (box != NULL && box->owner_drawn) {
        int32_t caret = box->list->caret;

        if (caret >= 0) {
            uint32_t state = gui_listbox_is_selected(box->list, caret) ? ODS_SELECTED : 0U;

            owner_row(call, hwnd, caret, ODA_FOCUS, gained ? state | ODS_FOCUS : state);
        }
        notify(call, hwnd, gained ? LBN_SETFOCUS : LBN_KILLFOCUS);
        return 0;
    }
    if (window != NULL && box != NULL && surface != NULL && row_shown(box, box->list->caret) &&
        gui_window_shown(&user32_desktop()->windows, window)) {
        GuiRegion visible;

        user32_visible(window, window->client, &visible);
        user32_draw_begin(&visible);
        draw_row(surface, &visible, window, box, box->list->caret, box->fill,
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

static int32_t point_x(uint32_t lparam)
{
    return (int32_t) (int16_t) (lparam & 0xFFFFU);
}

/* The item under a point of the client, by its row, and in several columns by its column too. */
static int32_t item_under(const ListBox *box, uint32_t lparam)
{
    int32_t y = point_y(lparam);

    if (box->list->columns) {
        return y < 0 ? -1 : gui_listbox_item_from(box->list, point_x(lparam), y);
    }

    return gui_listbox_item_at(box->list, y);
}

static bool inside(RECT rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/*
 * A combo box's dropped list follows the pointer once its combo box tells
 * it to track, holding the capture, so every press comes to it, wherever it
 * is: in its client a press lets the capture go and takes it again, tells
 * its combo box WM_LBTRACKPOINT and holds; on its own bar it runs the bar's
 * loop and takes the capture back; anywhere else the list goes up unchosen,
 * the press eaten (Q33COMBO, item_click and out_click). CBS_SIMPLE's list,
 * always there, never takes the focus: it gives it to its combo box, which
 * hands it to its edit.
 */
/* From Wine's LISTBOX_HandleLButtonDownCombo (user32/listbox.c), changed November 2026. */
static uint32_t on_combo_press(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return 0;
    }

    int32_t x = window->client.left + point_x(lparam);
    int32_t y = window->client.top + point_y(lparam);
    uint32_t combo = box->combo;
    bool dropped = user32_combo_dropped(combo);

    /*
     * CBS_SIMPLE's list, always there, gives the focus to the box's edit
     * itself (Q33COMBO, simple: KILLFOCUS names the edit).
     */
    if (!dropped) {
        uint32_t focus = user32_desktop()->focus;
        uint32_t edit = user32_combo_edit(combo);

        if (focus != combo && (edit == 0 || focus != edit)) {
            user32_set_focus(call, edit != 0 ? edit : combo);
        }
        window = user32_window(hwnd);
        box = box_of(hwnd);
        if (window == NULL || box == NULL) {
            return 0;
        }
    }
    if (inside(window->client, x, y)) {
        int32_t index = gui_listbox_item_at(box->list, point_y(lparam));

        if (dropped) {
            user32_release_capture(call);
            (void) user32_set_capture(call, hwnd);
        }
        user32_send(call, combo, WM_LBTRACKPOINT, (uint32_t) index, lparam, NULL);
        box = box_of(hwnd);
        if (box != NULL && index >= 0 && index != box->list->selection) {
            select_item(call, hwnd, index);
        }
        box = box_of(hwnd);
        if (box != NULL) {
            box->tracking = true;
            if (!dropped) {
                (void) user32_set_capture(call, hwnd);
            }
        }
        return 0;
    }
    if (inside(window->window, x, y)) {
        box->tracking = false;
        user32_release_capture(call);
        user32_send(call, hwnd, WM_NCLBUTTONDOWN, HTVSCROLL,
                    ((uint32_t) x & 0xFFFFU) | ((uint32_t) y << 16), NULL);
        if (user32_window(hwnd) != NULL && user32_combo_dropped(combo)) {
            (void) user32_set_capture(call, hwnd);
        }
        return 0;
    }
    user32_combo_list_done(call, combo, false);

    return 0;
}

/*
 * Down and tracking, the list's selection follows the pointer over it,
 * pressed or not, telling nothing; CBS_SIMPLE's list, always there, follows
 * it only while pressed.
 */
static uint32_t on_combo_move(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL ||
        (!box->tracking && !(box->following && user32_combo_dropped(box->combo))) ||
        !inside(window->client, window->client.left + point_x(lparam),
                window->client.top + point_y(lparam))) {
        return 0;
    }

    int32_t index = gui_listbox_item_at(box->list, point_y(lparam));

    if (index >= 0 && index != box->list->selection) {
        select_item(call, hwnd, index);
    }

    return 0;
}

/*
 * A combo box's dropped list told to follow the pointer, or to stop. Told
 * to stop unchosen, it goes back to the selection it followed from, drawing
 * that row and the one it had again, the same one twice when nothing moved
 * (Q33COMBO, out_click, esc_drop, ext_esc: two rows asked for); a row out
 * of view is not drawn. One whose selection its box took away is given it
 * back the usual way and tells LBN_SELCHANGE (type_esc: one row, then the
 * notice). The capture goes after that, and then the selection is scrolled
 * back into view (bar_esc: CAPTURECHANGED, then PAINT).
 */
static uint32_t on_track(const GuiCall *call, uint32_t hwnd, bool start, bool chosen,
                         uint32_t point)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }
    if (start) {
        box->following = true;
        box->followed_from = box->list->selection;
        (void) user32_set_capture(call, hwnd);
        /*
         * Told to track pressed, from a point on the screen, it holds the
         * press there: WM_LBTRACKPOINT, then the item there selected
         * (Q33COMBO, drag_move).
         */
        if (chosen) {
            const GuiWindow *window = user32_window(hwnd);

            if (window == NULL) {
                return 0;
            }

            int32_t x = (int16_t) (point & 0xFFFFU) - window->client.left;
            int32_t y = (int16_t) (point >> 16) - window->client.top;
            int32_t index = gui_listbox_item_at(box->list, y);
            uint32_t combo = box->combo;

            box->tracking = true;
            user32_send(call, combo, WM_LBTRACKPOINT, (uint32_t) index,
                        ((uint32_t) x & 0xFFFFU) | ((uint32_t) y << 16), NULL);
            box = box_of(hwnd);
            if (box != NULL && index >= 0 && index != box->list->selection) {
                select_item(call, hwnd, index);
            }
        }
        return 0;
    }

    bool was_following = box->following;
    int32_t now = box->list->selection;
    int32_t back = box->followed_from;

    box->following = false;
    box->tracking = false;
    if (was_following && !chosen && back >= 0) {
        if (now >= 0) {
            /* Not scrolled to yet: that comes once the capture has gone (bar_esc). */
            box->list->selection = back;
            box->list->caret = back;
            draw_now(call, hwnd, ListDrawRow, now);
            draw_now(call, hwnd, ListDrawRow, back);
        } else {
            select_item(call, hwnd, back);
            notify(call, hwnd, LBN_SELCHANGE);
        }
    }
    if (user32_desktop()->capture == hwnd) {
        user32_release_capture(call);
    }

    box = box_of(hwnd);
    if (box != NULL && was_following && !chosen && box->list->selection >= 0 &&
        !row_shown(box, box->list->selection)) {
        int32_t selection = box->list->selection;

        /* Below the view, the selection becomes its last row (PROVISIONAL: only above is traced).
         */
        (void) on_set_top(call, hwnd,
                          selection < box->list->top ? selection : selection - box->list->rows + 1);
    }

    return 0;
}

static uint32_t on_button_down(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }
    if (in_combo(hwnd)) {
        return on_combo_press(call, hwnd, lparam);
    }
    if (!focused(hwnd)) {
        user32_set_focus(call, hwnd);
    }
    window = user32_window(hwnd);
    if (window == NULL) {
        return 0;
    }
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }

    /* WM_LBTRACKPOINT names the item under the point (Q28DLG list_click and list_dbl; Q33COMBO). */
    int32_t index = item_under(box, lparam);

    if (window->parent != 0) {
        user32_send(call, window->parent, WM_LBTRACKPOINT, (uint32_t) index, lparam, NULL);
    }
    box = box_of(hwnd);
    if (box == NULL) {
        return 0;
    }

    if (several(box)) {
        ListSnapshot before;

        snapshot(box, &before);
        gui_listbox_press(box->list, index, (wparam & MK_SHIFT) != 0, (wparam & MK_CONTROL) != 0);
        show_changes(call, hwnd, &before);
    } else if (box->owner_drawn) {
        if (index >= 0) {
            owner_move(call, hwnd, index, false);
        }
    } else {
        if (index >= 0 && index != box->list->selection) {
            select_item(call, hwnd, index);
        }
        /* The anchor follows a press (Q38LBOX, c: 5 after a click on 5). */
        box = box_of(hwnd);
        if (box != NULL && index >= 0) {
            box->list->anchor = index;
        }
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

    if (box != NULL && box->combo != 0) {
        return on_combo_move(call, hwnd, lparam);
    }
    if (box == NULL || !box->tracking) {
        return 0;
    }

    int32_t index = item_under(box, lparam);

    if (several(box)) {
        ListSnapshot before;

        snapshot(box, &before);
        gui_listbox_drag(box->list, index);
        show_changes(call, hwnd, &before);
    } else if (index >= 0 && index != box->list->selection) {
        if (box->owner_drawn) {
            owner_move(call, hwnd, index, false);
        } else {
            select_item(call, hwnd, index);
        }
    }

    return 0;
}

/*
 * A press let go: the capture goes, and the list tells LBN_SELCHANGE. A
 * combo box's dropped list, told so, puts itself up chosen (Q33COMBO,
 * item_click); CBS_SIMPLE's tells its box the same (simple).
 */
static uint32_t on_button_up(const GuiCall *call, uint32_t hwnd)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL || !box->tracking) {
        return 0;
    }

    box->tracking = false;
    box->following = false;
    if (user32_desktop()->capture == hwnd) {
        user32_release_capture(call);
    }
    notify(call, hwnd, LBN_SELCHANGE);

    return 0;
}

/*
 * A combo box's list keeps a selection made by a key while it is down: it is
 * what an unchosen end of tracking goes back to, and the box is told to
 * leave the list down when it hears of it (Q33COMBO, esc_drop: Down, then
 * Escape keeps item 02).
 */
/* From Wine's LISTBOX_HandleKeyDown (user32/listbox.c), changed November 2026. */
static void keyed_while_down(ListBox *box, int32_t target)
{
    if (box->combo != 0 && user32_combo_dropped(box->combo)) {
        box->followed_from = target;
        user32_combo_keep_open(box->combo);
    }
}

/* Whether everything typed so far is the one character. */
static bool typed_all(const ListBox *box, char character)
{
    for (uint32_t index = 0; index < box->typed_length; index++) {
        if (box->typed[index] != character) {
            return false;
        }
    }

    return true;
}

/*
 * A box of values has no text to look in: with LBS_WANTKEYBOARDINPUT it
 * asks its parent (WM_CHARTOITEM), -2 or -1 leaving it be and an index
 * moving the caret there as a key does, told even when it did not move
 * (Q39ODRAW, lv_char and lv_char2).
 */
static uint32_t on_char_to_item(const GuiCall *call, uint32_t hwnd, uint32_t character)
{
    ListBox *box = box_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    uint32_t answer = 0;

    if (box == NULL || window == NULL || (window->style & LBS_WANTKEYBOARDINPUT) == 0 ||
        told(window) == 0) {
        return 0;
    }
    user32_send(call, told(window), WM_CHARTOITEM,
                (character & 0xFFFFU) | ((uint32_t) box->list->caret << 16), hwnd, &answer);
    box = box_of(hwnd);

    int32_t target = (int32_t) answer;

    if (box == NULL || target < 0 || target >= (int32_t) box->list->count) {
        return 0;
    }
    if (several(box)) {
        ListSnapshot before;

        snapshot(box, &before);
        gui_listbox_key_move(box->list, target, false, false);
        show_changes(call, hwnd, &before);
    } else if (box->owner_drawn) {
        owner_move(call, hwnd, target, true);
    } else {
        select_item(call, hwnd, target);
    }
    notify(call, hwnd, LBN_SELCHANGE);

    return 0;
}

/*
 * A plain list box picks the first item from the top that starts with the
 * character, case ignored, whatever came before and however soon: B and L
 * typed together stay on banana, C then O on cherry (Q46PROV, ta); with the
 * caret on item 3, z picks zzz at 1 over Zeta at 14 (Q38LBOX, s_letter).
 * PROVISIONAL: a search from the caret that tells case apart would give the
 * same, as both probes typed only lower case.
 */
static uint32_t on_letter(const GuiCall *call, uint32_t hwnd, char letter)
{
    ListBox *box = box_of(hwnd);
    int32_t target = box != NULL ? gui_listbox_find(box->list, -1, &letter, 1, false) : -1;

    if (target < 0) {
        return 0;
    }
    if (several(box)) {
        ListSnapshot before;

        snapshot(box, &before);
        gui_listbox_key_move(box->list, target, false, false);
        show_changes(call, hwnd, &before);
        notify(call, hwnd, LBN_SELCHANGE);
        return 0;
    }
    if (box->owner_drawn) {
        owner_move(call, hwnd, target, true);
        notify(call, hwnd, LBN_SELCHANGE);
        return 0;
    }
    if (target != box->list->selection) {
        select_item(call, hwnd, target);
        box = box_of(hwnd);
        if (box != NULL) {
            box->list->anchor = target;
        }
        notify(call, hwnd, LBN_SELCHANGE);
    }

    return 0;
}

/*
 * In a combo box's list a character typed picks the next item after the
 * caret that starts with it, round the list, and so does the same character
 * typed again; another
 * one typed soon after adds to what was typed, the item that starts with
 * all of it then looked for from the caret on, and when none does nothing
 * moves (Q33COMBO, letters1: b, b go on from Banana to berry; letters2: b,
 * then p, p, p stay on Banana).
 */
static uint32_t on_char(const GuiCall *call, uint32_t hwnd, uint32_t character)
{
    ListBox *box = box_of(hwnd);
    uint32_t now = scheduler_ticks();
    char typed = (char) character;

    if (box == NULL || character < ' ') {
        return 0;
    }
    if (!box->list->strings) {
        return on_char_to_item(call, hwnd, character);
    }
    if (box->combo == 0) {
        return on_letter(call, hwnd, (char) character);
    }

    bool more = box->typed_length != 0 && now - box->typed_tick < LISTBOX_TYPED_TICKS;
    bool again = more && typed_all(box, typed);

    if (!more) {
        box->typed_length = 0;
    }
    if (box->typed_length < LISTBOX_TYPED_SIZE) {
        box->typed[box->typed_length++] = typed;
    }
    box->typed_tick = now;

    int32_t target =
        more && !again
            ? gui_listbox_find(box->list, box->list->caret > 0 ? box->list->caret - 1 : -1,
                               box->typed, box->typed_length, false)
            : gui_listbox_find(box->list, box->list->caret, &typed, 1, false);

    if (target >= 0 && several(box)) {
        ListSnapshot before;

        snapshot(box, &before);
        gui_listbox_key_move(box->list, target, false, false);
        show_changes(call, hwnd, &before);
        notify(call, hwnd, LBN_SELCHANGE);
        return 0;
    }
    if (target >= 0 && target != box->list->selection) {
        select_item(call, hwnd, target);

        /* As a key's move, while a combo box's list is down (PROVISIONAL: not traced). */
        ListBox *keyed = box_of(hwnd);

        if (keyed != NULL) {
            keyed_while_down(keyed, target);
        }
        notify(call, hwnd, LBN_SELCHANGE);
    }

    return 0;
}

/* LB_SELECTSTRING: the next item after @p after that starts with the text, selected. */
static uint32_t on_select_string(const GuiCall *call, uint32_t hwnd, int32_t after,
                                 uint32_t address)
{
    const ListBox *box = box_of(hwnd);
    char text[LISTBOX_TEXT_SIZE];
    uint32_t length = 0;
    int32_t found;

    if (box != NULL && !box->list->strings) {
        found = gui_listbox_find_data(box->list, after, address);
    } else if (box == NULL || !program_text(address, text, &length)) {
        return to_result(GUI_LB_ERR);
    } else {
        found = gui_listbox_find(box->list, after, text, length, false);
    }

    if (found >= 0) {
        select_item_as(call, hwnd, found, false);
    }

    return to_result(found);
}

/*
 * LB_SETTABSTOPS: the stops of an LBS_USETABSTOPS box, which answers TRUE; a
 * box without the style, or a list longer than it keeps, answers FALSE and
 * keeps what it had (Win32's documentation; PROVISIONAL: Q100TABS).
 */
static uint32_t on_set_tab_stops(uint32_t hwnd, uint32_t count, uint32_t address)
{
    ListBox *box = box_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    int32_t stops[LISTBOX_TAB_LIMIT];

    if (box == NULL || window == NULL || (window->style & LBS_USETABSTOPS) == 0 ||
        count > LISTBOX_TAB_LIMIT) {
        return 0;
    }
    if (count != 0 &&
        !process_copy_in(stops, (const void *) (uintptr_t) address, count * sizeof(stops[0]))) {
        return 0;
    }
    memcpy(box->tabs, stops, count * sizeof(stops[0]));
    box->tab_count = count;
    invalidate(hwnd);

    return 1;
}

/* LB_SETITEMHEIGHT: every row the new height, the box fitted to it again. */
static uint32_t on_set_item_height(const GuiCall *call, uint32_t hwnd, int32_t index,
                                   uint32_t height)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL || height == 0 || height > LISTBOX_MAX_ITEM_HEIGHT) {
        return to_result(GUI_LB_ERR);
    }
    /* An LBS_OWNERDRAWVARIABLE box sets the one row named. */
    if (box->list->variable) {
        int32_t answer = gui_listbox_set_item_height(box->list, index, (int32_t) height);

        if (answer == 0) {
            invalidate(hwnd);
            update_bar(call, hwnd);
        }
        return to_result(answer);
    }
    (void) gui_listbox_set_item_height(box->list, 0, (int32_t) height);
    fit(call, hwnd, box->combo == 0, 0);
    /*
     * A list box is painted in its new rows only when it next paints (Q38LBOX,
     * n_top: no WM_PAINT after LB_SETITEMHEIGHT); a combo box's list at once.
     */
    box = box_of(hwnd);
    if (box != NULL && box->combo != 0) {
        invalidate(hwnd);
    }

    return 0;
}

/*
 * A key moves the selection and tells LBN_SELCHANGE. A combo box's list
 * also takes F4, and Down with the extended interface while it is up, as
 * the drop or the end of the list being down (Q33COMBO, f4_d1, ext_ui).
 */
/*
 * A key in a box of several selected items: the arrows, the page keys,
 * Home and End move the caret, Space adds or drops its item, and every one
 * of them tells the parent LBN_SELCHANGE, even a move that left the
 * selection as it was (Q38LBOX, a_keys); Shift+F8 is LBS_EXTENDEDSEL's add
 * mode.
 */
static uint32_t on_several_key(const GuiCall *call, uint32_t hwnd, uint32_t vk, int32_t asked)
{
    ListBox *box = box_of(hwnd);
    ListSnapshot before;

    if (box == NULL) {
        return 0;
    }
    if (asked < 0 && vk == VK_F8 && key_down(VK_SHIFT)) {
        gui_listbox_toggle_add_mode(box->list);
        return 0;
    }

    int32_t target = asked >= 0       ? asked
                     : vk == VK_SPACE ? box->list->caret
                                      : gui_listbox_key_target(box->list, vk);

    if (target < 0 || target >= (int32_t) box->list->count) {
        return 0;
    }
    snapshot(box, &before);
    if (asked < 0 && vk == VK_SPACE) {
        gui_listbox_space(box->list);
    } else {
        gui_listbox_key_move(box->list, target, key_down(VK_SHIFT), key_down(VK_CONTROL));
    }
    show_changes(call, hwnd, &before);
    notify(call, hwnd, LBN_SELCHANGE);

    return 0;
}

static uint32_t on_key_down(const GuiCall *call, uint32_t hwnd, uint32_t vk)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }
    gui_combo_key_t combo_key = box->combo != 0
                                    ? gui_combo_list_key(vk, user32_combo_dropped(box->combo),
                                                         user32_combo_extended_ui(box->combo))
                                    : GuiComboKeyPass;

    if (combo_key == GuiComboKeyFlip) {
        user32_combo_flip(call, box->combo);
        return 0;
    }
    if (combo_key == GuiComboKeyNone) {
        return 0;
    }

    const GuiWindow *window = user32_window(hwnd);
    int32_t asked = -1;

    /*
     * LBS_WANTKEYBOARDINPUT asks the parent about every key first: -2 says it
     * did all, -1 lets the box act, an index moves the caret there (Q38LBOX,
     * s_focus, s_keys and s_keys2).
     */
    if (window != NULL && (window->style & LBS_WANTKEYBOARDINPUT) != 0 && told(window) != 0) {
        uint32_t answer = 0;

        user32_send(call, told(window), WM_VKEYTOITEM,
                    (vk & 0xFFFFU) | ((uint32_t) box->list->caret << 16), hwnd, &answer);
        box = box_of(hwnd);
        if (box == NULL || (int32_t) answer == -2) {
            return 0;
        }
        asked = (int32_t) answer;
    }
    if (several(box)) {
        return on_several_key(call, hwnd, vk, asked);
    }

    int32_t target = asked >= 0 ? (asked < (int32_t) box->list->count ? asked : -1)
                                : gui_listbox_key_target(box->list, vk);

    if (target >= 0 && box->owner_drawn) {
        owner_move(call, hwnd, target, true);
        box = box_of(hwnd);
        if (box != NULL) {
            keyed_while_down(box, target);
        }
        notify(call, hwnd, LBN_SELCHANGE);
        return 0;
    }

    if (target >= 0 && target != box->list->selection) {
        select_item(call, hwnd, target);
        box = box_of(hwnd);
        if (box != NULL) {
            keyed_while_down(box, target);
            /* The anchor follows the caret (Q38LBOX, s: 11 after Down). */
            box->list->anchor = target;
        }
        notify(call, hwnd, LBN_SELCHANGE);
    }

    return 0;
}

/* The top item moved to @p top, no further than the last page still fills the box. */
/* From Wine's LISTBOX_SetTopItem (user32/listbox.c), changed December 2026. */
static void scroll_rows(const GuiCall *call, uint32_t hwnd, int32_t top)
{
    const ListBox *box = box_of(hwnd);
    int32_t last = box != NULL ? (int32_t) box->list->count - box->list->rows : 0;

    if (top > last) {
        top = last;
    }
    if (top < 0) {
        top = 0;
    }
    if (box != NULL && top != box->list->top) {
        (void) on_set_top(call, hwnd, top);
    }
}

/* From Wine's LISTBOX_HandleVScroll (user32/listbox.c), changed from November 2026 on. */
static uint32_t on_vscroll(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    const ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }

    int32_t top = box->list->top;
    int32_t page = box->list->rows > 1 ? box->list->rows - 1 : 1;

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
        top = (int32_t) box->list->count;
        break;
    default:
        return 0;
    }

    scroll_rows(call, hwnd, top);

    return 0;
}

/* The first column shown moved to @p column, in a box of several. */
static void scroll_columns(const GuiCall *call, uint32_t hwnd, int32_t column)
{
    GuiListBox *list = box_of(hwnd)->list;
    int32_t old_top = list->top;

    gui_listbox_set_column(list, column < 0 ? 0 : column);
    if (list->top != old_top) {
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
    }
}

/* A box of one column moved across to @p left, no further than its extent. */
/* From Wine's LISTBOX_SetHorizontalPos (user32/listbox.c), changed December 2026. */
static void scroll_across(const GuiCall *call, uint32_t hwnd, int32_t left)
{
    GuiListBox *list = box_of(hwnd)->list;
    int32_t last = list->extent - list->width > 0 ? list->extent - list->width : 0;

    left = left < 0 ? 0 : (left > last ? last : left);
    if (left != list->left) {
        list->left = left;
        repaint_now(call, hwnd);
        update_bar(call, hwnd);
    }
}

/*
 * The horizontal bar: a column a step in an LBS_MULTICOLUMN box, a pixel a
 * step across a horizontal extent, a page of the client's width
 * (PROVISIONAL: Wine's; Q38LBOX never scrolls across).
 */
/* From Wine's LISTBOX_HandleHScroll (user32/listbox.c), changed from November 2026 on. */
static uint32_t on_hscroll(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    ListBox *box = box_of(hwnd);

    if (box == NULL) {
        return 0;
    }

    GuiListBox *list = box->list;
    int32_t code = (int32_t) (wparam & 0xFFFFU);
    int32_t thumb = (int32_t) (int16_t) (wparam >> 16);

    if (list->columns) {
        int32_t column = list->top / list->rows;
        int32_t page = whole_columns(list);

        switch ((uint32_t) code) {
        case GUI_SB_LINEUP:
            column--;
            break;
        case GUI_SB_LINEDOWN:
            column++;
            break;
        case GUI_SB_PAGEUP:
            column -= page;
            break;
        case GUI_SB_PAGEDOWN:
            column += page;
            break;
        case GUI_SB_THUMBTRACK:
        case GUI_SB_THUMBPOSITION:
            column = thumb;
            break;
        case GUI_SB_TOP:
            column = 0;
            break;
        case GUI_SB_BOTTOM:
            column = (int32_t) list->count;
            break;
        default:
            return 0;
        }
        scroll_columns(call, hwnd, column);
        return 0;
    }

    int32_t left = list->left;

    switch ((uint32_t) code) {
    case GUI_SB_LINEUP:
        left--;
        break;
    case GUI_SB_LINEDOWN:
        left++;
        break;
    case GUI_SB_PAGEUP:
        left -= list->width;
        break;
    case GUI_SB_PAGEDOWN:
        left += list->width;
        break;
    case GUI_SB_THUMBTRACK:
    case GUI_SB_THUMBPOSITION:
        left = thumb;
        break;
    case GUI_SB_TOP:
        left = 0;
        break;
    case GUI_SB_BOTTOM:
        left = list->extent;
        break;
    default:
        return 0;
    }
    scroll_across(call, hwnd, left);

    return 0;
}

/*
 * The wheel moves the view and leaves the selection where it is: by items, by
 * columns where there are several, all that fit at most, or, where a
 * horizontal bar is all there is, across by characters, two thirds of the
 * width at most. With no bar the box stays. The answer is 1 whatever moved, so
 * no parent hears of it (PROVISIONAL).
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
static uint32_t on_wheel(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    const ListBox *box = box_of(hwnd);

    if (window == NULL || box == NULL) {
        return 0;
    }

    const GuiListBox *list = box->list;
    bool down = (window->style & WS_VSCROLL) != 0;
    bool across = !down && (window->style & WS_HSCROLL) != 0;
    int32_t character = system_character_width();
    int32_t page =
        down ? list->rows
             : (list->columns ? whole_columns(list) : list->width / 3 * 2 / character) + 1;
    int32_t steps;

    if (!user32_wheel_steps(wparam, page, &steps)) {
        return user32_def_window_proc(call, hwnd, WM_MOUSEWHEEL, wparam, lparam);
    }
    if (down) {
        scroll_rows(call, hwnd, list->top + steps);
    } else if (across && list->columns) {
        scroll_columns(call, hwnd, list->top / list->rows + steps);
    } else if (across) {
        scroll_across(call, hwnd, list->left + steps * character);
    }

    return 1;
}

uint32_t user32_listbox_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                  uint32_t wparam, uint32_t lparam)
{
    const ListBox *box = box_of(hwnd);

    switch (message) {
    case WM_CREATE:
        return on_create(call, hwnd);
    case WM_DESTROY:
        (void) tell_all_deleted(call, hwnd);
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case WM_NCDESTROY:
        user32_listbox_forget(hwnd);
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case WM_SETFONT:
        return on_set_font(call, hwnd, wparam, lparam);
    case WM_GETFONT:
        return user32_window_font(hwnd);
    case WM_SETREDRAW: {
        /* It never hides for it (PROVISIONAL), unlike DefWindowProc's windows. */
        ListBox *box = box_of(hwnd);
        GuiWindow *window = user32_window(hwnd);

        if (box != NULL) {
            box->redraw_off = wparam == 0;
            if (wparam != 0 && box->redraw_owed && window != NULL) {
                box->redraw_owed = false;
                user32_invalidate_client(window, window->client, true, false);
            }
        }
        return 0;
    }
    case WM_SIZE: {
        const ListBox *box = box_of(hwnd);

        /*
         * A dropped list keeps the height its combo box gave it, the WM_SIZE it
         * posted itself when it was made included (PROVISIONAL: Q33COMBO's and
         * Q39ODRAW's came while their lists were up).
         */
        bool dropped = box != NULL && box->combo != 0 && user32_combo_dropped(box->combo) &&
                       !user32_combo_simple(box->combo);

        /* One without a size is the one it posted itself. */
        fit(call, hwnd, !dropped && (box == NULL || box->combo == 0 || lparam == 0),
            lparam == 0 ? edge_over_border(user32_window(hwnd)) : 0);
        /*
         * A list box's size, the one it posts itself included, owes a paint
         * without an erase (Q38LBOX, settle: G SIZE, then G PAINT asking once).
         */
        GuiWindow *sized = user32_window(hwnd);

        box = box_of(hwnd);
        if (sized != NULL && box != NULL && box->combo == 0) {
            user32_invalidate(sized, sized->client, false, false);
        }
        return 0;
    }
    case WM_PAINT:
        return on_paint(call, hwnd);
    case WM_ERASEBKGND:
        return on_erase(call, hwnd, wparam);
    case WM_GETDLGCODE:
        return LISTBOX_DLGCODE;
    case WM_SETFOCUS:
        return on_focus(call, hwnd, true);
    case WM_KILLFOCUS:
        return on_focus(call, hwnd, false);
    case WM_LBUTTONDOWN:
        return on_button_down(call, hwnd, wparam, lparam);
    case WM_MOUSEMOVE:
        return on_mouse_move(call, hwnd, lparam);
    case WM_LBUTTONUP:
        return on_button_up(call, hwnd);
    case WM_LBUTTONDBLCLK:
        notify(call, hwnd, LBN_DBLCLK);
        return 0;
    case WM_KEYDOWN:
        return on_key_down(call, hwnd, wparam);
    case WM_CHAR:
        return on_char(call, hwnd, wparam);
    case WM_MOUSEACTIVATE: {
        /*
         * A dropped list activates nothing; CBS_SIMPLE's, a child of its box,
         * asks the box as any child does (Q33COMBO, simple).
         */
        const GuiWindow *window = user32_window(hwnd);

        return in_combo(hwnd) && window != NULL && window->parent != box_combo(hwnd)
                   ? MA_NOACTIVATE
                   : user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
    case WM_CAPTURECHANGED: {
        ListBox *tracked = box_of(hwnd);

        if (tracked != NULL && (uint32_t) lparam != hwnd) {
            tracked->tracking = false;
        }
        return 0;
    }
    case WM_VSCROLL:
        return on_vscroll(call, hwnd, wparam);
    case WM_HSCROLL:
        return on_hscroll(call, hwnd, wparam);
    case WM_MOUSEWHEEL:
        return on_wheel(call, hwnd, wparam, lparam);
    case LB_SETCOLUMNWIDTH: {
        ListBox *columned = box_of(hwnd);

        if (columned != NULL) {
            gui_listbox_set_column_width(columned->list, (int32_t) wparam);
            invalidate(hwnd);
            update_bar(call, hwnd);
        }
        return 0;
    }
    case LB_SETHORIZONTALEXTENT: {
        ListBox *wide = box_of(hwnd);

        if (wide != NULL) {
            gui_listbox_set_extent(wide->list, (int32_t) (wparam & 0xFFFFU));
            update_bar(call, hwnd);
        }
        return 0;
    }
    case LB_GETHORIZONTALEXTENT:
        return box != NULL ? (uint32_t) box->list->extent : 0;
    case LB_ITEMFROMPOINT:
        return box != NULL
                   ? gui_listbox_item_from_point(box->list, point_x(lparam), point_y(lparam))
                   : to_result(GUI_LB_ERR);
    case LB_INITSTORAGE: {
        ListBox *stored = box_of(hwnd);

        return stored != NULL ? to_result(gui_listbox_init_storage(stored->list, wparam))
                              : to_result(GUI_LB_ERR);
    }
    case LB_SETCOUNT:
        /* Only a box of LBS_NODATA items takes a count (Q38LBOX, setcount: -1). */
        return to_result(GUI_LB_ERR);
    case LB_SELECTSTRING:
        return on_select_string(call, hwnd, (int32_t) wparam, lparam);
    case LB_SETITEMHEIGHT:
        return on_set_item_height(call, hwnd, (int32_t) wparam, lparam & 0xFFFFU);
    case LB_SETTABSTOPS:
        return on_set_tab_stops(hwnd, wparam, lparam);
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

        int32_t old = list_box->list->selection;
        int32_t old_top = list_box->list->top;
        int32_t answer = gui_listbox_select(list_box->list, (int32_t) wparam);

        /* A box of several selected items takes none (Q38LBOX, setcursel: -1). */
        if (!several(list_box)) {
            show_selection(call, hwnd, old, old_top, false);
        }
        return to_result(answer);
    }
    case LB_SETSEL:
        return on_selection_call(call, hwnd, wparam != 0, (int32_t) lparam, (int32_t) lparam);
    case LB_SELITEMRANGE:
        return on_selection_call(call, hwnd, wparam != 0, (int32_t) (lparam & 0xFFFFU),
                                 (int32_t) (lparam >> 16));
    case LB_SELITEMRANGEEX:
        /* From the higher to the lower, the range is dropped (Q38LBOX, rangeex: 7 to 5). */
        return (int32_t) lparam >= (int32_t) wparam
                   ? on_selection_call(call, hwnd, true, (int32_t) wparam, (int32_t) lparam)
                   : on_selection_call(call, hwnd, false, (int32_t) lparam, (int32_t) wparam);
    case LB_GETSEL:
        return box != NULL ? to_result(gui_listbox_get_sel(box->list, (int32_t) wparam))
                           : to_result(GUI_LB_ERR);
    case LB_GETSELCOUNT:
        return box != NULL ? to_result(gui_listbox_selected_count(box->list))
                           : to_result(GUI_LB_ERR);
    case LB_GETSELITEMS:
        return on_get_selected(hwnd, (int32_t) wparam, lparam);
    case LB_SETANCHORINDEX: {
        ListBox *anchored = box_of(hwnd);

        return anchored != NULL
                   ? to_result(gui_listbox_set_anchor(anchored->list, (int32_t) wparam))
                   : to_result(GUI_LB_ERR);
    }
    case LB_GETANCHORINDEX:
        return box != NULL ? to_result(box->list->anchor) : to_result(GUI_LB_ERR);
    case USER32_LIST_FOCUS_GAINED: {
        /* Its combo box gained the focus: answered with the caret's row (Q33COMBO, focus). */
        ListBox *shown = box_of(hwnd);

        if (shown == NULL) {
            return 0;
        }
        shown->caret_shown = true;
        return to_result(shown->list->caret);
    }
    case USER32_LIST_FOCUS_LOST: {
        ListBox *hidden = box_of(hwnd);

        if (hidden != NULL) {
            hidden->caret_shown = false;
        }
        return 0;
    }
    case USER32_LIST_FOLLOW_BEGIN:
        return on_track(call, hwnd, true, wparam != 0, lparam);
    case USER32_LIST_FOLLOW_END:
        return on_track(call, hwnd, false, wparam != 0, 0);
    case LB_GETCURSEL:
        return box != NULL ? to_result(gui_listbox_current(box->list)) : to_result(GUI_LB_ERR);
    case LB_GETTEXT:
        return on_get_text(hwnd, (int32_t) wparam, lparam);
    case LB_GETTEXTLEN:
        return box != NULL ? to_result(gui_listbox_text_length(box->list, (int32_t) wparam))
                           : to_result(GUI_LB_ERR);
    case LB_GETCOUNT:
        return box != NULL ? box->list->count : 0;
    case LB_GETTOPINDEX:
        return box != NULL ? to_result(box->list->top) : 0;
    case LB_FINDSTRING:
        return on_find(hwnd, (int32_t) wparam, lparam, false);
    case LB_FINDSTRINGEXACT:
        return on_find(hwnd, (int32_t) wparam, lparam, true);
    case LB_SETTOPINDEX:
        return on_set_top(call, hwnd, (int32_t) wparam);
    case LB_GETITEMRECT:
        return on_item_rect(hwnd, (int32_t) wparam, lparam);
    case LB_GETITEMDATA:
        return box != NULL ? to_result(gui_listbox_data(box->list, (int32_t) wparam))
                           : to_result(GUI_LB_ERR);
    case LB_SETITEMDATA: {
        ListBox *list_box = box_of(hwnd);

        return list_box != NULL
                   ? to_result(gui_listbox_set_data(list_box->list, (int32_t) wparam, lparam))
                   : to_result(GUI_LB_ERR);
    }
    case LB_SETCARETINDEX: {
        /*
         * A single selection's own row answers LB_ERR; any other row takes
         * the caret and answers 0 (Q33COMBO: after SETCURSEL(-1) 0, after
         * SETCURSEL of that row -1).
         */
        ListBox *moved = box_of(hwnd);
        int32_t index = (int32_t) wparam;

        if (moved != NULL && several(moved)) {
            int32_t answer = gui_listbox_set_caret(moved->list, index);

            if (answer == 0) {
                invalidate(hwnd);
            }
            return to_result(answer);
        }
        if (moved == NULL || index < 0 || index >= (int32_t) moved->list->count ||
            index == moved->list->selection) {
            return to_result(GUI_LB_ERR);
        }
        moved->list->caret = index;
        return 0;
    }
    case LB_GETCARETINDEX:
        return box != NULL ? to_result(gui_listbox_caret(box->list)) : 0;
    case LB_GETITEMHEIGHT:
        return box != NULL ? to_result(gui_listbox_item_height(box->list, (int32_t) wparam))
                           : to_result(GUI_LB_ERR);
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
