/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Owner-drawn drop-down combo boxes (CBS_DROPDOWN, whose field is an edit):
 * what their owner is asked to measure and to draw, in what order, for the
 * field and for the dropped list. Q39ODRAW measured an owner-drawn
 * CBS_DROPDOWNLIST alone, whose field its owner draws (ODS_COMBOBOXEDIT); our
 * combo box takes a drop-down's field to be its edit's, drawn by the edit,
 * and asks the owner for the list's rows only (combo.c:810, PROVISIONAL).
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 600x400) holds two groups of
 * combo boxes, one group at a time:
 *   A  ff  CBS_DROPDOWN | CBS_OWNERDRAWFIXED, no strings: each item is a
 *          value whose four bytes read as a short text (D0 to D3), so that
 *          whatever a box copies into its edit can be read back;
 *      fs  CBS_DROPDOWN | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
 *      dl  CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS, a field
 *          the owner is known to draw, as this run's yardstick;
 *   B  vf  CBS_DROPDOWN | CBS_OWNERDRAWVARIABLE, no strings;
 *      vs  CBS_DROPDOWN | CBS_OWNERDRAWVARIABLE | CBS_HASSTRINGS.
 * m answers WM_MEASUREITEM with 22 for the field (itemID -1), 15 for a fixed
 * box's rows and 13, 16, 19 or 22 for a variable one's, and WM_DRAWITEM with
 * a fill in colours nothing else on the screen uses (yellow, navy while
 * selected) and the focus rectangle. Each structure goes on a line of its own
 * as it arrived (mi, di, de) and as m filled it in (mi2). A value is printed
 * by name (D0 to D3 for one of the values, s0 to s3 for one of this probe's
 * strings), never as an address; an itemID or itemWidth Windows 95 left
 * unset (Q39ODRAW's 49143) prints as "big".
 *
 * Each group goes through the same steps, a phase each: made, filled,
 * painted, CB_SETCURSEL, then for each box in turn CB_SHOWDROPDOWN, Down and
 * Enter, the focus taken away and given back, and destroyed. After each step
 * the edits' texts are read back, and the pixels of each field and of each
 * dropped list are counted by colour ("cnt"): the owner's yellow and navy say
 * where the owner drew. About 11 s.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define CBD_ID "Q100CBDD"
#define CBD_CLASS "W95T_CBDD"
#define CBD_LATE_MS 30000
#define CBD_STEP_MS 300
#define CBD_ITEMS 4
#define CBD_FIELD 22
#define CBD_FIXED 15
#define CBD_TEXT 32
#define CBD_LISTS 16
#define CBD_SYSTIMER 0x0118
#define CBD_YELLOW RGB(255, 255, 0)
#define CBD_NAVY RGB(0, 0, 128)
#define CBD_WHITE RGB(255, 255, 255)
#define CBD_BLACK RGB(0, 0, 0)

/* Newer than the VC++ 2.0 headers. */
#ifndef CB_GETDROPPEDCONTROLRECT
#define CB_GETDROPPEDCONTROLRECT 0x0152
#endif

/* One combo box of a group: how it is made, what it is called, its parts. */
typedef struct CbdBox
{
    const char *name;
    const char *edit_name;
    const char *list_name;
    DWORD style;
    int id;
    int strings;
    HWND combo;
    HWND edit;
    HWND list;
} CbdBox;

/* A screen rectangle's pixels by colour. */
typedef struct CbdCount
{
    DWORD total;
    DWORD yellow;
    DWORD navy;
    DWORD white;
    DWORD black;
    DWORD other;
} CbdCount;

static const char *const cbd_strings[CBD_ITEMS] = {"one", "two", "three", "four"};

static CbdBox cbd_group_a[3] = {
    {"ff", "eff", "lff", CBS_DROPDOWN | CBS_OWNERDRAWFIXED, 11, 0, NULL, NULL, NULL},
    {"fs", "efs", "lfs", CBS_DROPDOWN | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS, 12, 1, NULL, NULL,
     NULL},
    {"dl", NULL, NULL, CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS, 13, 1, NULL, NULL,
     NULL},
};

static CbdBox cbd_group_b[2] = {
    {"vf", "evf", "lvf", CBS_DROPDOWN | CBS_OWNERDRAWVARIABLE, 21, 0, NULL, NULL, NULL},
    {"vs", "evs", "lvs", CBS_DROPDOWN | CBS_OWNERDRAWVARIABLE | CBS_HASSTRINGS, 22, 1, NULL, NULL,
     NULL},
};

static HINSTANCE cbd_instance;
static DWORD cbd_started;
static HWND cbd_m;
static int cbd_tracing;
static HWND cbd_known_lists[CBD_LISTS];
static DWORD cbd_known_count;
static HWND cbd_found_list;
static char cbd_phase_names[2][12];
static DWORD cbd_phase_flip;

/* ---- helpers --------------------------------------------------------------- */

/*
 * A group's phase: its letter and the step. probe_phase keeps the pointer, and
 * writes the old phase's order under the old name, so two buffers take turns.
 */
static void cbd_phase(char group, const char *step)
{
    char *name = cbd_phase_names[cbd_phase_flip];

    cbd_phase_flip ^= 1;
    name[0] = group;
    lstrcpyA(name + 1, step);
    probe_phase(name);
}

/* D0 to D3: the value's bytes are 'D', the digit and two zeros. */
static DWORD cbd_value(DWORD index)
{
    return 0x44UL | ((DWORD) ('0' + index) << 8);
}

/* Nothing new starts past 30 s, so that PROBEIN's 50 s never cuts a case short. */
static int cbd_late(const char *what)
{
    if (GetTickCount() - cbd_started < CBD_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

/* What arrives, traced as PeekMessageA hands it over when tracing, then dispatched. */
static void cbd_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (cbd_tracing && probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != CBD_SYSTIMER) {
                probe_trace_x('P', message.hwnd, message.message, message.wParam,
                              message.lParam);
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

/* An item's data by name: one of the values, one of the strings, or what it looks like. */
static void cbd_data(const char *key, DWORD data)
{
    char text[3];
    DWORD index;

    for (index = 0; index < CBD_ITEMS; index++) {
        if (data == cbd_value(index) || data == (DWORD) cbd_strings[index]) {
            text[0] = data == cbd_value(index) ? 'D' : 's';
            text[1] = (char) ('0' + index);
            text[2] = '\0';
            probe_str(key, text);
            return;
        }
    }
    if (data == 0xFFFFFFFFUL) {
        probe_str(key, "-1");
    } else if (data < 0x10000UL) {
        probe_hex(key, data);
    } else {
        probe_str(key, "big");
    }
}

/* An item number: -1, a row of these boxes, or something left unset. */
static void cbd_item(const char *key, UINT item)
{
    if (item == (UINT) -1) {
        probe_s32(key, -1);
    } else if (item < 64) {
        probe_u32(key, item);
    } else {
        probe_str(key, "big");
    }
}

static void cbd_small(const char *key, UINT value)
{
    if (value <= 2000) {
        probe_u32(key, value);
    } else {
        probe_str(key, "big");
    }
}

static void cbd_measure_line(const char *tag, const MEASUREITEMSTRUCT *item)
{
    probe_start(tag);
    probe_u32("t", item->CtlType);
    probe_u32("id", item->CtlID);
    cbd_item("item", item->itemID);
    cbd_small("w", item->itemWidth);
    cbd_small("h", item->itemHeight);
    cbd_data("data", (DWORD) item->itemData);
    probe_end();
}

static void cbd_draw_line(const DRAWITEMSTRUCT *item)
{
    probe_start("di");
    probe_u32("t", item->CtlType);
    probe_u32("id", item->CtlID);
    cbd_item("item", item->itemID);
    probe_hex("act", item->itemAction);
    probe_hex("st", item->itemState);
    probe_window("w", item->hwndItem);
    probe_rect("rc", &item->rcItem);
    cbd_data("data", (DWORD) item->itemData);
    probe_end();
}

static void cbd_delete_line(const DELETEITEMSTRUCT *item)
{
    probe_start("de");
    probe_u32("t", item->CtlType);
    probe_u32("id", item->CtlID);
    cbd_item("item", item->itemID);
    probe_window("w", item->hwndItem);
    cbd_data("data", (DWORD) item->itemData);
    probe_end();
}

/* A screen rectangle copied into a DIB section by one BitBlt, then counted by colour. */
static void cbd_count(const RECT *rect, CbdCount *count)
{
    BITMAPINFO info;
    HDC screen;
    HDC memory;
    HBITMAP section = NULL;
    HGDIOBJ old = NULL;
    void *bits = NULL;
    long width = rect->right - rect->left;
    long height = rect->bottom - rect->top;
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;
    long x;
    long y;

    probe_zero(count, sizeof(*count));
    if (width <= 0 || height <= 0) {
        return;
    }
    screen = GetDC(NULL);
    memory = CreateCompatibleDC(screen);
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = stride * (DWORD) height;
    if (memory != NULL) {
        section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    }
    if (section != NULL && bits != NULL) {
        old = SelectObject(memory, section);
        BitBlt(memory, 0, 0, (int) width, (int) height, screen, (int) rect->left,
               (int) rect->top, SRCCOPY);
        GdiFlush();
        for (y = 0; y < height; y++) {
            const BYTE *row = (const BYTE *) bits + (DWORD) y * stride;

            for (x = 0; x < width; x++) {
                COLORREF colour = RGB(row[x * 3 + 2], row[x * 3 + 1], row[x * 3]);

                count->total++;
                if (colour == CBD_YELLOW) {
                    count->yellow++;
                } else if (colour == CBD_NAVY) {
                    count->navy++;
                } else if (colour == CBD_WHITE) {
                    count->white++;
                } else if (colour == CBD_BLACK) {
                    count->black++;
                } else {
                    count->other++;
                }
            }
        }
        SelectObject(memory, old);
    }
    if (section != NULL) {
        DeleteObject(section);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
}

/* A window's client, on the screen. */
static void cbd_client_on_screen(HWND window, RECT *rect)
{
    POINT origin;

    probe_zero(rect, sizeof(*rect));
    if (window == NULL || !GetClientRect(window, rect)) {
        return;
    }
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(window, &origin);
    rect->left += origin.x;
    rect->right += origin.x;
    rect->top += origin.y;
    rect->bottom += origin.y;
}

static void cbd_count_line(const char *name, const char *part, const char *when, const RECT *rect)
{
    CbdCount count;

    cbd_count(rect, &count);
    probe_start("cnt");
    probe_str("f", name);
    probe_str("p", part);
    probe_str("at", when);
    probe_u32("n", count.total);
    probe_u32("yel", count.yellow);
    probe_u32("nav", count.navy);
    probe_u32("wht", count.white);
    probe_u32("blk", count.black);
    probe_u32("oth", count.other);
    probe_end();
}

/*
 * Where the owner could have drawn: a drop-down's edit, a drop-down list's
 * whole field (its client, the button included), and the dropped list.
 */
static void cbd_counts(const CbdBox *box, const char *when, int list_too)
{
    RECT rect;

    if (box->combo == NULL) {
        return;
    }
    if (box->edit != NULL) {
        cbd_client_on_screen(box->edit, &rect);
        cbd_count_line(box->name, "edit", when, &rect);
    } else {
        cbd_client_on_screen(box->combo, &rect);
        cbd_count_line(box->name, "field", when, &rect);
    }
    if (list_too && box->list != NULL && IsWindowVisible(box->list)) {
        cbd_client_on_screen(box->list, &rect);
        cbd_count_line(box->name, "list", when, &rect);
    }
}

static int cbd_is_list(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name) - 1);
    return lstrcmpiA(name, "ComboLBox") == 0;
}

/* The first ComboLBox of this thread no earlier box claimed: the one just made. */
static BOOL CALLBACK cbd_list_found(HWND window, LPARAM parameter)
{
    DWORD index;

    (void) parameter;
    if (GetWindowThreadProcessId(window, NULL) != GetCurrentThreadId() || !cbd_is_list(window)) {
        return TRUE;
    }
    for (index = 0; index < cbd_known_count; index++) {
        if (cbd_known_lists[index] == window) {
            return TRUE;
        }
    }
    cbd_found_list = window;
    return FALSE;
}

static HWND cbd_new_list(void)
{
    cbd_found_list = NULL;
    EnumWindows(cbd_list_found, 0);
    if (cbd_found_list != NULL && cbd_known_count < CBD_LISTS) {
        cbd_known_lists[cbd_known_count++] = cbd_found_list;
    }
    return cbd_found_list;
}

/* An edit's text and selection, and what the box says is selected. */
static void cbd_text_line(const CbdBox *box, const char *when)
{
    char text[CBD_TEXT];
    DWORD selection = 0;

    probe_zero(text, sizeof(text));
    if (box->edit != NULL) {
        GetWindowTextA(box->edit, text, sizeof(text) - 1);
        selection = (DWORD) probe_ask(box->edit, EM_GETSEL, 0, 0);
    }
    probe_start("txt");
    probe_str("f", box->name);
    probe_str("at", when);
    probe_s32("cur", (long) probe_ask(box->combo, CB_GETCURSEL, 0, 0));
    probe_u32("dd", (DWORD) probe_ask(box->combo, CB_GETDROPPEDSTATE, 0, 0));
    probe_s32("len", (long) lstrlenA(text));
    probe_str("t", text[0] != '\0' ? text : "-");
    probe_point("sel", (long) LOWORD(selection), (long) HIWORD(selection));
    probe_end();
}

/* ---- the window ------------------------------------------------------------------ */

static LRESULT CALLBACK cbd_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = cbd_tracing && probe_quiet == 0 && message != WM_TIMER &&
                 message != CBD_SYSTIMER;
    LRESULT result = 0;

    if (message == WM_NCCREATE && cbd_m == NULL) {
        probe_name_window(window, "m");
    }
    if (traced) {
        if (message == WM_MEASUREITEM || message == WM_DRAWITEM || message == WM_DELETEITEM) {
            probe_trace(kind, window, message, wparam, lparam != 0 ? 1 : 0);
        } else {
            probe_trace_x(kind, window, message, wparam, lparam);
        }
    }
    switch (message) {
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT *item = (MEASUREITEMSTRUCT *) lparam;

            if (traced) {
                cbd_measure_line("mi", item);
            }
            if (item->itemID == (UINT) -1) {
                item->itemHeight = CBD_FIELD;
            } else if (item->CtlID == 21 || item->CtlID == 22) {
                item->itemHeight = 13 + 3 * (item->itemID & 3);
            } else {
                item->itemHeight = CBD_FIXED;
            }
            result = TRUE;
            break;
        }

        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *) lparam;
            HBRUSH brush;
            RECT rect = item->rcItem;

            if (traced) {
                cbd_draw_line(item);
            }
            brush = CreateSolidBrush((item->itemState & ODS_SELECTED) ? CBD_NAVY : CBD_YELLOW);
            FillRect(item->hDC, &rect, brush);
            DeleteObject(brush);
            if (item->itemState & ODS_FOCUS) {
                DrawFocusRect(item->hDC, &rect);
            }
            result = TRUE;
            break;
        }

        case WM_DELETEITEM:
            if (traced) {
                cbd_delete_line((const DELETEITEMSTRUCT *) lparam);
            }
            result = TRUE;
            break;

        default:
            result = DefWindowProcA(window, message, wparam, lparam);
            break;
    }
    if (traced) {
        probe_result(message, result);
        if (message == WM_MEASUREITEM) {
            cbd_measure_line("mi2", (const MEASUREITEMSTRUCT *) lparam);
        }
    }
    probe_ms_leave();
    return result;
}

/* ---- the steps ----------------------------------------------------------------------- */

static void cbd_make(CbdBox *boxes, DWORD count, char group)
{
    DWORD index;

    cbd_phase(group, "make");
    for (index = 0; index < count; index++) {
        CbdBox *box = &boxes[index];

        box->combo = CreateWindowExA(0, "ComboBox", "",
                                     WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | box->style,
                                     20 + (int) index * 190, 30, 150, 160, cbd_m,
                                     (HMENU) box->id, cbd_instance, NULL);
        box->edit = NULL;
        box->list = NULL;
        if (box->combo == NULL) {
            continue;
        }
        probe_name_window(box->combo, box->name);
        if (box->edit_name != NULL) {
            box->edit = GetWindow(box->combo, GW_CHILD);
            if (box->edit != NULL) {
                probe_name_window(box->edit, box->edit_name);
            }
        }
        box->list = cbd_new_list();
        if (box->list != NULL && box->list_name != NULL) {
            probe_name_window(box->list, box->list_name);
        }
    }
    for (index = 0; index < count; index++) {
        const CbdBox *box = &boxes[index];
        RECT rect;
        RECT dropped;
        RECT edit;

        probe_zero(&rect, sizeof(rect));
        probe_zero(&dropped, sizeof(dropped));
        probe_zero(&edit, sizeof(edit));
        if (box->combo == NULL) {
            probe_start("cb");
            probe_str("f", box->name);
            probe_str("made", "null");
            probe_end();
            continue;
        }
        GetWindowRect(box->combo, &rect);
        probe_ask(box->combo, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM) &dropped);
        probe_start("cb");
        probe_str("f", box->name);
        probe_point("size", rect.right - rect.left, rect.bottom - rect.top);
        probe_s32("fh", (long) probe_ask(box->combo, CB_GETITEMHEIGHT, (WPARAM) -1, 0));
        probe_s32("ih", (long) probe_ask(box->combo, CB_GETITEMHEIGHT, 0, 0));
        probe_point("drop", dropped.right - dropped.left, dropped.bottom - dropped.top);
        probe_hex("st", (DWORD) GetWindowLongA(box->combo, GWL_STYLE));
        probe_end();
        if (box->edit != NULL) {
            GetWindowRect(box->edit, &edit);
            MapWindowPoints(HWND_DESKTOP, box->combo, (POINT *) &edit, 2);
        }
        probe_start("cbk");
        probe_str("f", box->name);
        probe_set("edit", box->edit);
        probe_rect("erc", &edit);
        probe_hex("est", box->edit != NULL ? (DWORD) GetWindowLongA(box->edit, GWL_STYLE) : 0);
        probe_set("list", box->list);
        probe_hex("lst", box->list != NULL ? (DWORD) GetWindowLongA(box->list, GWL_STYLE) : 0);
        probe_end();
    }
}

static void cbd_fill(CbdBox *boxes, DWORD count, char group)
{
    char answers[24];
    DWORD index;
    DWORD item;

    cbd_phase(group, "fill");
    for (index = 0; index < count; index++) {
        const CbdBox *box = &boxes[index];
        DWORD used = 0;

        if (box->combo == NULL) {
            continue;
        }
        for (item = 0; item < CBD_ITEMS; item++) {
            LRESULT answer = SendMessageA(box->combo, CB_ADDSTRING, 0,
                                          box->strings ? (LPARAM) cbd_strings[item]
                                                       : (LPARAM) cbd_value(item));

            if (used != 0) {
                answers[used++] = ',';
            }
            answers[used++] = answer >= 0 && answer <= 9 ? (char) ('0' + answer) : 'x';
        }
        answers[used] = '\0';
        probe_start("add");
        probe_str("f", box->name);
        probe_str("r", answers);
        probe_s32("n", (long) probe_ask(box->combo, CB_GETCOUNT, 0, 0));
        probe_s32("fh", (long) probe_ask(box->combo, CB_GETITEMHEIGHT, (WPARAM) -1, 0));
        probe_s32("ih0", (long) probe_ask(box->combo, CB_GETITEMHEIGHT, 0, 0));
        probe_s32("ih3", (long) probe_ask(box->combo, CB_GETITEMHEIGHT, 3, 0));
        probe_end();
    }
}

static void cbd_paint(CbdBox *boxes, DWORD count, char group)
{
    DWORD index;

    cbd_phase(group, "paint");
    cbd_pump(CBD_STEP_MS);
    for (index = 0; index < count; index++) {
        cbd_text_line(&boxes[index], "paint");
        cbd_counts(&boxes[index], "paint", 0);
    }
}

static void cbd_select(CbdBox *boxes, DWORD count, char group)
{
    DWORD index;

    cbd_phase(group, "sel");
    for (index = 0; index < count; index++) {
        const CbdBox *box = &boxes[index];
        LRESULT answer;

        if (box->combo == NULL) {
            continue;
        }
        /* The call sends m what it draws: made before the line starts. */
        answer = SendMessageA(box->combo, CB_SETCURSEL, 1, 0);
        probe_start("set");
        probe_str("f", box->name);
        probe_s32("r", (long) answer);
        probe_s32("len1", (long) probe_ask(box->combo, CB_GETLBTEXTLEN, 1, 0));
        probe_end();
    }
    cbd_pump(CBD_STEP_MS);
    for (index = 0; index < count; index++) {
        cbd_text_line(&boxes[index], "sel");
        cbd_counts(&boxes[index], "sel", 0);
    }
}

/* Precondition of every key: this program in front, the focus where the box keeps it. */
static void cbd_front_line(const CbdBox *box, const char *when)
{
    probe_start("fg");
    probe_str("f", box->name);
    probe_str("at", when);
    probe_u32("own", (DWORD) probe_in_front());
    probe_window("foc", GetFocus());
    probe_end();
}

static void cbd_drop(CbdBox *box, char group)
{
    RECT rect;
    LRESULT answer;

    if (box->combo == NULL || cbd_late(box->name)) {
        return;
    }
    cbd_phase(group, "drop");
    SetFocus(box->combo);
    cbd_pump(100);
    cbd_front_line(box, "drop");
    answer = SendMessageA(box->combo, CB_SHOWDROPDOWN, TRUE, 0);
    probe_start("show");
    probe_str("f", box->name);
    probe_s32("r", (long) answer);
    probe_end();
    cbd_pump(CBD_STEP_MS);
    probe_zero(&rect, sizeof(rect));
    if (box->list != NULL) {
        GetWindowRect(box->list, &rect);
    }
    probe_start("drop");
    probe_str("f", box->name);
    probe_u32("dd", (DWORD) probe_ask(box->combo, CB_GETDROPPEDSTATE, 0, 0));
    probe_u32("vis", (DWORD) (box->list != NULL && IsWindowVisible(box->list)));
    probe_rect("rc", &rect);
    probe_end();
    cbd_text_line(box, "drop");
    cbd_counts(box, "drop", 1);

    cbd_phase(group, "down");
    cbd_front_line(box, "down");
    probe_in_key(VK_DOWN);
    cbd_pump(CBD_STEP_MS);
    cbd_text_line(box, "down");
    cbd_counts(box, "down", 1);

    cbd_phase(group, "enter");
    cbd_front_line(box, "enter");
    probe_in_key(VK_RETURN);
    cbd_pump(CBD_STEP_MS);
    cbd_text_line(box, "enter");
    cbd_counts(box, "enter", 0);
}

static void cbd_focus(CbdBox *boxes, DWORD count, char group)
{
    DWORD index;

    cbd_phase(group, "blur");
    SetFocus(cbd_m);
    cbd_pump(CBD_STEP_MS);
    for (index = 0; index < count; index++) {
        cbd_counts(&boxes[index], "blur", 0);
    }
    cbd_phase(group, "focus");
    if (boxes[0].combo != NULL) {
        SetFocus(boxes[0].combo);
    }
    cbd_pump(CBD_STEP_MS);
    cbd_text_line(&boxes[0], "focus");
    cbd_counts(&boxes[0], "focus", 0);
}

static void cbd_gone(CbdBox *boxes, DWORD count, char group)
{
    DWORD index;

    cbd_phase(group, "gone");
    SetFocus(cbd_m);
    for (index = 0; index < count; index++) {
        if (boxes[index].combo != NULL) {
            DestroyWindow(boxes[index].combo);
        }
        boxes[index].combo = NULL;
        boxes[index].edit = NULL;
        boxes[index].list = NULL;
    }
    cbd_pump(CBD_STEP_MS);
    probe_forget_windows(1);
    /* Windows 95 hands a new window a destroyed one's handle: the next group starts afresh. */
    cbd_known_count = 0;
}

static void cbd_group(CbdBox *boxes, DWORD count, char group)
{
    DWORD index;

    cbd_make(boxes, count, group);
    cbd_fill(boxes, count, group);
    cbd_paint(boxes, count, group);
    cbd_select(boxes, count, group);
    for (index = 0; index < count; index++) {
        cbd_drop(&boxes[index], group);
    }
    cbd_focus(boxes, count, group);
    cbd_gone(boxes, count, group);
}

void w95t_entry(void)
{
    WNDCLASSA wc;

    probe_no_fault_box();
    probe_begin(CBD_ID);
    probe_in_init(CBD_ID);
    cbd_instance = GetModuleHandleA(NULL);
    cbd_started = GetTickCount();
    probe_env("start");
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = cbd_proc;
    wc.hInstance = cbd_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = CBD_CLASS;
    probe_check(RegisterClassA(&wc) != 0, "class");

    cbd_m = CreateWindowExA(0, CBD_CLASS, "Q100CBDD", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 600,
                            400, NULL, NULL, cbd_instance, NULL);
    probe_check(cbd_m != NULL, "window");
    if (cbd_m != NULL) {
        SetForegroundWindow(cbd_m);
        cbd_pump(200);
        cbd_tracing = 1;
        cbd_group(cbd_group_a, 3, 'a');
        if (!cbd_late("group b")) {
            cbd_group(cbd_group_b, 2, 'b');
        }
        cbd_tracing = 0;
        probe_phase("end_m");
        probe_env("end");
        DestroyWindow(cbd_m);
        cbd_pump(100);
    }
    probe_check(probe_in_fired() == 0 && probe_in_watch_fired() == 0, "input");
    probe_finish();
}
