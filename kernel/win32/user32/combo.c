/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1997 Alex Korobka (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "gui_combo.h"
#include "gui_edge.h"
#include "gui_frame.h"
#include "gui_gdi.h"
#include "gui_paint.h"
#include "libk.h"
#include "process.h"
#include "text.h"
#include "user32_internal.h"

/*
 * The COMBOBOX system class (ADR-137): a field above a list, built from the
 * system's own EDIT and LISTBOX.
 *
 * - CBS_SIMPLE keeps an edit over a list that is always there.
 * - CBS_DROPDOWN keeps an edit beside a button, and a list that drops below
 *   the box, or above it where the screen ends.
 * - CBS_DROPDOWNLIST shows the chosen item in a field the box draws itself,
 *   and drops its list from the field as from the button.
 *
 * A drop-down's list is a "ComboLBox": a child of the desktop, owned by
 * nobody, made topmost as it first drops and shown without the activation,
 * holding the capture while it is down, so that a press anywhere comes to
 * it. There is no modal loop. The box drives the list and the edit by their
 * own messages and a few private ones (Q33COMBO: start and end tracking,
 * the caret on and off, the edit's loss of the focus), and passes on what
 * they say as CBN_ notifications, in Windows 95's order; their colour
 * requests go to the box's parent. Keys reach the list from the edit, or
 * from the box itself for CBS_DROPDOWNLIST.
 */

/* The boxes alive at once: seventeen folder windows hold an address box each (SHOTSV5). */
#define COMBO_CAPACITY 64U
#define COMBO_LIST_ID 1000U
#define COMBO_EDIT_ID 1001U
#define COMBO_TEXT_SIZE 256U
/* Where an item's text starts in the field drawn for CBS_DROPDOWNLIST (PROVISIONAL). */
#define COMBO_TEXT_X 2

#define CBS_OWNERDRAWFIXED 0x0010U
#define CBS_OWNERDRAWVARIABLE 0x0020U
#define CBS_AUTOHSCROLL 0x0040U
#define CBS_SORT 0x0100U
#define CBS_HASSTRINGS 0x0200U
#define CBS_NOINTEGRALHEIGHT 0x0400U
#define CBS_DISABLENOSCROLL 0x0800U

#define LBS_NOTIFY 0x0001U
#define LBS_SORT 0x0002U
#define LBS_HASSTRINGS 0x0040U
#define LBS_NOINTEGRALHEIGHT 0x0100U
#define LBS_DISABLENOSCROLL 0x1000U
#define LBS_COMBOBOX 0x8000U

#define WS_EX_TOOLWINDOW 0x00000080U

#define LB_ADDSTRING 0x0180U
#define LB_DIR 0x018DU
#define LB_INSERTSTRING 0x0181U
#define LB_DELETESTRING 0x0182U
#define LB_RESETCONTENT 0x0184U
#define LB_SETCURSEL 0x0186U
#define LB_GETCURSEL 0x0188U
#define LB_GETTEXT 0x0189U
#define LB_GETTEXTLEN 0x018AU
#define LB_GETCOUNT 0x018BU
#define LB_SELECTSTRING 0x018CU
#define LB_FINDSTRING 0x018FU
#define LB_GETITEMDATA 0x0199U
#define LB_SETITEMDATA 0x019AU
#define LB_SETTOPINDEX 0x0197U
#define LB_SETCARETINDEX 0x019EU
#define LB_SETITEMHEIGHT 0x01A0U
#define LB_GETITEMHEIGHT 0x01A1U
#define LB_FINDSTRINGEXACT 0x01A2U
#define LBN_SELCHANGE 1U
#define LBN_DBLCLK 2U

#define CB_GETEDITSEL 0x0140U
#define CB_LIMITTEXT 0x0141U
#define CB_SETEDITSEL 0x0142U
#define CB_ADDSTRING 0x0143U
#define CB_DIR 0x0145U
#define CB_DELETESTRING 0x0144U
#define CB_GETCOUNT 0x0146U
#define CB_GETCURSEL 0x0147U
#define CB_GETLBTEXT 0x0148U
#define CB_GETLBTEXTLEN 0x0149U
#define CB_INSERTSTRING 0x014AU
#define CB_RESETCONTENT 0x014BU
#define CB_FINDSTRING 0x014CU
#define CB_SELECTSTRING 0x014DU
#define CB_SETCURSEL 0x014EU
#define CB_SHOWDROPDOWN 0x014FU
#define CB_GETITEMDATA 0x0150U
#define CB_SETITEMDATA 0x0151U
#define CB_GETDROPPEDCONTROLRECT 0x0152U
#define CB_SETITEMHEIGHT 0x0153U
#define CB_GETITEMHEIGHT 0x0154U
#define CB_SETEXTENDEDUI 0x0155U
#define CB_GETEXTENDEDUI 0x0156U
#define CB_GETDROPPEDSTATE 0x0157U
#define CB_FINDSTRINGEXACT 0x0158U
#define CB_ERR 0xFFFFFFFFU

#define CBN_SELCHANGE 1U
#define CBN_DBLCLK 2U
#define CBN_SETFOCUS 3U
#define CBN_KILLFOCUS 4U
#define CBN_EDITCHANGE 5U
#define CBN_EDITUPDATE 6U
#define CBN_DROPDOWN 7U
#define CBN_CLOSEUP 8U
#define CBN_SELENDOK 9U
#define CBN_SELENDCANCEL 10U

#define COMBO_DLGCODE (DLGC_WANTARROWS | DLGC_WANTCHARS)

typedef struct Combo
{
    /* 0 while the slot is free. */
    uint32_t hwnd;
    uint32_t owner_pid;
    uint32_t kind;
    uint32_t edit;
    uint32_t list;
    /* The selection field's height, which CB_GETITEMHEIGHT(-1) answers. */
    int32_t field;
    /*
     * The list's height: what the box was made with, less its field as it
     * was made, kept through font and field changes (Q33COMBO, ht: droph
     * 120 with the system font, 101 = 21 + 80 after a dialog's).
     */
    int32_t list_height;
    /* The selection the list had as it dropped, put back if it goes up unchosen. */
    int32_t dropped_index;
    bool dropped;
    /* A press on the button holds the capture until it is let go or moves into the list. */
    bool pressing;
    bool button_down;
    bool extended_ui;
    bool focused;
    /* A key moved the dropped list's selection: its CBN_SELCHANGE leaves the list down. */
    bool keep_open;
    /* The box sets its own edit's text: what the edit says of that is not passed on. */
    uint32_t quiet;
    /* The box sizes itself and places its parts: the WM_SIZE that comes back is its own. */
    bool placing;
} Combo;

static Combo combos[COMBO_CAPACITY];

static Combo *combo_of(uint32_t hwnd)
{
    for (uint32_t index = 0; index < COMBO_CAPACITY; index++) {
        if (hwnd != 0 && combos[index].hwnd == hwnd) {
            return &combos[index];
        }
    }

    return NULL;
}

static Combo *combo_with_edit(uint32_t edit)
{
    for (uint32_t index = 0; index < COMBO_CAPACITY; index++) {
        if (edit != 0 && combos[index].hwnd != 0 && combos[index].edit == edit) {
            return &combos[index];
        }
    }

    return NULL;
}

void user32_combo_forget(uint32_t hwnd)
{
    Combo *combo = combo_of(hwnd);

    if (combo != NULL) {
        memset(combo, 0, sizeof(*combo));
    }
}

void user32_combo_release_owner(uint32_t pid)
{
    for (uint32_t index = 0; index < COMBO_CAPACITY; index++) {
        if (combos[index].hwnd != 0 && combos[index].owner_pid == pid) {
            memset(&combos[index], 0, sizeof(combos[index]));
        }
    }
}

uint32_t user32_combo_live(void)
{
    uint32_t live = 0;

    for (uint32_t index = 0; index < COMBO_CAPACITY; index++) {
        live += combos[index].hwnd != 0 ? 1U : 0U;
    }

    return live;
}

bool user32_combo_dropped(uint32_t combo)
{
    const Combo *state = combo_of(combo);

    return state != NULL && state->dropped;
}

bool user32_combo_simple(uint32_t combo)
{
    const Combo *state = combo_of(combo);

    return state != NULL && state->kind == GUI_CBS_SIMPLE;
}

static uint32_t pack(uint32_t low, uint32_t high)
{
    return (low & 0xFFFFU) | (high << 16);
}

static void notify(const GuiCall *call, uint32_t hwnd, uint32_t code)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->parent != 0) {
        user32_send(call, window->parent, WM_COMMAND, pack(window->id, code), hwnd, NULL);
    }
}

static void draw_item_now(const GuiCall *call, uint32_t hwnd);

static int32_t closed_height(const Combo *combo)
{
    return gui_combo_closed_height(combo->field);
}

static GuiComboLayout layout_of(const Combo *combo, const GuiWindow *window)
{
    return gui_combo_layout(combo->kind, window->client.right - window->client.left, combo->field);
}

/* CBS_SIMPLE's list, under the field, as tall as the box's list is (it fits itself to its rows). */
/* A CBS_SIMPLE box's list's sunken frame, top and bottom (WS_EX_CLIENTEDGE). */
#define SIMPLE_LIST_FRAME 4

static RECT simple_list_rect(const Combo *combo, const GuiWindow *window)
{
    int32_t top = closed_height(combo);

    return (RECT) {0, top, window->client.right - window->client.left, top + combo->list_height};
}

/* A part of the box's client, on the screen. */
static RECT on_screen(const GuiWindow *window, RECT part)
{
    return gui_rect_offset(part, window->client.left, window->client.top);
}

/*
 * The box's own height and its parts' places, again after a font or a field
 * height changed: a drop-down is as tall as its field and frame, the edit
 * sits in the field, and CBS_SIMPLE's list goes under it, as tall as before
 * (Q33COMBO, kid: cs's list at 21 after the dialog's font, 69 high).
 */
static void place_parts(const GuiCall *call, uint32_t hwnd, bool list_too)
{
    Combo *combo = combo_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (combo == NULL || window == NULL || combo->placing) {
        return;
    }

    combo->placing = true;
    if (combo->kind != GUI_CBS_SIMPLE &&
        window->window.bottom - window->window.top != closed_height(combo)) {
        RECT placed = window->window;

        placed.bottom = placed.top + closed_height(combo);
        user32_place_window(call, hwnd, placed, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    combo = combo_of(hwnd);
    window = user32_window(hwnd);
    if (combo == NULL || window == NULL) {
        return;
    }

    GuiComboLayout layout = layout_of(combo, window);
    uint32_t edit = combo->edit;
    uint32_t list = combo->kind == GUI_CBS_SIMPLE && list_too ? combo->list : 0;

    if (edit != 0) {
        user32_place_window(call, edit, on_screen(window, layout.edit),
                            SWP_NOZORDER | SWP_NOACTIVATE);
    }
    window = user32_window(hwnd);
    combo = combo_of(hwnd);
    if (list != 0 && window != NULL && combo != NULL) {
        user32_place_window(call, list, on_screen(window, simple_list_rect(combo, window)),
                            SWP_NOZORDER | SWP_NOACTIVATE);
    }

    combo = combo_of(hwnd);
    if (combo != NULL) {
        combo->placing = false;
    }
}

/*
 * A CBS_SIMPLE box given another size gives its list the room under its field
 * at once, cut to whole rows (Q100LIST, cs2: placed 150 high, its list 121),
 * and the box's width. A program that makes the box end where its list does, as
 * Visual Basic's does, reads the list's place back in its own WM_SIZE.
 */
static void fit_simple_list(const GuiCall *call, uint32_t hwnd)
{
    Combo *combo = combo_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);
    const GuiWindow *list = combo != NULL ? user32_window(combo->list) : NULL;

    if (window == NULL || list == NULL || combo->placing || combo->kind != GUI_CBS_SIMPLE) {
        return;
    }

    int32_t room = window->window.bottom - window->window.top - closed_height(combo);
    int32_t width = window->client.right - window->client.left;

    room = room > 0 ? room : 0;
    if (room == combo->list_height && width == list->window.right - list->window.left) {
        return;
    }
    combo->list_height = room;

    RECT part = simple_list_rect(combo, window);

    part.bottom = part.top + user32_listbox_cut_height(combo->list, room);
    user32_place_window(call, combo->list, on_screen(window, part), SWP_NOZORDER | SWP_NOACTIVATE);
}

static uint32_t create_part(const GuiCall *call, uint32_t hwnd, const char *class_name,
                            uint32_t style, uint32_t ex_style, RECT rect, uint32_t parent,
                            uint32_t id)
{
    uint32_t module = user32_window(hwnd)->instance;
    User32Create request = {
        .ex_style = ex_style,
        .window_class =
            gui_class_find(&user32_desktop()->classes, call->context.pid, class_name, module),
        .style = style,
        .x = rect.left,
        .y = rect.top,
        .width = rect.right - rect.left,
        .height = rect.bottom - rect.top,
        .parent = parent,
        .menu = parent != 0 ? id : 0,
        .instance = module,
        .name = "",
        .class_name = class_name,
    };

    return user32_create_window(call, &request);
}

/*
 * A combo box draws no scroll bar or border of its own: its WS_VSCROLL is its
 * list's. The window's style loses them before its frame is worked out, and
 * keeps them where the box finds them as it makes its parts (Q33COMBO,
 * dstruct: a box made 0x50210001 is 0x50010201, CBS_HASSTRINGS added).
 */
#define COMBO_FRAME_BITS (WS_VSCROLL | WS_HSCROLL | WS_BORDER)

static uint32_t on_nccreate(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    GuiWindow *window = user32_window(hwnd);

    /*
     * Nor a sunken edge: the client edge a DS_3DLOOK dialog makes of a box's
     * WS_BORDER is taken off too, the box drawing its own (86R:80, 87, 433, 460:
     * the Open box's types and drives, the Font box's colours and scripts,
     * ex 0x4).
     */
    if (window != NULL) {
        window->control_state = window->style & COMBO_FRAME_BITS;
        window->style &= ~COMBO_FRAME_BITS;
        window->ex_style &= ~WS_EX_CLIENTEDGE;
        window->client = user32_client_of(window, window->window);
    }

    return user32_def_window_proc(call, hwnd, WM_NCCREATE, wparam, lparam);
}

/*
 * The box keeps a slot, then makes its parts, its list first, then the edit
 * for CBS_SIMPLE and CBS_DROPDOWN (Q33COMBO, kid: GW_CHILD names the list):
 * CBS_SIMPLE's list a child under its field, a drop-down's a hidden child
 * of the desktop window, with no owner, made over everything as a new
 * top-level window is (lbox). The edit is ES_NOHIDESEL and the box's own
 * 0x200, with ES_AUTOHSCROLL for CBS_AUTOHSCROLL; the box takes
 * CBS_HASSTRINGS unless it draws its own items. A drop-down is cut to its
 * field's height.
 */
/*
 * An owner-drawn box asks its owner how high its field is, as item -1, then
 * how high a fixed list's rows are, before its parent hears it was made
 * (Q39ODRAW, create: 18 then 16 asked, 20 and 15 answered).
 */
static void measure_parts(const GuiCall *call, uint32_t hwnd, int32_t *row_height)
{
    const GuiWindow *window = user32_window(hwnd);
    Combo *combo = combo_of(hwnd);

    if (window == NULL || combo == NULL) {
        return;
    }

    uint32_t id = window->id & 0xFFFFU;
    uint32_t parent = window->parent;
    bool fixed = (window->style & CBS_OWNERDRAWFIXED) != 0;
    MEASUREITEMSTRUCT field = {ODT_COMBOBOX, id, 0xFFFFFFFFU, 0, (uint32_t) combo->field, 0};

    if (user32_measure_item(call, parent, id, &field)) {
        combo = combo_of(hwnd);
        if (combo != NULL && field.itemHeight != 0) {
            combo->field = (int32_t) field.itemHeight;
        }
    }
    if (fixed) {
        MEASUREITEMSTRUCT row = {ODT_COMBOBOX, id, 0, 0, (uint32_t) *row_height, 0};

        if (user32_measure_item(call, parent, id, &row) && row.itemHeight != 0) {
            *row_height = (int32_t) row.itemHeight;
        }
    }
}

static uint32_t on_create(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);
    Combo *combo = NULL;

    for (uint32_t index = 0; window != NULL && index < COMBO_CAPACITY; index++) {
        if (combos[index].hwnd == 0) {
            combo = &combos[index];
            break;
        }
    }
    if (combo == NULL) {
        return 0xFFFFFFFFU;
    }
    if ((window->style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) == 0) {
        window->style |= CBS_HASSTRINGS;
    }

    uint32_t style = window->style | window->control_state;
    uint32_t kind = style & GUI_CBS_KIND_MASK;
    int32_t width = window->window.right - window->window.left;

    memset(combo, 0, sizeof(*combo));
    combo->hwnd = hwnd;
    combo->owner_pid = window->owner_pid;
    combo->kind = kind == 0 ? GUI_CBS_SIMPLE : kind;

    GfxFace face = user32_window_face(window);
    int32_t row_height = gfx_face_height(&face);

    combo->field = gui_combo_field_height(row_height);
    if ((style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) != 0) {
        measure_parts(call, hwnd, &row_height);
        window = user32_window(hwnd);
        combo = combo_of(hwnd);
        if (window == NULL || combo == NULL) {
            return 0xFFFFFFFFU;
        }
    }
    combo->list_height = window->window.bottom - window->window.top - closed_height(combo);
    if (combo->list_height < 0) {
        combo->list_height = 0;
    }
    combo->dropped_index = -1;

    /*
     * An owner-drawn CBS_SIMPLE box whose rows are of one height is cut, as
     * it is made, to its field and its list's whole rows, the list's frame
     * counted: the Font box's families and sizes, made 124 high, are 116,
     * seven rows of 13, while its styles, drawn by the box, stay 124
     * (86R:380, 399, 408; PROVISIONAL past it).
     */
    bool cut = (style & CBS_OWNERDRAWFIXED) != 0 && combo->kind == GUI_CBS_SIMPLE &&
               (style & CBS_NOINTEGRALHEIGHT) == 0 && row_height > 0 &&
               combo->list_height > SIMPLE_LIST_FRAME + row_height;

    if (cut) {
        int32_t rows = (combo->list_height - SIMPLE_LIST_FRAME) / row_height;
        RECT placed = window->window;

        combo->list_height = SIMPLE_LIST_FRAME + rows * row_height;
        placed.bottom = placed.top + closed_height(combo) + combo->list_height;
        if (placed.bottom != window->window.bottom) {
            user32_place_window(call, hwnd, placed, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            window = user32_window(hwnd);
            combo = combo_of(hwnd);
            if (window == NULL || combo == NULL) {
                return 0xFFFFFFFFU;
            }
        }
    }

    uint32_t list_style = LBS_NOTIFY | LBS_COMBOBOX | (style & WS_VSCROLL) |
                          (style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) |
                          ((style & CBS_HASSTRINGS) != 0 ? LBS_HASSTRINGS : 0) |
                          ((style & CBS_SORT) != 0 ? LBS_SORT : 0) |
                          ((style & CBS_NOINTEGRALHEIGHT) != 0 ? LBS_NOINTEGRALHEIGHT : 0) |
                          ((style & CBS_DISABLENOSCROLL) != 0 ? LBS_DISABLENOSCROLL : 0);
    uint32_t kind_now = combo->kind;
    RECT list_rect = simple_list_rect(combo, window);
    uint32_t edit = 0;
    uint32_t list;

    if (kind_now == GUI_CBS_SIMPLE) {
        list = create_part(call, hwnd, "ComboLBox",
                           WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | list_style, WS_EX_CLIENTEDGE,
                           list_rect, hwnd, COMBO_LIST_ID);
    } else {
        list = create_part(call, hwnd, "ComboLBox",
                           WS_CHILD | WS_CLIPSIBLINGS | WS_BORDER | list_style, WS_EX_TOOLWINDOW,
                           (RECT) {0, 0, width, list_rect.bottom - list_rect.top},
                           USER32_DESKTOP_WINDOW, 0);
    }

    GuiWindow *made = user32_window(list);

    combo = combo_of(hwnd);
    if (list == 0 || made == NULL || combo == NULL) {
        return 0xFFFFFFFFU;
    }
    made->id = COMBO_LIST_ID;
    combo->list = list;
    user32_listbox_attach(list, hwnd);
    if ((style & CBS_OWNERDRAWFIXED) != 0) {
        user32_listbox_set_row_height(list, row_height);
    }
    /* Cut in the font it was made with, the list takes its rows' height back. */
    window = user32_window(hwnd);
    if (cut && window != NULL) {
        user32_place_window(call, list, on_screen(window, simple_list_rect(combo, window)),
                            SWP_NOZORDER | SWP_NOACTIVATE);
    }

    window = user32_window(hwnd);
    if (kind_now != GUI_CBS_DROPDOWNLIST && window != NULL) {
        GuiComboLayout layout = layout_of(combo, window);

        edit = create_part(call, hwnd, "Edit",
                           WS_CHILD | WS_VISIBLE | ES_NOHIDESEL | ES_COMBO |
                               ((style & CBS_AUTOHSCROLL) != 0 ? ES_AUTOHSCROLL : 0),
                           0, layout.edit, hwnd, COMBO_EDIT_ID);
        combo = combo_of(hwnd);
        if (edit == 0 || combo == NULL) {
            return 0xFFFFFFFFU;
        }
        combo->edit = edit;
    }
    /* The list stays as it fitted itself when it was made (Q33COMBO, kid: m501's 84 of 96). */
    place_parts(call, hwnd, false);

    return 0;
}

/*
 * What the list asks its owner, the box passes on to its own parent, the
 * structure first made the box's: ODT_COMBOBOX, the box's id and window
 * (Q33COMBO, cb_reset: the list's WM_DELETEITEM, then the box's; Q39ODRAW:
 * t=3, id=3, the box).
 */
static uint32_t forward_owner_draw(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                   uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t answer = 0;
    uint32_t fields[12];
    uint32_t size = message == WM_DRAWITEM      ? sizeof(DRAWITEMSTRUCT)
                    : message == WM_MEASUREITEM ? sizeof(MEASUREITEMSTRUCT)
                    : message == WM_COMPAREITEM ? sizeof(COMPAREITEMSTRUCT)
                                                : sizeof(DELETEITEMSTRUCT);
    void *structure = (void *) (uintptr_t) lparam;

    if (window == NULL || window->parent == 0 || !process_copy_in(fields, structure, size)) {
        return 0;
    }
    fields[0] = ODT_COMBOBOX;
    fields[1] = window->id & 0xFFFFU;
    if (message == WM_DRAWITEM) {
        fields[5] = hwnd;
    } else if (message == WM_COMPAREITEM) {
        fields[2] = hwnd;
    } else if (message == WM_DELETEITEM) {
        fields[3] = hwnd;
    }
    if (!process_copy_out(structure, fields, size)) {
        return 0;
    }
    (void) user32_send(call, window->parent, message, window->id & 0xFFFFU, lparam, &answer);

    return answer;
}

/*
 * The box's last message destroys its dropped list, which is not its child,
 * and is answered with 1 (Q33COMBO, destroy: DESTROY and NCDESTROY of the
 * list inside the box's NCDESTROY).
 */
static uint32_t on_nc_destroy(const GuiCall *call, uint32_t hwnd)
{
    const Combo *combo = combo_of(hwnd);

    if (combo != NULL && combo->kind != GUI_CBS_SIMPLE && combo->list != 0) {
        uint32_t list = combo->list;

        if (user32_desktop()->capture == list) {
            user32_release_capture(call);
        }
        (void) user32_destroy_window(call, list);
    }
    user32_combo_forget(hwnd);
    (void) user32_def_window_proc(call, hwnd, WM_NCDESTROY, 0, 0);

    return 1;
}

/*
 * A font makes the field two taller than its text, and the box and its
 * parts follow (Q35FONT ctlm: fields of 18, 15 and 22 for text of 16, 13
 * and 20).
 */
static uint32_t on_set_font(const GuiCall *call, uint32_t hwnd, uint32_t font, uint32_t redraw)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return 0;
    }

    uint32_t edit = combo->edit;
    uint32_t list = combo->list;

    user32_set_window_font(hwnd, font, false);

    GfxFace face = user32_window_face(user32_window(hwnd));
    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL && (window->style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) == 0) {
        combo->field = gui_combo_field_height(gfx_face_height(&face));
    }
    if (edit != 0) {
        user32_send(call, edit, WM_SETFONT, font, FALSE, NULL);
    }
    if (list != 0) {
        user32_send(call, list, WM_SETFONT, font, FALSE, NULL);
    }
    place_parts(call, hwnd, true);
    if (redraw != 0) {
        GuiWindow *shown = user32_window(hwnd);

        if (shown != NULL) {
            user32_invalidate(shown, shown->window, true, true);
        }
    }

    return 0;
}

/* ---- the field ------------------------------------------------------------ */

/*
 * CBS_DROPDOWNLIST's item asked of its list by message: which is selected,
 * then its text's length and its text (Q33COMBO, l_field).
 */
static void ask_item(const GuiCall *call, uint32_t list)
{
    uint32_t selection = 0xFFFFFFFFU;
    uint32_t length = 0xFFFFFFFFU;
    char text[COMBO_TEXT_SIZE];

    (void) user32_send(call, list, LB_GETCURSEL, 0, 0, &selection);
    if ((int32_t) selection < 0 || user32_window(list) == NULL) {
        return;
    }
    (void) user32_send(call, list, LB_GETTEXTLEN, selection, 0, &length);
    if (length == 0xFFFFFFFFU || length >= sizeof(text)) {
        return;
    }
    memset(text, 0, sizeof(text));
    (void) user32_send_with(call, list, LB_GETTEXT, selection, text, length + 1, NULL, NULL);
}

/*
 * The focus rectangle round a highlighted field: DrawFocusRect over the
 * highlight, with the DC still in the highlight's colours, XORs the
 * background colour where x+y counted from the box's corner is odd and the
 * text colour where it is even; navy XOR navy is black and navy XOR white
 * is FFFF7F (Q33COMBO, cl_focus).
 */
static void draw_focus_ring(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                            RECT ring)
{
    for (int32_t y = ring.top; y < ring.bottom; y++) {
        for (int32_t x = ring.left; x < ring.right; x++) {
            bool edge =
                y == ring.top || y == ring.bottom - 1 || x == ring.left || x == ring.right - 1;
            bool odd = ((x - window->client.left) + (y - window->client.top)) % 2 != 0;
            RECT dot = {x, y, x + 1, y + 1};

            if (edge) {
                gui_paint_fill(surface, visible, dot,
                               odd ? GFX_RGB(0x00, 0x00, 0x00) : GFX_RGB(0xFF, 0xFF, 0x7F));
            }
        }
    }
}

/*
 * The field asks the box's parent for its brush, naming the box; a
 * drop-down list asks again for its item, after it reads which is selected
 * (Q33COMBO, dlg and find: PAINT cl, CTLCOLOREDIT, LB_GETCURSEL,
 * CTLCOLOREDIT).
 */
static void draw(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool from_paint)
{
    const GuiWindow *window = user32_window(hwnd);
    const Combo *combo = combo_of(hwnd);
    uint32_t brush = 0;

    if (window == NULL || combo == NULL) {
        return;
    }

    uint32_t parent = window->parent;
    uint32_t list = combo->list;
    bool drop_list = combo->kind == GUI_CBS_DROPDOWNLIST;

    user32_dc_select_window_font(hdc, window);
    if (parent != 0) {
        user32_send(call, parent, WM_CTLCOLOREDIT, hdc, hwnd, &brush);
    }
    if (drop_list && list != 0 && from_paint) {
        if ((window->style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) == 0) {
            ask_item(call, list);
        }
        if (parent != 0 && user32_window(hwnd) != NULL) {
            user32_send(call, parent, WM_CTLCOLOREDIT, hdc, hwnd, &brush);
        }
    }

    window = user32_window(hwnd);
    combo = combo_of(hwnd);

    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || combo == NULL || dc == NULL || surface == NULL) {
        return;
    }

    GuiComboLayout layout = layout_of(combo, window);
    RECT field = on_screen(window, layout.field);
    RECT text = on_screen(window, layout.text);
    RECT button = on_screen(window, layout.button);
    GfxColor fill;
    GuiRegion visible;
    bool disabled = (window->style & WS_DISABLED) != 0;
    bool highlighted = combo->kind == GUI_CBS_DROPDOWNLIST && combo->focused && !combo->dropped;
    char item[COMBO_TEXT_SIZE];
    int32_t selection = user32_listbox_selection(combo->list);
    bool owner_drawn = (window->style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) != 0;
    bool has_item = combo->kind == GUI_CBS_DROPDOWNLIST && selection >= 0 && !owner_drawn &&
                    user32_listbox_item_text(combo->list, selection, item, sizeof(item));

    if (!user32_brush_color(dc, brush, &fill)) {
        fill = gui_system_color(disabled ? GUI_COLOR_BTNFACE : GUI_COLOR_WINDOW);
    }

    user32_visible(window, dc->clip, &visible);
    gui_region_intersect(&visible, window->client);
    user32_draw_begin(&visible);
    for (uint32_t index = 0; index < visible.count; index++) {
        GfxRect limit = gfx_rect(visible.rects[index].left, visible.rects[index].top,
                                 visible.rects[index].right, visible.rects[index].bottom);
        RECT edge = field;

        (void) gui_edge_draw(surface, &limit, &edge, GUI_EDGE_SUNKEN, GUI_BF_RECT);
        if (combo->kind != GUI_CBS_SIMPLE) {
            RECT drawn = button;

            (void) gui_edge_frame_control(surface, &limit, &drawn, GUI_DFC_SCROLL,
                                          GUI_DFCS_SCROLLCOMBOBOX |
                                              (combo->button_down ? GUI_DFCS_PUSHED : 0) |
                                              (disabled ? GUI_DFCS_INACTIVE : 0));
        }
    }
    /* Inside the edge, round the edit too, the field is the brush's (Q33COMBO, cd_shut). */
    if (owner_drawn) {
        user32_fill_through(surface, dc, &visible, text, fill);
    } else {
        gui_paint_fill(surface, &visible, text, fill);
    }
    if (combo->kind == GUI_CBS_DROPDOWNLIST) {
        GfxColor background = highlighted ? gui_system_color(GUI_COLOR_HIGHLIGHT) : fill;
        GfxColor foreground =
            highlighted ? gui_system_color(GUI_COLOR_HIGHLIGHTTEXT) : dc->text_color;

        RECT band = {text.left + 1, text.top + 1, text.right - 1, text.bottom - 1};

        if (highlighted && !owner_drawn) {
            gui_paint_fill(surface, &visible, band, background);
        }
        if (has_item) {
            GfxFace face = user32_window_face(window);

            gui_paint_text(surface, &visible, text.left + COMBO_TEXT_X,
                           text.top + (text.bottom - text.top - gfx_face_height(&face)) / 2, &face,
                           item, (uint32_t) strlen(item), foreground, &background);
        }
        if (highlighted && !owner_drawn) {
            draw_focus_ring(surface, &visible, window, band);
        }
    }
    user32_draw_end();

    /*
     * An owner-drawn drop-down list's owner draws the field's item, as the
     * field (ODS_COMBOBOXEDIT), selected and focused while it is highlighted;
     * no item is -1 with CB_ERR's value (Q39ODRAW, show and cf_drop). A
     * drop-down's field is its edit control, which draws itself: its owner
     * draws only the list's rows (Q100CBDD: no WM_DRAWITEM names its field).
     */
    if (owner_drawn && combo->kind == GUI_CBS_DROPDOWNLIST) {
        DRAWITEMSTRUCT drawn = {ODT_COMBOBOX,
                                window->id & 0xFFFFU,
                                (uint32_t) selection,
                                ODA_DRAWENTIRE,
                                ODS_COMBOBOXEDIT | (highlighted ? ODS_SELECTED | ODS_FOCUS : 0U) |
                                    (disabled ? ODS_DISABLED : 0U),
                                hwnd,
                                hdc,
                                {layout.text.left + 1, layout.text.top + 1, layout.text.right - 1,
                                 layout.text.bottom - 1},
                                selection >= 0 ? user32_listbox_item_data(combo->list, selection)
                                               : 0xFFFFFFFFU};

        user32_draw_item(call, window->parent, &drawn);
    }
}

static void draw_now(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    uint32_t hdc = user32_control_dc(call, hwnd);

    if (hdc != 0) {
        draw(call, hwnd, hdc, false);
        user32_end_paint(call, hdc);
    }
}

static uint32_t on_paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    if (hdc != 0) {
        draw(call, hwnd, hdc, true);
        user32_end_paint(call, hdc);
    }

    /* Windows 95's box answers its WM_PAINT with 1 (Q33COMBO, dlg). */
    return 1;
}

/* ---- the text it shows ---------------------------------------------------- */

/*
 * What the box asks its edit and its list, it asks by message, as Windows
 * 95's does, so a program that subclasses them sees it (Q33COMBO).
 */
static uint32_t ask(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                    uint32_t lparam)
{
    uint32_t answer = CB_ERR;

    if (hwnd != 0) {
        (void) user32_send(call, hwnd, message, wparam, lparam, &answer);
    }

    return answer;
}

/* A string handed to the list, on the program's stack for the call. */
static uint32_t ask_with_text(const GuiCall *call, uint32_t list, uint32_t message, uint32_t wparam,
                              const char *text)
{
    uint32_t answer = CB_ERR;

    (void) user32_send_with(call, list, message, wparam, text, (uint32_t) strlen(text) + 1, NULL,
                            &answer);

    return answer;
}

/*
 * The edit's text, asked as Windows 95 asks it: its length, then, when
 * there is any, the text in a buffer one longer (Q33COMBO, btn_click:
 * GETTEXTLENGTH 7, then GETTEXT w=8).
 */
static uint32_t edit_text(const GuiCall *call, uint32_t edit, char *text, uint32_t size)
{
    uint32_t length = ask(call, edit, WM_GETTEXTLENGTH, 0, 0);
    char buffer[COMBO_TEXT_SIZE];
    uint32_t placed = 0;

    text[0] = '\0';
    if (length == 0 || length == CB_ERR) {
        return 0;
    }
    if (length > size - 1) {
        length = size - 1;
    }
    memset(buffer, 0, sizeof(buffer));
    if (!user32_send_with(call, edit, WM_GETTEXT, length + 1, buffer, length + 1, &placed, NULL) ||
        placed == 0 || !process_copy_in(text, (const void *) (uintptr_t) placed, length + 1)) {
        text[0] = '\0';
        return 0;
    }
    text[length] = '\0';

    return (uint32_t) strlen(text);
}

/*
 * Whether the box has the focus, itself or through its edit: then the
 * edit's text is selected whole. A box losing it still has it until it has
 * told CBN_KILLFOCUS (Q33COMBO, tab_drop: the list put up as Tab leaves,
 * SETTEXT and then EM_SETSEL 0..-1).
 */
static bool holds_focus(uint32_t hwnd)
{
    const Combo *combo = combo_of(hwnd);
    uint32_t focus = user32_desktop()->focus;

    return combo != NULL &&
           (combo->focused || (focus != 0 && (focus == hwnd || focus == combo->edit)));
}

/* The item's text, asked of the list by message, put in the edit, selected whole when focused. */
static void edit_shows_item(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    Combo *combo = combo_of(hwnd);
    char text[COMBO_TEXT_SIZE];
    uint32_t placed = 0;

    if (combo == NULL || combo->edit == 0 || index < 0) {
        return;
    }

    uint32_t edit = combo->edit;
    uint32_t list = combo->list;
    uint32_t length = ask(call, list, LB_GETTEXTLEN, (uint32_t) index, 0);

    if (length == CB_ERR || length >= sizeof(text)) {
        return;
    }
    memset(text, 0, sizeof(text));
    if (!user32_send_with(call, list, LB_GETTEXT, (uint32_t) index, text, length + 1, &placed,
                          NULL) ||
        placed == 0 || !process_copy_in(text, (const void *) (uintptr_t) placed, length + 1)) {
        return;
    }
    text[length] = '\0';

    combo = combo_of(hwnd);
    if (combo == NULL) {
        return;
    }
    combo->quiet++;
    (void) user32_send_with(call, edit, WM_SETTEXT, 0, text, length + 1, NULL, NULL);
    if (holds_focus(hwnd)) {
        user32_send(call, edit, EM_SETSEL, 0, 0xFFFFFFFFU, NULL);
    }
    combo = combo_of(hwnd);
    if (combo != NULL) {
        combo->quiet--;
    }
}

/*
 * The edit shows the list's selection, asked for, or nothing when there is
 * none (Q33COMBO, cb_sel: GETCURSEL, GETTEXTLEN, GETTEXT, SETTEXT; an empty
 * SETTEXT for -1).
 */
static void edit_shows_selection(const GuiCall *call, uint32_t hwnd)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL || combo->edit == 0) {
        return;
    }

    int32_t selection = (int32_t) ask(call, combo->list, LB_GETCURSEL, 0, 0);

    if (selection >= 0) {
        edit_shows_item(call, hwnd, selection);
        return;
    }

    combo = combo_of(hwnd);
    if (combo == NULL) {
        return;
    }

    Combo *quiet = combo_of(hwnd);
    uint32_t edit = combo->edit;

    quiet->quiet++;
    (void) user32_send_with(call, edit, WM_SETTEXT, 0, "", 1, NULL, NULL);
    if (holds_focus(hwnd)) {
        user32_send(call, edit, EM_SETSEL, 0, 0xFFFFFFFFU, NULL);
    }
    quiet = combo_of(hwnd);
    if (quiet != NULL) {
        quiet->quiet--;
    }
}

/*
 * The field drawn again now, as Windows 95 does it: invalidated, then
 * updated, the box and then a child owed a paint already, as its edit is
 * after CB_SETCURSEL (Q33COMBO, list_bar: PAINT cd, PAINT ed); an edit
 * whose text changes later paints from its own (btn_click: PAINT cd, then
 * `G PAINT ed`).
 */
static void redraw(const GuiCall *call, uint32_t hwnd)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }
    gui_lock();
    user32_invalidate_client(window, window->client, true, false);
    gui_unlock();
    user32_update_family(call, hwnd);
}

/*
 * The list made to follow the edit: the item whose start the text is gets
 * the caret and the top, and with @p select the selection too. A drop by
 * the mouse selects nothing (Q33COMBO, btn_click: SETCURSEL -1 as it
 * drops, then the item as the button comes up); one by a key or a program
 * selects the item (type_drop).
 *
 * From Wine's CBUpdateLBox (user32/combo.c), changed November 2026.
 */
static void list_follows_edit(const GuiCall *call, uint32_t hwnd, bool select)
{
    const Combo *combo = combo_of(hwnd);
    char text[COMBO_TEXT_SIZE];

    if (combo == NULL || combo->edit == 0) {
        return;
    }

    uint32_t edit = combo->edit;
    uint32_t list = combo->list;
    int32_t found = -1;

    if (edit_text(call, edit, text, sizeof(text)) > 0) {
        found = (int32_t) ask_with_text(call, list, LB_FINDSTRING, 0xFFFFFFFFU, text);
    }
    (void) ask(call, list, LB_SETCURSEL, select ? (uint32_t) found : 0xFFFFFFFFU, 0);
    (void) ask(call, list, LB_SETCARETINDEX, found >= 0 ? (uint32_t) found : 0, 0);
    (void) ask(call, list, LB_SETTOPINDEX, found >= 0 ? (uint32_t) found : 0, 0);
}

/*
 * The edit made to show the item its text names, looked for whole, then as
 * the start of one: found, its text replaces the edit's, all selected
 * (Q33COMBO, item_click: FINDSTRINGEXACT, GETTEXTLEN, GETTEXT, SETTEXT,
 * EM_SETSEL; type_drop and type_esc: "i" and "it" become "item 00"; cb_drop:
 * neither search finds "abcdefgh", which stays).
 *
 * From Wine's CBUpdateEdit (user32/combo.c), changed November 2026.
 */
static void edit_follows_text(const GuiCall *call, uint32_t hwnd)
{
    const Combo *combo = combo_of(hwnd);
    char text[COMBO_TEXT_SIZE];

    if (combo == NULL || combo->edit == 0) {
        return;
    }

    uint32_t list = combo->list;

    if (edit_text(call, combo->edit, text, sizeof(text)) == 0) {
        return;
    }

    int32_t found = (int32_t) ask_with_text(call, list, LB_FINDSTRINGEXACT, 0xFFFFFFFFU, text);

    if (found < 0) {
        found = (int32_t) ask_with_text(call, list, LB_FINDSTRING, 0xFFFFFFFFU, text);
    }
    if (found >= 0) {
        edit_shows_item(call, hwnd, found);
    }
}

void user32_combo_selection_gone(const GuiCall *call, uint32_t combo)
{
    const Combo *state = combo_of(combo);

    if (state != NULL && state->edit != 0) {
        edit_shows_selection(call, combo);
    } else if (state != NULL) {
        redraw(call, combo);
    }
}

/* ---- the list going down and up ------------------------------------------- */

/*
 * How tall the list drops: as tall as the box was made, less its field, or
 * no taller than its items and its border (Q33COMBO, cb_drop: five items of
 * 13 drop 67 of 80); an empty list drops whole (find).
 *
 * From Wine's CBDropDown (user32/combo.c), changed November 2026.
 */
static int32_t list_height(const Combo *combo, uint32_t count)
{
    int32_t needed = (int32_t) count * user32_listbox_item_height(combo->list) + 2;

    return count == 0 || combo->list_height < needed ? combo->list_height : needed;
}

/*
 * The list going down, as Windows 95 drops it: CBN_DROPDOWN, the list made
 * to follow the edit, its rows and count asked, the list placed under the
 * box, the box drawn again, then the list shown (Q33COMBO, btn_click). A
 * drop by a key or a program also makes the edit show the item found
 * (f4_d1, cb_drop). A list dropped with no button held takes the capture
 * at once; held, the box keeps it until the button comes up.
 *
 * From Wine's CBDropDown (user32/combo.c), changed from November 2026 on.
 */
static void drop(const GuiCall *call, uint32_t hwnd, bool held, bool by_key)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL || combo->dropped || combo->kind == GUI_CBS_SIMPLE) {
        return;
    }
    notify(call, hwnd, CBN_DROPDOWN);
    list_follows_edit(call, hwnd, by_key);
    if (by_key) {
        edit_follows_text(call, hwnd);
    }

    combo = combo_of(hwnd);
    if (combo == NULL || combo->dropped) {
        return;
    }

    uint32_t list = combo->list;

    /*
     * A drop-down list's selection goes to the top, and its caret is on
     * (Q33COMBO, l_field: GETCURSEL, SETTOPINDEX, WM 0x1A3).
     */
    if (combo->edit == 0) {
        uint32_t selection = ask(call, list, LB_GETCURSEL, 0, 0);

        (void) ask(call, list, LB_SETTOPINDEX, selection, 0);
        (void) ask(call, list, USER32_LIST_FOCUS_GAINED, 0, 0);
    }

    (void) ask(call, list, LB_GETITEMHEIGHT, 0, 0);

    uint32_t count = ask(call, list, LB_GETCOUNT, 0, 0);

    combo = combo_of(hwnd);

    const GuiWindow *window = user32_window(hwnd);

    if (combo == NULL || window == NULL || combo->dropped) {
        return;
    }

    bool above;
    RECT rect = gui_combo_drop_rect(window->window, list_height(combo, count == CB_ERR ? 0 : count),
                                    gui_screen_height(), &above);

    combo->dropped = true;
    combo->button_down = held;
    combo->dropped_index = user32_listbox_selection(list);
    user32_place_dropped(call, list, rect);
    redraw(call, hwnd);
    user32_reveal_dropped(call, list);
    if (!held && user32_window(list) != NULL) {
        (void) ask(call, list, USER32_LIST_FOLLOW_BEGIN, 0, 0);
    }
}

/*
 * The selection ended, chosen or not, as Windows 95 ends it, the list down
 * or not: CBN_SELENDOK or CBN_SELENDCANCEL, then for a box with a list to
 * drop the list told its tracking ended, which lets the capture go. Down,
 * the list then goes up: hidden, the box made its closed size again, the
 * box and what in it is owed a paint painted, the edit made to follow its
 * text or the field drawn again, and CBN_CLOSEUP (Q33COMBO, find,
 * item_click, out_click; enter_drop: PAINT ed after the box's size; keys_l:
 * the list closed, SELENDOK and the end of tracking all the same). The
 * end of tracking may itself have put it up (type_esc), which is then not
 * done twice.
 *
 * From Wine's CBRollUp (user32/combo.c), changed November 2026.
 */
static void roll_up(const GuiCall *call, uint32_t hwnd, bool chosen)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return;
    }
    notify(call, hwnd, chosen ? CBN_SELENDOK : CBN_SELENDCANCEL);

    combo = combo_of(hwnd);
    if (combo == NULL || combo->kind == GUI_CBS_SIMPLE) {
        return;
    }

    uint32_t list = combo->list;

    (void) ask(call, list, USER32_LIST_FOLLOW_END, chosen ? 1 : 0, 0);
    combo = combo_of(hwnd);
    if (combo == NULL || !combo->dropped) {
        return;
    }
    combo->dropped = false;
    combo->pressing = false;
    combo->button_down = false;
    if (user32_desktop()->capture == hwnd) {
        user32_release_capture(call);
    }
    user32_hide_dropped(call, list);

    combo = combo_of(hwnd);

    const GuiWindow *window = user32_window(hwnd);

    if (combo == NULL || window == NULL) {
        return;
    }
    (void) user32_set_window_pos(call, hwnd, 0, 0, 0, window->window.right - window->window.left,
                                 closed_height(combo), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    combo = combo_of(hwnd);
    if (combo != NULL && combo->edit != 0) {
        user32_update_family(call, hwnd);
        edit_follows_text(call, hwnd);
    } else {
        redraw(call, hwnd);
    }
    notify(call, hwnd, CBN_CLOSEUP);
}

/* The list put up, when it is down. */
static void close_up(const GuiCall *call, uint32_t hwnd, bool chosen)
{
    const Combo *combo = combo_of(hwnd);

    if (combo != NULL && combo->dropped) {
        roll_up(call, hwnd, chosen);
    }
}

/*
 * F4 and Alt with an arrow drop the list, or put it up chosen (Q33COMBO, f4_d2, altup_d).
 *
 * From Wine's COMBO_FlipListbox (user32/combo.c), changed November 2026.
 */
static void flip(const GuiCall *call, uint32_t hwnd)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL || combo->kind == GUI_CBS_SIMPLE) {
        return;
    }
    if (combo->dropped) {
        roll_up(call, hwnd, true);
    } else {
        drop(call, hwnd, false, true);
    }
}

void user32_combo_flip(const GuiCall *call, uint32_t combo)
{
    flip(call, combo);
}

/*
 * A key moved the list's selection while it was down: the box then tells
 * CBN_SELCHANGE without putting the list up (Q33COMBO, enter_drop: Down).
 */
void user32_combo_keep_open(uint32_t combo)
{
    Combo *state = combo_of(combo);

    if (state != NULL && state->dropped) {
        state->keep_open = true;
    }
}

uint32_t user32_combo_edit(uint32_t combo)
{
    const Combo *state = combo_of(combo);

    return state != NULL ? state->edit : 0;
}

bool user32_combo_extended_ui(uint32_t combo)
{
    const Combo *state = combo_of(combo);

    return state != NULL && state->extended_ui;
}

/*
 * The list chose an item, or a press went outside it. Down, it goes up
 * first; then the box tells CBN_SELCHANGE and shows the list's selection
 * (Q33COMBO, item_click: CLOSEUP, SELCHANGE, then GETCURSEL, GETTEXTLEN,
 * GETTEXT, SETTEXT).
 */
void user32_combo_list_done(const GuiCall *call, uint32_t combo, bool chosen)
{
    close_up(call, combo, chosen);
}

/*
 * The list's selection changed: the selection ends chosen, which puts a
 * list down up, unless a key moved it there; then CBN_SELCHANGE, and the
 * edit or the field shows it (Q33COMBO, keys_l: SELENDOK, the end of
 * tracking, SELCHANGE; simple: CBS_SIMPLE's SELENDOK, SELCHANGE).
 *
 * From Wine's COMBO_Command (user32/combo.c), changed November 2026.
 */
static void selection_changed(const GuiCall *call, uint32_t hwnd)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return;
    }
    if (combo->keep_open) {
        combo->keep_open = false;
    } else {
        roll_up(call, hwnd, true);
    }
    notify(call, hwnd, CBN_SELCHANGE);

    combo = combo_of(hwnd);
    if (combo == NULL) {
        return;
    }
    if (combo->edit != 0) {
        edit_shows_selection(call, hwnd);
    } else {
        /* CBS_DROPDOWNLIST's field shows the item now (Q33COMBO, l_item). */
        draw_item_now(call, hwnd);
    }
}

/* ---- presses -------------------------------------------------------------- */

static bool inside(RECT rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/*
 * A press on the button, or anywhere on CBS_DROPDOWNLIST's field, takes the
 * focus and the capture and drops the list with the button held, answering
 * 1 (Q33COMBO, btn_click).
 *
 * From Wine's COMBO_LButtonDown (user32/combo.c), changed November 2026.
 */
static uint32_t on_press(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    Combo *combo = combo_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (combo == NULL || window == NULL || combo->kind == GUI_CBS_SIMPLE) {
        return 0;
    }

    GuiComboLayout layout = layout_of(combo, window);
    int32_t x = (int16_t) (lparam & 0xFFFFU);
    int32_t y = (int16_t) (lparam >> 16);

    if (combo->kind == GUI_CBS_DROPDOWN && !inside(layout.button, x, y)) {
        return 0;
    }
    if (user32_desktop()->focus != hwnd && user32_desktop()->focus != combo->edit) {
        user32_set_focus(call, hwnd);
    }

    combo = combo_of(hwnd);
    if (combo == NULL || combo->dropped) {
        return 1;
    }
    combo->pressing = true;
    (void) user32_set_capture(call, hwnd);
    drop(call, hwnd, true, false);

    return 1;
}

/*
 * While the button is held, a pointer moved into the list hands the press to it.
 *
 * From Wine's COMBO_MouseMove (user32/combo.c), changed November 2026.
 */
static uint32_t on_move(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    Combo *combo = combo_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (combo == NULL || window == NULL || !combo->pressing) {
        return 0;
    }

    const GuiWindow *list = user32_window(combo->list);
    int32_t x = window->client.left + (int16_t) (lparam & 0xFFFFU);
    int32_t y = window->client.top + (int16_t) (lparam >> 16);

    /*
     * Into the list with the button held: the button drawn up, the capture
     * let go, the list made to follow the edit, then told to track from
     * the point, pressed (Q33COMBO, drag_move: WM_USER+0x30 w=1 with the
     * point on the screen).
     */
    if (combo->dropped && list != NULL && inside(list->client, x, y)) {
        uint32_t list_hwnd = combo->list;

        combo->pressing = false;
        combo->button_down = false;
        redraw(call, hwnd);
        if (user32_desktop()->capture == hwnd) {
            user32_release_capture(call);
        }
        list_follows_edit(call, hwnd, true);
        if (user32_window(list_hwnd) != NULL) {
            (void) ask(call, list_hwnd, USER32_LIST_FOLLOW_BEGIN, 1,
                       pack((uint32_t) x, (uint32_t) y));
        }
        return 0;
    }

    GuiComboLayout layout = layout_of(combo, window);
    bool over = inside(on_screen(window, layout.button), x, y);

    if (over != combo->button_down) {
        combo->button_down = over;
        redraw(call, hwnd);
    }

    return 0;
}

/*
 * The button let go: drawn up, the list and the edit made to follow the
 * edit's text, the capture let go, and the list told to track the pointer,
 * which takes it (Q33COMBO, btn_click: PAINT, FINDSTRING ... SETTEXT,
 * CAPTURECHANGED, then WM_USER+0x30 to the list), answering 1.
 *
 * From Wine's COMBO_LButtonUp (user32/combo.c), changed November 2026.
 */
static uint32_t on_release(const GuiCall *call, uint32_t hwnd)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL || !combo->pressing) {
        return 0;
    }

    uint32_t list = combo->list;

    combo->pressing = false;
    combo->button_down = false;
    redraw(call, hwnd);
    list_follows_edit(call, hwnd, true);
    edit_follows_text(call, hwnd);
    if (user32_desktop()->capture == hwnd) {
        user32_release_capture(call);
    }
    combo = combo_of(hwnd);
    if (combo != NULL && combo->dropped && user32_window(list) != NULL) {
        (void) ask(call, list, USER32_LIST_FOLLOW_BEGIN, 0, 0);
    }

    return 1;
}

/* ---- keys and focus ------------------------------------------------------- */

/*
 * The keys a box's edit hands on, as Windows 95's edit hands them: F4 to
 * the list as WM_KEYDOWN with no lParam, the arrows and pages after asking
 * the box CB_GETEXTENDEDUI and CB_GETDROPPEDSTATE, and Alt with an arrow,
 * after CB_GETEXTENDEDUI, as F4; the list does what each one does
 * (Q33COMBO, f4_d1, keys_d, altdn_d, simple_key).
 */
bool user32_combo_edit_key(const GuiCall *call, uint32_t edit, uint32_t message, uint32_t vk)
{
    const Combo *combo = combo_with_edit(edit);

    if (combo == NULL) {
        return false;
    }

    uint32_t hwnd = combo->hwnd;
    uint32_t list = combo->list;
    uint32_t sent = vk;

    if (message == WM_SYSKEYDOWN) {
        if (vk != VK_UP && vk != VK_DOWN) {
            return false;
        }
        (void) ask(call, hwnd, CB_GETEXTENDEDUI, 0, 0);
        sent = VK_F4;
    } else if (vk == VK_UP || vk == VK_DOWN || vk == VK_PRIOR || vk == VK_NEXT) {
        (void) ask(call, hwnd, CB_GETEXTENDEDUI, 0, 0);
        (void) ask(call, hwnd, CB_GETDROPPEDSTATE, 0, 0);
    } else if (vk != VK_F4) {
        return false;
    }
    if (user32_window(list) != NULL) {
        user32_send(call, list, WM_KEYDOWN, sent, 0, NULL);
    }

    return true;
}

/*
 * Enter or Escape typed in a box's edit: the box is asked whether its list
 * is down, and if it is, sent the key as WM_KEYDOWN with no lParam
 * (Q33COMBO, enter_drop and type_esc).
 */
bool user32_combo_edit_char(const GuiCall *call, uint32_t edit, uint32_t character)
{
    const Combo *combo = combo_with_edit(edit);

    if (combo == NULL || (character != '\r' && character != 0x1BU)) {
        return false;
    }

    uint32_t hwnd = combo->hwnd;

    if (ask(call, hwnd, CB_GETDROPPEDSTATE, 0, 0) != 0 && user32_window(hwnd) != NULL) {
        user32_send(call, hwnd, WM_KEYDOWN, character == '\r' ? VK_RETURN : VK_ESCAPE, 0, NULL);
    }

    return true;
}

/*
 * Enter and Escape put a list that is down up, chosen or not, answering 1;
 * CBS_DROPDOWNLIST hands every other key to its list as it came and answers
 * what the list answers (Q33COMBO, ext_esc, keys_l, letters1, f4_l).
 */
static uint32_t on_key_down(const GuiCall *call, uint32_t hwnd, uint32_t vk, uint32_t lparam)
{
    const Combo *combo = combo_of(hwnd);
    uint32_t answer = 0;

    if (combo == NULL) {
        return 0;
    }
    if ((vk == VK_RETURN || vk == VK_ESCAPE) && combo->dropped) {
        roll_up(call, hwnd, vk == VK_RETURN);
        return 1;
    }
    if (combo->kind == GUI_CBS_DROPDOWNLIST && user32_window(combo->list) != NULL) {
        user32_send(call, combo->list, WM_KEYDOWN, vk, lparam, &answer);
    }

    return answer;
}

/* Alt with an arrow flips CBS_DROPDOWNLIST's list itself (Q33COMBO, altdn_l, altdn_l2). */
static bool on_sys_key_down(const GuiCall *call, uint32_t hwnd, uint32_t vk)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL || combo->kind == GUI_CBS_SIMPLE || (vk != VK_UP && vk != VK_DOWN)) {
        return false;
    }
    flip(call, hwnd);

    return true;
}

/*
 * The wheel is the list's while the list shows. A closed box goes to the item
 * before or after, once a notch, as the arrows take it there, but stays with
 * the extended interface, whose arrows drop the list. The answer is 1 whatever
 * moved, so no parent hears of it (PROVISIONAL).
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
static uint32_t on_wheel(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const Combo *combo = combo_of(hwnd);
    int32_t turn = (int16_t) (wparam >> 16);
    int32_t turned = turn < 0 ? -turn : turn;
    uint32_t answer = 1;

    if (combo == NULL || (wparam & (MK_SHIFT | MK_CONTROL)) != 0) {
        return user32_def_window_proc(call, hwnd, WM_MOUSEWHEEL, wparam, lparam);
    }
    if (combo->dropped || combo->kind == GUI_CBS_SIMPLE) {
        user32_send(call, combo->list, WM_MOUSEWHEEL, wparam, lparam, &answer);
        return answer;
    }

    for (; turned >= INPUT_WHEEL_NOTCH; turned -= INPUT_WHEEL_NOTCH) {
        /* What the last step told the program may have changed or ended the box. */
        combo = combo_of(hwnd);
        if (combo == NULL || combo->dropped || combo->extended_ui) {
            break;
        }
        user32_send(call, combo->list, WM_KEYDOWN, turn > 0 ? VK_UP : VK_DOWN, 0, NULL);
    }

    return answer;
}

/*
 * Enter and Escape are the box's while its list is down, not the dialog's,
 * the box knowing that itself (Q33COMBO, dlgcode: 0x85 for cd_dr's Enter,
 * 0x81 for its Tab and Down).
 */
static uint32_t dialog_code(uint32_t hwnd, uint32_t wparam, uint32_t lparam)
{
    const Combo *combo = combo_of(hwnd);
    uint32_t key = wparam;
    MSG message;

    if (lparam != 0 &&
        process_copy_in(&message, (const void *) (uintptr_t) lparam, sizeof(message)) &&
        message.message == WM_KEYDOWN) {
        key = message.wParam;
    }
    if (combo != NULL && combo->dropped && (key == VK_RETURN || key == VK_ESCAPE)) {
        return COMBO_DLGCODE | DLGC_WANTALLKEYS;
    }

    return COMBO_DLGCODE;
}

/*
 * Its edit wants Enter and Escape while the list is down, which it asks the
 * box for each WM_KEYDOWN of either it is told of; for other keys and
 * without a message it asks nothing (Q33COMBO, dlgcode, type_esc).
 */
uint32_t user32_combo_edit_dialog_code(const GuiCall *call, uint32_t edit, uint32_t lparam)
{
    const Combo *combo = combo_with_edit(edit);
    MSG message;

    if (combo == NULL || lparam == 0 ||
        !process_copy_in(&message, (const void *) (uintptr_t) lparam, sizeof(message)) ||
        message.message != WM_KEYDOWN ||
        (message.wParam != VK_RETURN && message.wParam != VK_ESCAPE)) {
        return 0;
    }

    return ask(call, combo->hwnd, CB_GETDROPPEDSTATE, 0, 0) != 0 ? DLGC_WANTALLKEYS : 0;
}

/*
 * CBS_DROPDOWNLIST's field drawn now: its item asked of the list, then the
 * box's parent asked for colours once (Q33COMBO, focus: GETCURSEL,
 * GETTEXTLEN, GETTEXT, CTLCOLOREDIT).
 */
static void draw_item_now(const GuiCall *call, uint32_t hwnd)
{
    const Combo *combo = combo_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (combo == NULL || window == NULL || !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    ask_item(call, combo->list);
    draw_now(call, hwnd);
}

/*
 * The box takes the focus: its edit's text all selected, or CBS_DROPDOWNLIST's
 * list told the caret is on and its field drawn; then CBN_SETFOCUS (Q33COMBO,
 * focus).
 *
 * From Wine's COMBO_SetFocus (user32/combo.c), changed November 2026.
 */
static void focus_gained(const GuiCall *call, uint32_t hwnd)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL || combo->focused) {
        return;
    }
    combo->focused = true;
    if (combo->edit != 0) {
        user32_send(call, combo->edit, EM_SETSEL, 0, 0xFFFFFFFFU, NULL);
    } else {
        (void) ask(call, combo->list, USER32_LIST_FOCUS_GAINED, 0, 0);
        draw_item_now(call, hwnd);
    }
    notify(call, hwnd, CBN_SETFOCUS);
}

/*
 * The box loses the focus: a press it held let go (a WM_LBUTTONUP at -1,-1),
 * a drop-down's list put up unchosen, which tells CBN_SELENDCANCEL and the
 * list its tracking ended even when it was not down, the edit's selection
 * taken off or CBS_DROPDOWNLIST's list told the caret is off and its field
 * drawn; then CBN_KILLFOCUS (Q33COMBO, focus).
 *
 * From Wine's COMBO_KillFocus (user32/combo.c), changed November 2026.
 */
static void focus_lost(const GuiCall *call, uint32_t hwnd)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL || !combo->focused) {
        return;
    }
    user32_send(call, hwnd, WM_LBUTTONUP, 0, 0xFFFFFFFFU, NULL);

    combo = combo_of(hwnd);
    if (combo == NULL) {
        return;
    }
    if (combo->kind != GUI_CBS_SIMPLE) {
        roll_up(call, hwnd, false);
    }

    combo = combo_of(hwnd);
    if (combo == NULL) {
        return;
    }
    combo->focused = false;
    if (combo->edit != 0) {
        user32_send(call, combo->edit, EM_SETSEL, 0, 0, NULL);
    } else {
        (void) ask(call, combo->list, USER32_LIST_FOCUS_LOST, 0, 0);
        draw_item_now(call, hwnd);
    }
    notify(call, hwnd, CBN_KILLFOCUS);
}

static void focus_changed(const GuiCall *call, uint32_t hwnd, bool gained)
{
    if (gained) {
        focus_gained(call, hwnd);
    } else {
        focus_lost(call, hwnd);
    }
}

/* The box answers WM_SETFOCUS and WM_KILLFOCUS with 1 (Q33COMBO, dlg). */
static uint32_t on_set_focus(const GuiCall *call, uint32_t hwnd)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return 1;
    }
    if (combo->edit != 0) {
        user32_set_focus(call, combo->edit);
        return 1;
    }
    focus_changed(call, hwnd, true);

    return 1;
}

/*
 * What the parts say, passed on as what the box says.
 *
 * From Wine's COMBO_Command (user32/combo.c), changed November 2026.
 */
static uint32_t on_command(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    Combo *combo = combo_of(hwnd);
    uint32_t id = wparam & 0xFFFFU;
    uint32_t code = wparam >> 16;

    if (combo == NULL) {
        return 0;
    }
    if (id == COMBO_EDIT_ID) {
        if (code == EN_SETFOCUS) {
            focus_changed(call, hwnd, true);
        } else if (code == EN_KILLFOCUS) {
            focus_changed(call, hwnd, false);
        } else if (code == EN_UPDATE && combo->quiet == 0) {
            notify(call, hwnd, CBN_EDITUPDATE);
        } else if (code == EN_CHANGE && combo->quiet == 0) {
            /* Then the list follows the text, selecting nothing (Q33COMBO, type_d). */
            notify(call, hwnd, CBN_EDITCHANGE);
            list_follows_edit(call, hwnd, false);
        }
        return 0;
    }
    if (id == COMBO_LIST_ID) {
        if (code == LBN_SELCHANGE) {
            selection_changed(call, hwnd);
        } else if (code == LBN_DBLCLK) {
            notify(call, hwnd, CBN_DBLCLK);
        }
    }

    return 0;
}

/* ---- the CB_ messages ----------------------------------------------------- */

static uint32_t to_list(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                        uint32_t lparam)
{
    const Combo *combo = combo_of(hwnd);
    uint32_t answer = CB_ERR;

    if (combo != NULL && combo->list != 0) {
        (void) user32_send(call, combo->list, message, wparam, lparam, &answer);
    }

    return answer;
}

static uint32_t to_edit(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                        uint32_t lparam)
{
    const Combo *combo = combo_of(hwnd);
    uint32_t answer = CB_ERR;

    if (combo != NULL && combo->edit != 0) {
        (void) user32_send(call, combo->edit, message, wparam, lparam, &answer);
    }

    return answer;
}

/*
 * CB_SETCURSEL: the list's selection, put at the top when it took, then
 * shown, and nothing told (Q33COMBO, cb_sel: SETCURSEL, SETTOPINDEX, then
 * the edit from GETCURSEL).
 */
static uint32_t set_selection(const GuiCall *call, uint32_t hwnd, uint32_t index)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return CB_ERR;
    }

    uint32_t list = combo->list;
    uint32_t answer = ask(call, list, LB_SETCURSEL, index, 0);

    if (answer != CB_ERR) {
        (void) ask(call, list, LB_SETTOPINDEX, index, 0);
    }
    combo = combo_of(hwnd);

    const GuiWindow *window = user32_window(hwnd);

    if (combo != NULL && combo->edit != 0) {
        edit_shows_selection(call, hwnd);
    } else if (window != NULL &&
               (window->style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) != 0) {
        /* An owner-drawn field is drawn at once, asking once (Q39ODRAW, cf_fill). */
        draw_now(call, hwnd);
    } else {
        redraw(call, hwnd);
    }

    return answer;
}

/*
 * CB_SELECTSTRING: the list's selection, then shown from GETCURSEL, and
 * nothing told (Q33COMBO, cb_find).
 */
static uint32_t select_string(const GuiCall *call, uint32_t hwnd, uint32_t from, uint32_t text)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return CB_ERR;
    }

    uint32_t answer = ask(call, combo->list, LB_SELECTSTRING, from, text);

    combo = combo_of(hwnd);
    if (combo != NULL && combo->edit != 0) {
        edit_shows_selection(call, hwnd);
    } else {
        redraw(call, hwnd);
    }

    return answer;
}

static uint32_t dropped_rect(uint32_t hwnd, uint32_t address)
{
    const Combo *combo = combo_of(hwnd);
    const GuiWindow *window = user32_window(hwnd);

    if (combo == NULL || window == NULL) {
        return 0;
    }

    RECT rect = window->window;

    rect.bottom = rect.top + closed_height(combo) + combo->list_height;

    return process_copy_out((void *) (uintptr_t) address, &rect, sizeof(rect)) ? TRUE : 0;
}

static uint32_t item_height(const GuiCall *call, uint32_t hwnd, int32_t index)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return CB_ERR;
    }
    if (index == -1) {
        return (uint32_t) combo->field;
    }

    return to_list(call, hwnd, LB_GETITEMHEIGHT, (uint32_t) index, 0);
}

static uint32_t set_item_height(const GuiCall *call, uint32_t hwnd, int32_t index, uint32_t height)
{
    Combo *combo = combo_of(hwnd);

    if (combo == NULL || height == 0 || height > 255) {
        return CB_ERR;
    }
    if (index == -1) {
        combo->field = (int32_t) height;
        place_parts(call, hwnd, true);
        return 0;
    }

    return to_list(call, hwnd, LB_SETITEMHEIGHT, (uint32_t) index, height);
}

/*
 * WM_SETTEXT: the edit's text; CBS_DROPDOWNLIST takes none and answers
 * CB_ERR (Q33COMBO, cb_kinds). What the list had selected is not what the
 * box shows any more, so it selects nothing, which no message tells it.
 */
static uint32_t set_text(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL || combo->edit == 0) {
        return CB_ERR;
    }

    uint32_t answer = to_edit(call, hwnd, WM_SETTEXT, 0, lparam);

    combo = combo_of(hwnd);
    if (combo != NULL) {
        user32_listbox_unselect(combo->list);
    }

    return answer;
}

/*
 * WM_GETTEXT and WM_GETTEXTLENGTH: the edit's, or the selected item's,
 * which CBS_DROPDOWNLIST asks its list for (Q33COMBO, cb_kinds: GETCURSEL,
 * none selected, 0).
 */
static uint32_t get_text(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                         uint32_t lparam)
{
    const Combo *combo = combo_of(hwnd);

    if (combo == NULL) {
        return 0;
    }
    if (combo->edit != 0) {
        return to_edit(call, hwnd, message, wparam, lparam);
    }

    uint32_t list = combo->list;
    int32_t selection = (int32_t) ask(call, list, LB_GETCURSEL, 0, 0);
    char none = '\0';

    if (selection < 0) {
        if (message == WM_GETTEXT && wparam != 0) {
            (void) process_copy_out((void *) (uintptr_t) lparam, &none, 1);
        }
        return 0;
    }

    uint32_t length = ask(call, list, LB_GETTEXTLEN, (uint32_t) selection, 0);

    if (length == CB_ERR) {
        return 0;
    }
    if (message == WM_GETTEXTLENGTH) {
        return length;
    }
    if (wparam == 0) {
        return 0;
    }

    char text[COMBO_TEXT_SIZE];

    if (!user32_listbox_item_text(list, selection, text, sizeof(text))) {
        return 0;
    }
    if (length > wparam - 1) {
        length = wparam - 1;
    }
    if (length > sizeof(text) - 1) {
        length = sizeof(text) - 1;
    }
    text[length] = '\0';

    return process_copy_out((void *) (uintptr_t) lparam, text, length + 1) ? length : 0;
}

static uint32_t forward_color(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                              uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t brush = 0;

    if (window == NULL || window->parent == 0 ||
        !user32_send(call, window->parent, message, wparam, lparam, &brush)) {
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }

    return brush;
}

uint32_t user32_combo_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                uint32_t wparam, uint32_t lparam)
{
    Combo *combo = combo_of(hwnd);

    switch (message) {
    case WM_NCCREATE:
        return on_nccreate(call, hwnd, wparam, lparam);
    case WM_CREATE:
        return on_create(call, hwnd);
    case WM_DESTROY:
        return 0;
    case WM_NCDESTROY:
        return on_nc_destroy(call, hwnd);
    case WM_SETFONT:
        return on_set_font(call, hwnd, wparam, lparam);
    case WM_GETFONT:
        return user32_window_font(hwnd);
    case WM_SIZE:
        place_parts(call, hwnd, false);
        fit_simple_list(call, hwnd);
        return 0;
    case WM_PAINT:
        return on_paint(call, hwnd);
    case WM_ERASEBKGND:
        return TRUE;
    case WM_ENABLE:
        draw_now(call, hwnd);
        return 0;
    case WM_GETDLGCODE:
        return dialog_code(hwnd, wparam, lparam);
    case WM_SETFOCUS:
        return on_set_focus(call, hwnd);
    case WM_KILLFOCUS:
        if (combo != NULL && combo->edit != 0 && wparam == combo->edit) {
            return 1;
        }
        focus_changed(call, hwnd, false);
        return 1;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        return on_press(call, hwnd, lparam);
    case WM_MOUSEMOVE:
        /* Answered with 1, as WM_LBUTTONUP and WM_CAPTURECHANGED are (Q33COMBO, btn_click). */
        (void) on_move(call, hwnd, lparam);
        return 1;
    case WM_CAPTURECHANGED:
        return 1;
    case WM_LBUTTONUP:
        (void) on_release(call, hwnd);
        return 1;
    case USER32_COMBO_EDIT_LEFT:
        focus_lost(call, hwnd);
        return 1;
    case WM_KEYDOWN:
        return on_key_down(call, hwnd, wparam, lparam);
    case WM_SYSKEYDOWN:
        if (on_sys_key_down(call, hwnd, wparam)) {
            return 0;
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    case WM_MOUSEWHEEL:
        return on_wheel(call, hwnd, wparam, lparam);
    case WM_CHAR: {
        /* CBS_DROPDOWNLIST hands characters to its list as they came (Q33COMBO, letters1). */
        uint32_t answer = 0;

        if (combo != NULL && combo->kind == GUI_CBS_DROPDOWNLIST &&
            user32_window(combo->list) != NULL) {
            user32_send(call, combo->list, WM_CHAR, wparam, lparam, &answer);
        }
        return answer;
    }
    case WM_COMMAND:
        return on_command(call, hwnd, wparam);
    case WM_CTLCOLORMSGBOX:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC:
        return forward_color(call, hwnd, message, wparam, lparam);
    case WM_SETTEXT:
        return set_text(call, hwnd, lparam);
    case WM_GETTEXT:
    case WM_GETTEXTLENGTH:
        return get_text(call, hwnd, message, wparam, lparam);
    case CB_ADDSTRING:
        return to_list(call, hwnd, LB_ADDSTRING, wparam, lparam);
    case CB_DIR:
        /* The list lists, as LB_DIR does, and answers the same (Q93WRAR cbexdrv, cbtxt). */
        return to_list(call, hwnd, LB_DIR, wparam, lparam);
    case CB_INSERTSTRING:
        return to_list(call, hwnd, LB_INSERTSTRING, wparam, lparam);
    case CB_DELETESTRING:
        return to_list(call, hwnd, LB_DELETESTRING, wparam, lparam);
    case CB_RESETCONTENT: {
        /* Emptied, the box shows the selection there is, asked for (Q33COMBO, cb_reset). */
        uint32_t answer = to_list(call, hwnd, LB_RESETCONTENT, 0, 0);

        user32_combo_selection_gone(call, hwnd);
        return answer;
    }
    case WM_DELETEITEM:
    case WM_DRAWITEM:
    case WM_MEASUREITEM:
    case WM_COMPAREITEM:
        return forward_owner_draw(call, hwnd, message, lparam);
    case CB_GETCOUNT:
        return to_list(call, hwnd, LB_GETCOUNT, 0, 0);
    case CB_GETCURSEL:
        return to_list(call, hwnd, LB_GETCURSEL, 0, 0);
    case CB_SETCURSEL:
        return set_selection(call, hwnd, wparam);
    case CB_SELECTSTRING:
        return select_string(call, hwnd, wparam, lparam);
    case CB_GETLBTEXT:
        return to_list(call, hwnd, LB_GETTEXT, wparam, lparam);
    case CB_GETLBTEXTLEN:
        return to_list(call, hwnd, LB_GETTEXTLEN, wparam, 0);
    case CB_FINDSTRING:
        return to_list(call, hwnd, LB_FINDSTRING, wparam, lparam);
    case CB_FINDSTRINGEXACT:
        return to_list(call, hwnd, LB_FINDSTRINGEXACT, wparam, lparam);
    case CB_GETITEMDATA:
        return to_list(call, hwnd, LB_GETITEMDATA, wparam, 0);
    case CB_SETITEMDATA:
        return to_list(call, hwnd, LB_SETITEMDATA, wparam, lparam);
    case CB_LIMITTEXT:
        /* CBS_DROPDOWNLIST has no edit to limit, and answers CB_ERR (Q33COMBO, cb_kinds). */
        return to_edit(call, hwnd, EM_LIMITTEXT, wparam, 0);
    case CB_GETEDITSEL:
        return to_edit(call, hwnd, EM_GETSEL, wparam, lparam);
    case CB_SETEDITSEL:
        if (combo == NULL || combo->edit == 0) {
            return CB_ERR;
        }
        (void) to_edit(call, hwnd, EM_SETSEL, lparam & 0xFFFFU, lparam >> 16);
        return TRUE;
    case CB_SHOWDROPDOWN:
        /*
         * Dropped by a program, the list drops as by a key; put up, it goes
         * up unchosen (Q33COMBO, cb_drop; find: CBN_SELENDCANCEL).
         */
        if (wparam != 0) {
            drop(call, hwnd, false, true);
        } else {
            close_up(call, hwnd, false);
        }
        return TRUE;
    case CB_GETDROPPEDSTATE:
        /* CBS_SIMPLE's list is always down (Q33COMBO, focus: dr=1). */
        return combo != NULL && (combo->dropped || combo->kind == GUI_CBS_SIMPLE) ? TRUE : FALSE;
    case CB_GETDROPPEDCONTROLRECT:
        return dropped_rect(hwnd, lparam);
    case CB_SETEXTENDEDUI:
        if (combo != NULL) {
            combo->extended_ui = wparam != 0;
        }
        return 0;
    case CB_GETEXTENDEDUI:
        return combo != NULL && combo->extended_ui ? TRUE : FALSE;
    case CB_GETITEMHEIGHT:
        return item_height(call, hwnd, (int32_t) wparam);
    case CB_SETITEMHEIGHT:
        return set_item_height(call, hwnd, (int32_t) wparam, lparam & 0xFFFFU);
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
