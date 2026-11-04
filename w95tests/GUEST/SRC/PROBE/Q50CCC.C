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
 * COMCTL32 4.70's tab control, header control and property sheet, as
 * Windows 95 OSR2 ships them: what each is sent by the system, what it tells
 * its parent, what it answers, and what it draws.
 *
 * Window p (a WS_OVERLAPPEDWINDOW at 10,10 600x420) is the parent of every
 * control and the owner of the sheet. COMCTL32 is loaded by LoadLibraryA and
 * every function is taken by name (CC470), because VC++ 2.0's import library
 * predates 4.70. Each control is made by its real class name and subclassed
 * at once (t1, t2, t3, h1); one tab control and one header are made from a
 * copy of their class instead (ts, hs), so that their creation is traced from
 * WM_NCCREATE. Trace kinds: S, D, G and R as in every probe, and X for a call
 * of a page's dialog procedure, whose R line is the BOOL it returned; a page's
 * WM_INITDIALOG carries the focus control's id as w, and its name follows on
 * a "pinit" line. Every WM_NOTIFY is followed by its NMHDR ("nm") and its
 * code's fields. p answers TRUE to one TCN_SELCHANGING and to one
 * HDN_BEGINTRACKA, gives every tooltip its text, and leaves the rest to
 * DefWindowProcA. The probe's own questions are asked quietly and written on
 * lines of their own.
 *
 * Steps, one a tick of 500 ms:
 *   - tabs: t1 (TCS_TABS | TCS_TOOLTIPS, five items with this probe's 16x16
 *     images) answers counts, rects, hit tests, ADJUSTRECT both ways, item
 *     text, item size and padding; a click on "Three", one on "Four" refused,
 *     Right, Left and End; TCM_SETCURSEL, which notifies nobody; the selected
 *     tab's top edge and the focus rectangle; a hover for the tooltip; t2
 *     (TCS_MULTILINE | TCS_FIXEDWIDTH, 180 wide); t3 (TCS_BUTTONS) with a
 *     button held down; ts;
 *   - header: h1 (HDS_BUTTONS) placed by HDM_LAYOUT; four items with three
 *     alignments, rects, hit tests round each divider; a click and a held
 *     press; a divider dragged 30 pixels in three moves, again with
 *     HDS_FULLDRAG, and once refused at HDN_BEGINTRACKA; a divider
 *     double-click; the cursor over a divider and over an item; hs;
 *   - propsheet: a modeless sheet of two pages from Q50CCC.RC, its template
 *     as PSCB_PRECREATE shows it, its buttons, tabs and page; PSM_CHANGED;
 *     Ctrl+Tab and Ctrl+Shift+Tab through PSM_ISDIALOGMESSAGE; PSM_SETCURSEL;
 *     a click on Apply; PSM_PRESSBUTTON(PSBTN_OK), after which the current
 *     page is NULL and the sheet is destroyed.
 * While the sheet exists, the message loop offers it every message first, as
 * a program with a modeless sheet must.
 *
 * Pixels: strips only of edges, borders and focus rectangles; text and
 * COMCTL32's own pictures only as ink boxes, sizes or comparisons. The tab's
 * focus rectangle is found as the pixels that come and go with the focus:
 * the label's ink is taken while the focus is elsewhere, and only rows and
 * columns outside it are written as strips, so no glyph reaches the trace.
 * The sheet asks GetAsyncKeyState whether Ctrl is down when it is handed the
 * Tab's WM_KEYDOWN, so Ctrl (and Shift) stay down from one tick to the next.
 * No two presses a tick apart land on the same spot: both classes take
 * double-clicks, and a TCS_BUTTONS tab control waits for the button to come
 * up after one without dispatching anything.
 */

#include "PROBEPX.H"
#include "CC470.H"

#define Q50_ID "Q50CCC"
#define Q50_TIMER 1
#define Q50_TICK_MS 500
#define Q50_TABS 5
#define Q50_COLUMNS 4

#define Q50_ID_T1 101
#define Q50_ID_T2 102
#define Q50_ID_T3 103
#define Q50_ID_TS 104
#define Q50_ID_H1 201
#define Q50_ID_HS 202
#define Q50_ID_EDIT 501
#define Q50_ID_FIRST 504

/* PROPSHEETPAGEA and PROPSHEETHEADERA as 4.70 knows them, before 4.71 grew them. */
#define Q50_PSP_SIZE 40
#define Q50_PSH_SIZE 40

/* Newer than the VC++ 2.0 headers. */
#define Q50_WM_SYSTIMER 0x0118
#define Q50_COLOR_INFOBK 24
#define Q50_IDHELP 9

/* A band of the focus rectangle is at most this thick: its line is at the outer edge. */
#define Q50_BAND 4

typedef int (*Q50Step)(void);

/* TOOLTIPTEXTW, in case a tooltip asks in Unicode after all. */
typedef struct Q50TipW
{
    NMHDR hdr;
    WCHAR *lpszText;
    WCHAR szText[80];
    HINSTANCE hinst;
    UINT uFlags;
} Q50TipW;

static const char *const q50_tab_texts[Q50_TABS] = {"One", "Two", "Three", "Four", "Five"};
static const char *const q50_tip_texts[Q50_TABS] = {"Tip one", "Tip two", "Tip three",
                                                     "Tip four", "Tip five"};
static const WCHAR q50_tip_wide[] = {'T', 'i', 'p', 0};
static const char *const q50_header_texts[Q50_COLUMNS] = {"Name", "Size", "Type", "Date"};
static const int q50_header_widths[Q50_COLUMNS] = {80, 100, 60, 120};
static const int q50_header_formats[Q50_COLUMNS] = {HDF_LEFT, HDF_CENTER, HDF_RIGHT, HDF_LEFT};

static HINSTANCE q50_instance;
static HWND q50_p;
static HWND q50_t1;
static HWND q50_t2;
static HWND q50_t3;
static HWND q50_ts;
static HWND q50_tip;
static HWND q50_h1;
static HWND q50_hs;
static HWND q50_s;
static HWND q50_stc;
static HWND q50_apply;
static HIMAGELIST q50_images;
static DWORD q50_step;
static int q50_busy;
static const char *q50_pending;
static int q50_refuse_tab;
static int q50_refuse_track;
static DWORD q50_refused;
static int q50_focus_item;
static RECT q50_focus_box;
static RECT q50_label_box;
static POINT q50_hover;
static POINT q50_press;
static POINT q50_drag;
static PROPSHEETPAGEA q50_page_table[2];
static PROPSHEETHEADERA q50_header;

/* ---- lines and small helpers ------------------------------------------------ */

static void q50_zero_rect(RECT *rect)
{
    rect->left = rect->top = rect->right = rect->bottom = 0;
}

/* A NULL entry in the name table would name every zero argument of a later line. */
static void q50_name(HWND window, const char *name)
{
    if (window != NULL) {
        probe_name_window(window, name);
    }
}

static void q50_answer(const char *name, long value)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", value);
    probe_end();
}

/* Several answers share one line: a list that grew too long is cut, not overflowed. */
static DWORD q50_append(char *text, DWORD used, DWORD cap, long value)
{
    char digits[12];
    DWORD count = 0;
    DWORD magnitude;

    if (used != 0 && used + 1 < cap) {
        text[used++] = ',';
    }
    if (value < 0) {
        if (used + 1 < cap) {
            text[used++] = '-';
        }
        magnitude = (DWORD) 0 - (DWORD) value;
    } else {
        magnitude = (DWORD) value;
    }
    do {
        digits[count++] = (char) ('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0);
    while (count > 0 && used + 1 < cap) {
        text[used++] = digits[--count];
    }
    text[used] = '\0';
    return used;
}

static void q50_to_screen(HWND window, RECT *rect)
{
    MapWindowPoints(window, NULL, (POINT *) rect, 2);
}

static void q50_to_sheet(RECT *rect)
{
    MapWindowPoints(NULL, q50_s, (POINT *) rect, 2);
}

static void q50_center(HWND window, const RECT *rect, long dx, POINT *point)
{
    point->x = (rect->left + rect->right) / 2 + dx;
    point->y = (rect->top + rect->bottom) / 2;
    ClientToScreen(window, point);
}

static void q50_strip(const char *name, long left, long top, long width, long height)
{
    if (width > 0 && height > 0) {
        probe_px_screen(name, left, top, width, height);
    }
}

/*
 * The box of a screen rectangle's pixels that differ from @p background, kept
 * for later steps, and the same box written as an ink line.
 */
static DWORD q50_ink(const char *name, const RECT *rect, COLORREF background, RECT *box)
{
    HDC dc = GetDC(NULL);
    DWORD count = 0;
    long x;
    long y;

    box->left = rect->right;
    box->top = rect->bottom;
    box->right = rect->left;
    box->bottom = rect->top;
    for (y = rect->top; y < rect->bottom; y++) {
        for (x = rect->left; x < rect->right; x++) {
            if (GetPixel(dc, x, y) != background) {
                count++;
                if (x < box->left) {
                    box->left = x;
                }
                if (y < box->top) {
                    box->top = y;
                }
                if (x + 1 > box->right) {
                    box->right = x + 1;
                }
                if (y + 1 > box->bottom) {
                    box->bottom = y + 1;
                }
            }
        }
    }
    if (count == 0) {
        q50_zero_rect(box);
    }
    if (rect->right > rect->left && rect->bottom > rect->top) {
        probe_px_ink(name, dc, rect, background);
    }
    ReleaseDC(NULL, dc);
    return count;
}

/*
 * A child of p, named before it exists: COMCTL32 asks its parent
 * WM_NOTIFYFORMAT while the window is being made, and the trace names the
 * window in that message (see q50_proc).
 */
static HWND q50_child(const char *class_name, const char *name, DWORD style, int x, int y,
                      int width, int height, int id, int subclass)
{
    HWND child;
    LONG actual = 0;
    int subclassed = 0;

    q50_pending = name;
    child = CreateWindowExA(0, class_name, "", style, x, y, width, height, q50_p, (HMENU) id,
                            q50_instance, NULL);
    q50_pending = NULL;
    if (child != NULL) {
        probe_name_window(child, name);
        if (subclass) {
            subclassed = probe_subclass(child, name);
        }
        actual = GetWindowLongA(child, GWL_STYLE);
    }
    probe_start("made");
    probe_str("f", name);
    probe_set("w", child);
    probe_u32("sub", (DWORD) subclassed);
    probe_hex("style", (DWORD) actual);
    probe_end();
    return child;
}

static void q50_destroy(HWND *window)
{
    if (*window != NULL) {
        DestroyWindow(*window);
        *window = NULL;
    }
}

/* A refusal its notification never used would answer the next one: say, then disarm. */
static void q50_refusal(const char *name, int still_armed)
{
    probe_start("refuse");
    probe_str("f", name);
    probe_u32("used", (DWORD) !still_armed);
    probe_u32("total", q50_refused);
    probe_end();
}

static void q50_focus_state(const char *when)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();

    probe_start("fs");
    probe_str("when", when);
    probe_window("fg", front);
    probe_window("act", active);
    probe_window("foc", focus);
    probe_end();
}

/* ---- tab controls -------------------------------------------------------- */

static void q50_tab_rect(HWND tab, int item, RECT *rect)
{
    q50_zero_rect(rect);
    if (tab != NULL) {
        probe_ask(tab, TCM_GETITEMRECT, (WPARAM) item, (LPARAM) rect);
    }
}

static void q50_tab_info(HWND tab, const char *when)
{
    long count;
    long rows;
    long current;
    long focus;

    if (tab == NULL) {
        return;
    }
    count = (long) probe_ask(tab, TCM_GETITEMCOUNT, 0, 0);
    rows = (long) probe_ask(tab, TCM_GETROWCOUNT, 0, 0);
    current = (long) probe_ask(tab, TCM_GETCURSEL, 0, 0);
    focus = (long) probe_ask(tab, TCM_GETCURFOCUS, 0, 0);
    probe_start("tinfo");
    probe_window("f", tab);
    probe_str("w", when);
    probe_s32("n", count);
    probe_s32("rows", rows);
    probe_s32("cur", current);
    probe_s32("foc", focus);
    probe_end();
}

static void q50_tab_rects(HWND tab, const char *when)
{
    int count = tab != NULL ? (int) probe_ask(tab, TCM_GETITEMCOUNT, 0, 0) : 0;
    int index;

    for (index = 0; index < count && index < Q50_TABS; index++) {
        RECT rect;

        q50_tab_rect(tab, index, &rect);
        probe_start("trc");
        probe_window("f", tab);
        probe_str("w", when);
        probe_s32("i", index);
        probe_rect("rc", &rect);
        probe_end();
    }
}

static void q50_fill_tabs(HWND tab, int count, int images)
{
    char answers[24];
    DWORD used = 0;
    LRESULT previous = 0;
    int index;

    if (tab == NULL) {
        return;
    }
    answers[0] = '\0';
    if (images && q50_images != NULL) {
        previous = probe_ask(tab, TCM_SETIMAGELIST, 0, (LPARAM) q50_images);
    }
    for (index = 0; index < count && index < Q50_TABS; index++) {
        TCITEMA item;
        LRESULT at;

        probe_zero(&item, sizeof(item));
        item.mask = TCIF_TEXT | (images ? TCIF_IMAGE : 0);
        item.pszText = (LPSTR) q50_tab_texts[index];
        item.iImage = index;
        at = probe_ask(tab, TCM_INSERTITEMA, (WPARAM) index, (LPARAM) &item);
        used = q50_append(answers, used, sizeof(answers), (long) at);
    }
    probe_start("fill");
    probe_window("f", tab);
    probe_s32("n", count);
    probe_str("r", answers);
    probe_set("oldil", (const void *) previous);
    probe_end();
}

static void q50_tab_adjust(HWND tab, const char *name, BOOL larger, const RECT *in, RECT *out)
{
    RECT rect = *in;
    LRESULT answer = probe_ask(tab, TCM_ADJUSTRECT, (WPARAM) larger, (LPARAM) &rect);

    probe_start("tadj");
    probe_str("f", name);
    probe_rect("in", in);
    probe_rect("out", &rect);
    probe_s32("r", (long) answer);
    probe_end();
    if (out != NULL) {
        *out = rect;
    }
}

static void q50_tab_hit(HWND tab, const char *name, long x, long y)
{
    TCHITTESTINFO hit;
    LRESULT item;

    hit.pt.x = x;
    hit.pt.y = y;
    hit.flags = 0;
    item = probe_ask(tab, TCM_HITTEST, 0, (LPARAM) &hit);
    probe_start("tht");
    probe_str("f", name);
    probe_point("pt", x, y);
    probe_s32("r", (long) item);
    probe_hex("fl", hit.flags);
    probe_end();
}

/* An item read back; a text pointer the control moved elsewhere is not followed. */
static void q50_tab_get(HWND tab, int item, int cap)
{
    TCITEMA entry;
    char text[32];
    LRESULT answer;
    const char *shown;

    probe_zero(&entry, sizeof(entry));
    probe_zero(text, sizeof(text));
    entry.mask = TCIF_TEXT | TCIF_IMAGE | TCIF_PARAM;
    entry.pszText = text;
    entry.cchTextMax = cap;
    entry.iImage = -7;
    entry.lParam = 0x5A5A;
    answer = probe_ask(tab, TCM_GETITEMA, (WPARAM) item, (LPARAM) &entry);
    if (entry.pszText == NULL) {
        shown = "null";
    } else if (entry.pszText != text) {
        shown = "moved";
    } else {
        shown = text[0] != '\0' ? text : "-";
    }
    probe_start("tget");
    probe_s32("i", item);
    probe_s32("cap", cap);
    probe_s32("r", (long) answer);
    probe_str("t", shown);
    probe_s32("img", entry.iImage);
    probe_hex("l", (DWORD) entry.lParam);
    probe_end();
}

static void q50_click_tab(HWND tab, int item)
{
    RECT rect;
    POINT point;

    if (tab == NULL) {
        return;
    }
    q50_tab_rect(tab, item, &rect);
    q50_center(tab, &rect, 0, &point);
    probe_in_click(point.x, point.y);
    /* A pointer left on a tab would bring its tooltip up between two ticks. */
    probe_in_park();
}

/* The item with the focus rectangle: the focus item, or the selection without one. */
static int q50_focus_index(HWND tab)
{
    long focus = (long) probe_ask(tab, TCM_GETCURFOCUS, 0, 0);
    long count = (long) probe_ask(tab, TCM_GETITEMCOUNT, 0, 0);

    if (focus < 0 || focus >= count) {
        focus = (long) probe_ask(tab, TCM_GETCURSEL, 0, 0);
    }
    return (int) focus;
}

/* Inside the tab's edges, where only the label and the focus rectangle are not face colour. */
static void q50_tab_inside(HWND tab, int item, RECT *rect)
{
    q50_tab_rect(tab, item, rect);
    rect->left += 1;
    rect->top += 1;
    rect->right -= 1;
    rect->bottom -= 1;
    q50_to_screen(tab, rect);
}

/*
 * The parts of the focused tab outside its label: the focus rectangle's
 * line lies at their outer edge, and no glyph can, since the label's box
 * holds every pixel the label draws.
 */
static void q50_focus_bands(void)
{
    const RECT *focus = &q50_focus_box;
    const RECT *label = &q50_label_box;
    long top = label->top - focus->top;
    long bottom = focus->bottom - label->bottom;
    long left = label->left - focus->left;
    long right = focus->right - label->right;
    int usable = focus->right > focus->left && label->right > label->left;

    probe_start("bands");
    probe_u32("ok", (DWORD) usable);
    probe_s32("top", top);
    probe_s32("bot", bottom);
    probe_s32("lft", left);
    probe_s32("rgt", right);
    probe_end();
    if (!usable) {
        return;
    }
    if (top > Q50_BAND) {
        top = Q50_BAND;
    }
    if (bottom > Q50_BAND) {
        bottom = Q50_BAND;
    }
    if (left > Q50_BAND) {
        left = Q50_BAND;
    }
    q50_strip("tc_ftop", focus->left, focus->top, focus->right - focus->left, top);
    q50_strip("tc_fbot", focus->left, focus->bottom - bottom, focus->right - focus->left, bottom);
    q50_strip("tc_flft", focus->left, label->top, left, label->bottom - label->top);
}

static void q50_tip_line(const char *when)
{
    RECT rect;
    RECT inside;
    RECT box;
    int visible = 0;

    q50_zero_rect(&rect);
    if (q50_tip != NULL && IsWindow(q50_tip)) {
        visible = IsWindowVisible(q50_tip) != 0;
        GetWindowRect(q50_tip, &rect);
    }
    probe_start("tipw");
    probe_str("when", when);
    probe_u32("vis", (DWORD) visible);
    probe_point("size", rect.right - rect.left, rect.bottom - rect.top);
    probe_point("rel", rect.left - q50_hover.x, rect.top - q50_hover.y);
    probe_end();
    if (visible) {
        inside = rect;
        inside.left += 1;
        inside.top += 1;
        inside.right -= 1;
        inside.bottom -= 1;
        q50_ink("tip_txt", &inside, GetSysColor(Q50_COLOR_INFOBK), &box);
    }
}

/* ---- headers ------------------------------------------------------------------- */

/* An item's rectangle; a header without HDM_GETITEMRECT lays its items side by side. */
static void q50_hd_rect(HWND header, int item, RECT *rect)
{
    q50_zero_rect(rect);
    if (header == NULL) {
        return;
    }
    if (probe_ask(header, HDM_GETITEMRECT, (WPARAM) item, (LPARAM) rect) &&
        rect->right > rect->left) {
        return;
    }
    {
        RECT client;
        long left = 0;
        int index;

        GetClientRect(header, &client);
        for (index = 0; index <= item; index++) {
            HDITEMA entry;

            probe_zero(&entry, sizeof(entry));
            entry.mask = HDI_WIDTH;
            probe_ask(header, HDM_GETITEMA, (WPARAM) index, (LPARAM) &entry);
            rect->left = left;
            left += entry.cxy;
            rect->right = left;
        }
        rect->top = 0;
        rect->bottom = client.bottom;
    }
}

static void q50_fill_header(HWND header, int count)
{
    char answers[24];
    DWORD used = 0;
    int index;

    if (header == NULL) {
        return;
    }
    answers[0] = '\0';
    for (index = 0; index < count && index < Q50_COLUMNS; index++) {
        HDITEMA item;
        LRESULT at;

        /* The fields 4.70 added after lParam stay zero and unmasked. */
        probe_zero(&item, sizeof(item));
        item.mask = HDI_TEXT | HDI_FORMAT | HDI_WIDTH;
        item.cxy = q50_header_widths[index];
        item.pszText = (LPSTR) q50_header_texts[index];
        item.cchTextMax = lstrlenA(q50_header_texts[index]) + 1;
        item.fmt = q50_header_formats[index] | HDF_STRING;
        at = probe_ask(header, HDM_INSERTITEMA, (WPARAM) index, (LPARAM) &item);
        used = q50_append(answers, used, sizeof(answers), (long) at);
    }
    probe_start("fill");
    probe_window("f", header);
    probe_s32("n", count);
    probe_str("r", answers);
    probe_end();
}

static void q50_hd_rects(HWND header, const char *when)
{
    int count = header != NULL ? (int) probe_ask(header, HDM_GETITEMCOUNT, 0, 0) : 0;
    int index;

    probe_start("hinfo");
    probe_window("f", header);
    probe_str("w", when);
    probe_s32("n", count);
    probe_end();
    for (index = 0; index < count && index < Q50_COLUMNS; index++) {
        RECT rect;

        q50_hd_rect(header, index, &rect);
        probe_start("hrc");
        probe_window("f", header);
        probe_str("w", when);
        probe_s32("i", index);
        probe_rect("rc", &rect);
        probe_end();
    }
}

static void q50_hd_get(int item)
{
    HDITEMA entry;
    char text[32];
    LRESULT answer;
    const char *shown;

    probe_zero(&entry, sizeof(entry));
    probe_zero(text, sizeof(text));
    entry.mask = HDI_TEXT | HDI_FORMAT | HDI_WIDTH | HDI_LPARAM;
    entry.pszText = text;
    entry.cchTextMax = (int) sizeof(text);
    entry.lParam = 0x5A5A;
    answer = probe_ask(q50_h1, HDM_GETITEMA, (WPARAM) item, (LPARAM) &entry);
    if (entry.pszText == NULL) {
        shown = "null";
    } else if (entry.pszText != text) {
        shown = "moved";
    } else {
        shown = text[0] != '\0' ? text : "-";
    }
    probe_start("hget");
    probe_s32("i", item);
    probe_s32("r", (long) answer);
    probe_str("t", shown);
    probe_hex("fmt", (DWORD) entry.fmt);
    probe_s32("cxy", entry.cxy);
    probe_hex("l", (DWORD) entry.lParam);
    probe_end();
}

static void q50_hd_hit(const char *name, long x, long y)
{
    HDHITTESTINFO hit;
    LRESULT answer;

    probe_zero(&hit, sizeof(hit));
    hit.pt.x = x;
    hit.pt.y = y;
    hit.iItem = -7;
    answer = probe_ask(q50_h1, HDM_HITTEST, 0, (LPARAM) &hit);
    probe_start("hht");
    probe_str("f", name);
    probe_point("pt", x, y);
    probe_s32("r", (long) answer);
    probe_hex("fl", hit.flags);
    probe_s32("i", hit.iItem);
    probe_end();
}

static void q50_hd_widths(const char *when)
{
    long widths[Q50_COLUMNS];
    int index;

    for (index = 0; index < Q50_COLUMNS; index++) {
        HDITEMA entry;

        probe_zero(&entry, sizeof(entry));
        entry.mask = HDI_WIDTH;
        entry.cxy = -7;
        widths[index] = -7;
        if (q50_h1 != NULL &&
            probe_ask(q50_h1, HDM_GETITEMA, (WPARAM) index, (LPARAM) &entry)) {
            widths[index] = entry.cxy;
        }
    }
    probe_start("hdw");
    probe_str("when", when);
    probe_s32("w0", widths[0]);
    probe_s32("w1", widths[1]);
    probe_s32("w2", widths[2]);
    probe_s32("w3", widths[3]);
    probe_end();
}

/*
 * A point the header itself calls item's divider, near its right edge, on the
 * screen; the right edge's last column when none answers.
 */
static void q50_hd_divider(int item, POINT *point)
{
    static const long offsets[6] = {-1, 0, -2, 1, -3, 2};
    RECT rect;
    long x;
    long y;
    int found = 0;
    int index;

    q50_hd_rect(q50_h1, item, &rect);
    x = rect.right - 1;
    y = (rect.top + rect.bottom) / 2;
    for (index = 0; index < 6 && !found; index++) {
        HDHITTESTINFO hit;

        probe_zero(&hit, sizeof(hit));
        hit.pt.x = rect.right + offsets[index];
        hit.pt.y = y;
        probe_ask(q50_h1, HDM_HITTEST, 0, (LPARAM) &hit);
        if ((hit.flags & HHT_ONDIVIDER) != 0 && hit.iItem == item) {
            x = hit.pt.x;
            found = 1;
        }
    }
    probe_start("div");
    probe_s32("i", item);
    probe_point("pt", x, y);
    probe_u32("ok", (DWORD) found);
    probe_end();
    point->x = x;
    point->y = y;
    ClientToScreen(q50_h1, point);
}

static void q50_drag_begin(int item, DWORD hold_ms, DWORD watch_ms)
{
    if (q50_h1 == NULL) {
        return;
    }
    q50_hd_divider(item, &q50_drag);
    probe_in_watch(watch_ms);
    probe_in_press(q50_drag.x, q50_drag.y, hold_ms);
}

static void q50_cursor_line(const char *where)
{
    HCURSOR current = GetCursor();
    HCURSOR arrow = LoadCursorA(NULL, IDC_ARROW);
    HCURSOR size_we = LoadCursorA(NULL, IDC_SIZEWE);
    const char *is;

    if (current == NULL) {
        is = "none";
    } else if (current == arrow) {
        is = "arrow";
    } else if (current == size_we) {
        is = "sizewe";
    } else {
        is = "other";
    }
    probe_start("cur");
    probe_str("at", where);
    probe_str("is", is);
    probe_end();
}

/* ---- the property sheet --------------------------------------------------------- */

static void q50_ps_button(const char *name, int id)
{
    HWND button = q50_s != NULL ? GetDlgItem(q50_s, id) : NULL;
    RECT rect;
    int enabled = 0;
    int visible = 0;

    q50_zero_rect(&rect);
    if (button != NULL) {
        GetWindowRect(button, &rect);
        q50_to_sheet(&rect);
        enabled = IsWindowEnabled(button) != 0;
        visible = IsWindowVisible(button) != 0;
    }
    probe_start("psb");
    probe_str("f", name);
    probe_set("w", button);
    probe_rect("rc", &rect);
    probe_u32("en", (DWORD) enabled);
    probe_u32("vis", (DWORD) visible);
    probe_end();
}

static void q50_ps_current(const char *when)
{
    HWND page = q50_s != NULL ? (HWND) probe_ask(q50_s, PSM_GETCURRENTPAGEHWND, 0, 0) : NULL;
    long current = q50_stc != NULL ? (long) probe_ask(q50_stc, TCM_GETCURSEL, 0, 0) : -7;
    RECT rect;

    q50_zero_rect(&rect);
    if (page != NULL) {
        GetWindowRect(page, &rect);
        q50_to_sheet(&rect);
    }
    probe_start("pcur");
    probe_str("when", when);
    probe_window("page", page);
    probe_s32("tab", current);
    probe_rect("rc", &rect);
    probe_end();
}

static void q50_button_ink(const char *name, int id)
{
    HWND button = q50_s != NULL ? GetDlgItem(q50_s, id) : NULL;
    RECT rect;
    RECT box;

    if (button == NULL || !IsWindowVisible(button)) {
        return;
    }
    /* Inside the edges, the default frame and the focus rectangle: the caption alone. */
    GetWindowRect(button, &rect);
    rect.left += 5;
    rect.top += 5;
    rect.right -= 5;
    rect.bottom -= 5;
    q50_ink(name, &rect, GetSysColor(COLOR_BTNFACE), &box);
}

/* A sheet whose current page went NULL is finished: a modeless one is ours to destroy. */
static void q50_sheet_done(const char *how)
{
    HWND sheet = q50_s;

    q50_s = NULL;
    q50_stc = NULL;
    q50_apply = NULL;
    probe_start("psdone");
    probe_str("via", how);
    probe_end();
    DestroyWindow(sheet);
}

static void q50_template_line(const BYTE *bytes)
{
    DWORD first = (DWORD) bytes[0] | ((DWORD) bytes[1] << 8) | ((DWORD) bytes[2] << 16) |
                  ((DWORD) bytes[3] << 24);
    int extended = LOWORD(first) == 1 && HIWORD(first) == 0xFFFF;
    const BYTE *style_at = extended ? bytes + 12 : bytes;
    const BYTE *ex_at = extended ? bytes + 8 : bytes + 4;
    const BYTE *rest = extended ? bytes + 16 : bytes + 8;
    DWORD style = (DWORD) style_at[0] | ((DWORD) style_at[1] << 8) | ((DWORD) style_at[2] << 16) |
                  ((DWORD) style_at[3] << 24);
    DWORD ex_style = (DWORD) ex_at[0] | ((DWORD) ex_at[1] << 8) | ((DWORD) ex_at[2] << 16) |
                     ((DWORD) ex_at[3] << 24);
    long values[5];
    int index;

    for (index = 0; index < 5; index++) {
        values[index] = (long) (short) (rest[index * 2] | (rest[index * 2 + 1] << 8));
    }
    probe_start("pstpl");
    probe_u32("ext", (DWORD) extended);
    probe_hex("style", style);
    probe_hex("exs", ex_style);
    probe_s32("n", values[0] & 0xFFFF);
    probe_point("pos", values[1], values[2]);
    probe_point("size", values[3], values[4]);
    probe_end();
}

static int CALLBACK q50_sheet_callback(HWND window, UINT message, LPARAM lparam)
{
    if (message == PSCB_INITIALIZED && window != NULL) {
        q50_name(window, "s");
        q50_name(GetDlgItem(window, PROBE_CC_ID_TABS), "stc");
        q50_name(GetDlgItem(window, PROBE_CC_ID_APPLY), "apply");
    }
    if (probe_quiet == 0) {
        probe_start("pscb");
        probe_u32("m", message);
        probe_window("w", window);
        probe_set("l", (const void *) lparam);
        probe_end();
        if (message == PSCB_PRECREATE && lparam != 0) {
            q50_template_line((const BYTE *) lparam);
        }
    }
    return 0;
}

static BOOL CALLBACK q50_page_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    int traced = probe_quiet == 0;
    BOOL result = FALSE;

    if (message == WM_INITDIALOG) {
        const PROPSHEETPAGEA *page = (const PROPSHEETPAGEA *) lparam;
        long number = page != NULL ? (long) page->lParam : 0;
        HWND focus = (HWND) wparam;
        int focus_id = focus != NULL ? GetDlgCtrlID(focus) : 0;

        if (number == 1) {
            q50_name(window, "pg1");
            q50_name(GetDlgItem(window, Q50_ID_EDIT), "ed");
        } else if (number == 2) {
            q50_name(window, "pg2");
            q50_name(GetDlgItem(window, Q50_ID_FIRST), "r1");
        }
        if (traced) {
            /* wParam is a window: the line carries its control id, never its handle. */
            probe_trace_ptr('X', window, message, (WPARAM) focus_id, lparam);
            probe_start("pinit");
            probe_s32("page", number);
            probe_window("foc", focus);
            probe_u32("size", page != NULL ? page->dwSize : 0);
            probe_hex("flags", page != NULL ? page->dwFlags : 0);
            probe_u32("same", (DWORD) (page == &q50_page_table[0] || page == &q50_page_table[1]));
            probe_end();
        }
        result = TRUE;
        if (traced) {
            probe_result(message, (LRESULT) result);
        }
    } else if (message == WM_NOTIFY && lparam != 0) {
        const NMHDR *header = (const NMHDR *) lparam;

        if (traced) {
            probe_trace_x('X', window, message, wparam, lparam);
            probe_cc_notify(lparam);
        }
        if (header->code <= PSN_FIRST && header->code >= PSN_QUERYCANCEL) {
            /* Every page agrees: to be shown, to be left, to apply, to cancel. */
            SetWindowLongA(window, DWL_MSGRESULT, PSNRET_NOERROR);
            result = TRUE;
        }
        if (traced) {
            probe_result(message, (LRESULT) result);
        }
    }
    return result;
}

/* ---- steps: bind ------------------------------------------------------------------- */

static int q50_wait(void)
{
    return 1;
}

static int q50_bind(void)
{
    int missing;

    probe_phase("bind");
    missing = probe_cc_bind(NULL);
    if (probe_cc.InitCommonControls != NULL) {
        probe_cc.InitCommonControls();
    }
    probe_start("icc");
    probe_s32("miss", missing);
    probe_u32("init", (DWORD) (probe_cc.InitCommonControls != NULL));
    probe_end();
    return 1;
}

/* ---- steps: tabs --------------------------------------------------------------------- */

static int q50_tc_make(void)
{
    int count = -7;
    int cx = -7;
    int cy = -7;

    probe_phase("tc_make");
    probe_forget_windows(1);
    q50_t1 = q50_child(WC_TABCONTROLA, "t1",
                       WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_TABS | TCS_TOOLTIPS, 10, 10,
                       400, 120, Q50_ID_T1, 1);
    q50_tip = q50_t1 != NULL ? (HWND) probe_ask(q50_t1, TCM_GETTOOLTIPS, 0, 0) : NULL;
    if (q50_tip != NULL) {
        probe_name_window(q50_tip, "tip");
    }
    if (probe_cc.ImageList_LoadImageA != NULL) {
        q50_images = probe_cc.ImageList_LoadImageA(q50_instance, "Q50B", 16, 4, RGB(255, 0, 255),
                                                   IMAGE_BITMAP, 0);
    }
    if (q50_images != NULL && probe_cc.ImageList_GetImageCount != NULL) {
        count = probe_cc.ImageList_GetImageCount(q50_images);
    }
    if (q50_images != NULL && probe_cc.ImageList_GetIconSize != NULL) {
        probe_cc.ImageList_GetIconSize(q50_images, &cx, &cy);
    }
    probe_start("il");
    probe_set("h", q50_images);
    probe_s32("n", count);
    probe_point("size", cx, cy);
    probe_set("tip", q50_tip);
    probe_end();
    q50_fill_tabs(q50_t1, Q50_TABS, 1);
    return 1;
}

static int q50_tc_read(void)
{
    RECT client;
    RECT adjusted;
    RECT fixed;
    RECT rect;
    RECT first;
    RECT last;
    LRESULT answer;
    char name[4];
    int index;

    probe_phase("tc_read");
    if (q50_t1 == NULL) {
        return 1;
    }
    q50_tab_info(q50_t1, "made");
    q50_tab_rects(q50_t1, "made");
    GetClientRect(q50_t1, &client);
    q50_tab_adjust(q50_t1, "false", FALSE, &client, &adjusted);
    q50_tab_adjust(q50_t1, "true", TRUE, &adjusted, NULL);
    fixed.left = 0;
    fixed.top = 0;
    fixed.right = 100;
    fixed.bottom = 50;
    q50_tab_adjust(q50_t1, "fixed", TRUE, &fixed, NULL);
    for (index = 0; index < Q50_TABS; index++) {
        q50_tab_rect(q50_t1, index, &rect);
        name[0] = 'c';
        name[1] = (char) ('0' + index);
        name[2] = '\0';
        q50_tab_hit(q50_t1, name, (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    }
    q50_tab_rect(q50_t1, 0, &first);
    q50_tab_rect(q50_t1, Q50_TABS - 1, &last);
    q50_tab_hit(q50_t1, "icon", first.left + 8, (first.top + first.bottom) / 2);
    q50_tab_hit(q50_t1, "right", last.right + 10, (last.top + last.bottom) / 2);
    q50_tab_hit(q50_t1, "body", 20, client.bottom - 10);
    for (index = 0; index < Q50_TABS; index++) {
        q50_tab_get(q50_t1, index, 32);
    }
    q50_tab_get(q50_t1, 2, 3);
    /* Width counts only with TCS_FIXEDWIDTH; the height counts here too. */
    answer = probe_ask(q50_t1, TCM_SETITEMSIZE, 0, MAKELPARAM(60, 24));
    probe_start("tsz");
    probe_hex("r", (DWORD) answer);
    probe_point("old", (long) LOWORD(answer), (long) HIWORD(answer));
    probe_end();
    q50_tab_rects(q50_t1, "size");
    /*
     * Little more than the usual padding: five tabs grown wider than 400 would
     * bring an up-down control, whose handle t1 would then be told.
     */
    answer = probe_ask(q50_t1, TCM_SETPADDING, 0, MAKELPARAM(7, 4));
    q50_answer("padding", (long) answer);
    q50_tab_rects(q50_t1, "pad");
    q50_tab_info(q50_t1, "pad");
    return 1;
}

static int q50_tc_three(void)
{
    probe_phase("tc_three");
    q50_click_tab(q50_t1, 2);
    return 1;
}

static int q50_tc_four(void)
{
    q50_tab_info(q50_t1, "three");
    probe_phase("tc_four");
    q50_refuse_tab = 1;
    q50_click_tab(q50_t1, 3);
    return 1;
}

static int q50_tc_keys(void)
{
    q50_refusal("tab", q50_refuse_tab);
    q50_refuse_tab = 0;
    q50_tab_info(q50_t1, "four");
    probe_phase("tc_keys");
    if (q50_t1 != NULL) {
        SetFocus(q50_t1);
        probe_in_key(VK_RIGHT);
        probe_in_key(VK_LEFT);
        probe_in_key(VK_END);
    }
    return 1;
}

static int q50_tc_setcur(void)
{
    LRESULT old;

    q50_tab_info(q50_t1, "keys");
    probe_phase("tc_setc");
    if (q50_t1 == NULL) {
        return 1;
    }
    old = SendMessageA(q50_t1, TCM_SETCURSEL, 1, 0);
    q50_answer("setcursel", (long) old);
    q50_tab_info(q50_t1, "setcur");
    return 1;
}

/* The selected tab's top edge, then the focused item's ink with the focus. */
static int q50_tc_px(void)
{
    RECT rect;
    long current;

    probe_phase("tc_px");
    probe_in_park();
    if (q50_t1 == NULL) {
        return 1;
    }
    current = (long) probe_ask(q50_t1, TCM_GETCURSEL, 0, 0);
    q50_tab_rect(q50_t1, (int) current, &rect);
    probe_px_client("tc_top", q50_t1, rect.left - 3, rect.top - 3, rect.right - rect.left + 6, 5);
    q50_focus_item = q50_focus_index(q50_t1);
    q50_tab_inside(q50_t1, q50_focus_item, &rect);
    q50_ink("tc_foc", &rect, GetSysColor(COLOR_BTNFACE), &q50_focus_box);
    SetFocus(q50_p);
    return 1;
}

/* The same item with the focus on p: its label alone. */
static int q50_tc_px2(void)
{
    RECT rect;

    probe_phase("tc_px2");
    if (q50_t1 == NULL) {
        return 1;
    }
    q50_tab_inside(q50_t1, q50_focus_item, &rect);
    q50_ink("tc_lab", &rect, GetSysColor(COLOR_BTNFACE), &q50_label_box);
    SetFocus(q50_t1);
    return 1;
}

static int q50_tc_px3(void)
{
    RECT rect;
    RECT again;

    probe_phase("tc_px3");
    if (q50_t1 == NULL) {
        return 1;
    }
    q50_tab_inside(q50_t1, q50_focus_item, &rect);
    q50_ink("tc_foc2", &rect, GetSysColor(COLOR_BTNFACE), &again);
    q50_focus_bands();
    return 1;
}

static int q50_tc_hover(void)
{
    RECT rect;

    probe_phase("tc_hover");
    if (q50_t1 == NULL) {
        return 1;
    }
    q50_tab_rect(q50_t1, 1, &rect);
    q50_center(q50_t1, &rect, 0, &q50_hover);
    probe_in_move(q50_hover.x, q50_hover.y);
    return 1;
}

static int q50_tc_tip(void)
{
    q50_tip_line("hover");
    probe_phase("tc_unhov");
    probe_in_park();
    return 1;
}

static int q50_tc_multi(void)
{
    q50_tip_line("parked");
    probe_phase("tc_multi");
    q50_t2 = q50_child(WC_TABCONTROLA, "t2",
                       WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_MULTILINE | TCS_FIXEDWIDTH,
                       10, 140, 180, 120, Q50_ID_T2, 1);
    q50_fill_tabs(q50_t2, Q50_TABS, 1);
    return 1;
}

static int q50_tc_buttons(void)
{
    RECT client;

    q50_tab_info(q50_t2, "made");
    q50_tab_rects(q50_t2, "made");
    if (q50_t2 != NULL) {
        GetClientRect(q50_t2, &client);
        q50_tab_adjust(q50_t2, "t2", FALSE, &client, NULL);
    }
    probe_phase("tc_btn");
    q50_t3 = q50_child(WC_TABCONTROLA, "t3", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_BUTTONS,
                       10, 270, 570, 60, Q50_ID_T3, 1);
    q50_fill_tabs(q50_t3, Q50_TABS, 1);
    return 1;
}

static int q50_tc_press(void)
{
    RECT rect;

    q50_tab_info(q50_t3, "made");
    q50_tab_rects(q50_t3, "made");
    probe_phase("tc_press");
    if (q50_t3 == NULL) {
        return 1;
    }
    q50_tab_rect(q50_t3, 2, &rect);
    q50_center(q50_t3, &rect, 0, &q50_press);
    probe_in_watch(3000);
    probe_in_press(q50_press.x, q50_press.y, 2500);
    return 1;
}

/* Held down: the edges above and left of the pointer, where its arrow is not. */
static int q50_tc_held(void)
{
    RECT rect;

    if (q50_t3 != NULL) {
        q50_tab_rect(q50_t3, 2, &rect);
        probe_px_client("tb_ptop", q50_t3, rect.left - 2, rect.top - 2, rect.right - rect.left + 4,
                        4);
        probe_px_client("tb_plft", q50_t3, rect.left - 2, rect.top - 2, 5,
                        rect.bottom - rect.top + 4);
        q50_tab_info(q50_t3, "held");
    }
    probe_in_release();
    probe_in_watch_off();
    probe_in_park();
    return 1;
}

static int q50_tc_super(void)
{
    int registered;

    q50_tab_info(q50_t3, "released");
    probe_phase("tc_super");
    registered = probe_cc_superclass(WC_TABCONTROLA, "W95T_TC", "ts");
    q50_answer("super_tc", registered);
    q50_ts = q50_child("W95T_TC", "ts", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_TABS, 200,
                       140, 380, 110, Q50_ID_TS, 0);
    q50_fill_tabs(q50_ts, 2, 0);
    return 1;
}

static int q50_tc_end(void)
{
    BOOL destroyed = FALSE;

    q50_tab_info(q50_ts, "made");
    q50_tab_rects(q50_ts, "made");
    probe_phase("tc_end");
    q50_destroy(&q50_t1);
    q50_destroy(&q50_t2);
    q50_destroy(&q50_t3);
    q50_destroy(&q50_ts);
    q50_tip = NULL;
    /* A tab control never destroys the image list it was given. */
    if (q50_images != NULL && probe_cc.ImageList_Destroy != NULL) {
        destroyed = probe_cc.ImageList_Destroy(q50_images);
    }
    q50_images = NULL;
    q50_answer("il_destroy", (long) destroyed);
    return 1;
}

/* ---- steps: header ---------------------------------------------------------------- */

static int q50_hd_make(void)
{
    RECT client;
    RECT place;
    WINDOWPOS position;
    HDLAYOUT layout;
    LRESULT answer;

    probe_phase("hd_make");
    probe_forget_windows(1);
    q50_h1 = q50_child(WC_HEADERA, "h1", WS_CHILD | WS_VISIBLE | HDS_BUTTONS | HDS_HORZ, 0, 0, 0,
                       0, Q50_ID_H1, 1);
    if (q50_h1 == NULL) {
        return 1;
    }
    GetClientRect(q50_p, &client);
    place = client;
    probe_zero(&position, sizeof(position));
    layout.prc = &place;
    layout.pwpos = &position;
    answer = probe_ask(q50_h1, HDM_LAYOUT, 0, (LPARAM) &layout);
    probe_start("hlay");
    probe_s32("r", (long) answer);
    probe_rect("in", &client);
    probe_rect("out", &place);
    probe_end();
    probe_start("hlay2");
    probe_window("w", position.hwnd);
    probe_window("after", position.hwndInsertAfter);
    probe_point("pos", position.x, position.y);
    probe_point("size", position.cx, position.cy);
    probe_hex("flags", position.flags);
    probe_end();
    SetWindowPos(q50_h1, position.hwndInsertAfter, position.x, position.y, position.cx,
                 position.cy, position.flags);
    q50_fill_header(q50_h1, Q50_COLUMNS);
    return 1;
}

static int q50_hd_read(void)
{
    RECT rect;
    RECT client;
    char name[6];
    long middle;
    int index;
    int side;

    probe_phase("hd_read");
    if (q50_h1 == NULL) {
        return 1;
    }
    q50_hd_rects(q50_h1, "made");
    for (index = 0; index < Q50_COLUMNS; index++) {
        q50_hd_get(index);
    }
    q50_hd_rect(q50_h1, 0, &rect);
    middle = (rect.top + rect.bottom) / 2;
    for (index = 0; index < Q50_COLUMNS; index++) {
        q50_hd_rect(q50_h1, index, &rect);
        name[0] = 'c';
        name[1] = (char) ('0' + index);
        name[2] = '\0';
        q50_hd_hit(name, (rect.left + rect.right) / 2, middle);
    }
    for (index = 0; index < Q50_COLUMNS; index++) {
        q50_hd_rect(q50_h1, index, &rect);
        for (side = -1; side <= 1; side++) {
            name[0] = 'd';
            name[1] = (char) ('0' + index);
            name[2] = side < 0 ? '-' : '+';
            name[3] = '2';
            name[4] = '\0';
            if (side == 0) {
                name[2] = '\0';
            }
            q50_hd_hit(name, rect.right + 2 * side, middle);
        }
    }
    GetClientRect(q50_h1, &client);
    q50_hd_hit("below", 20, client.bottom + 5);
    q50_hd_hit("after", rect.right + 20, middle);
    q50_hd_hit("far", client.right + 5, middle);
    q50_hd_hit("left", -3, middle);
    return 1;
}

static int q50_hd_click(void)
{
    RECT rect;
    POINT point;

    probe_phase("hd_click");
    if (q50_h1 == NULL) {
        return 1;
    }
    q50_hd_rect(q50_h1, 1, &rect);
    q50_center(q50_h1, &rect, 0, &point);
    probe_in_click(point.x, point.y);
    probe_in_park();
    return 1;
}

/* A quarter of the item right of the last click: never the second half of a double-click. */
static int q50_hd_press(void)
{
    RECT rect;

    probe_phase("hd_press");
    if (q50_h1 == NULL) {
        return 1;
    }
    q50_hd_rect(q50_h1, 1, &rect);
    q50_center(q50_h1, &rect, (rect.right - rect.left) / 4, &q50_press);
    probe_in_watch(3000);
    probe_in_press(q50_press.x, q50_press.y, 2500);
    return 1;
}

/* Held down: the top rows, the left columns and the bottom left, where the arrow is not. */
static int q50_hd_held(void)
{
    RECT rect;

    if (q50_h1 != NULL) {
        q50_hd_rect(q50_h1, 1, &rect);
        probe_px_client("hd_ptop", q50_h1, rect.left - 2, rect.top, rect.right - rect.left + 4, 2);
        probe_px_client("hd_plft", q50_h1, rect.left - 2, rect.top, 4, rect.bottom - rect.top);
        probe_px_client("hd_pbot", q50_h1, rect.left - 2, rect.bottom - 2,
                        (rect.right - rect.left) / 2, 2);
    }
    probe_in_release();
    probe_in_watch_off();
    probe_in_park();
    return 1;
}

static int q50_hd_drag(void)
{
    q50_hd_widths("start");
    probe_phase("hd_drag");
    q50_drag_begin(0, 3500, 4000);
    return 1;
}

static int q50_hd_move10(void)
{
    if (q50_h1 != NULL) {
        probe_in_move(q50_drag.x + 10, q50_drag.y);
    }
    return 1;
}

static int q50_hd_move20(void)
{
    if (q50_h1 != NULL) {
        probe_in_move(q50_drag.x + 20, q50_drag.y);
    }
    return 1;
}

static int q50_hd_drop(void)
{
    if (q50_h1 != NULL) {
        probe_in_move(q50_drag.x + 30, q50_drag.y);
    }
    probe_in_release();
    probe_in_watch_off();
    probe_in_park();
    return 1;
}

static int q50_hd_full(void)
{
    LONG style;

    q50_hd_widths("drag");
    probe_phase("hd_full");
    if (q50_h1 == NULL) {
        return 1;
    }
    style = GetWindowLongA(q50_h1, GWL_STYLE);
    SetWindowLongA(q50_h1, GWL_STYLE, style | HDS_FULLDRAG);
    q50_drag_begin(0, 3500, 4000);
    return 1;
}

static int q50_hd_refuse(void)
{
    q50_hd_widths("full");
    probe_phase("hd_refus");
    q50_refuse_track = 1;
    q50_drag_begin(0, 2500, 3000);
    return 1;
}

static int q50_hd_dbl(void)
{
    POINT point;

    q50_refusal("track", q50_refuse_track);
    q50_refuse_track = 0;
    q50_hd_widths("refused");
    probe_phase("hd_dbl");
    if (q50_h1 == NULL) {
        return 1;
    }
    q50_hd_divider(1, &point);
    probe_in_dblclick(point.x, point.y);
    probe_in_park();
    return 1;
}

static int q50_hd_cursor(void)
{
    POINT point;

    q50_hd_widths("dbl");
    probe_phase("hd_curs");
    if (q50_h1 == NULL) {
        return 1;
    }
    q50_hd_divider(2, &point);
    probe_in_move(point.x, point.y);
    return 1;
}

static int q50_hd_cursor2(void)
{
    RECT rect;
    POINT point;

    q50_cursor_line("divider");
    probe_phase("hd_curs2");
    if (q50_h1 == NULL) {
        return 1;
    }
    q50_hd_rect(q50_h1, 2, &rect);
    q50_center(q50_h1, &rect, 0, &point);
    probe_in_move(point.x, point.y);
    return 1;
}

static int q50_hd_super(void)
{
    int registered;

    q50_cursor_line("item");
    probe_in_park();
    probe_phase("hd_super");
    registered = probe_cc_superclass(WC_HEADERA, "W95T_HD", "hs");
    q50_answer("super_hd", registered);
    q50_hs = q50_child("W95T_HD", "hs", WS_CHILD | WS_VISIBLE | HDS_BUTTONS | HDS_HORZ, 10, 120,
                       300, 24, Q50_ID_HS, 0);
    q50_fill_header(q50_hs, 2);
    return 1;
}

static int q50_hd_end(void)
{
    q50_hd_rects(q50_hs, "made");
    probe_phase("hd_end");
    q50_destroy(&q50_h1);
    q50_destroy(&q50_hs);
    return 1;
}

/* ---- steps: property sheet ------------------------------------------------------ */

static int q50_ps_make(void)
{
    RECT rect;
    RECT client;
    int answer;
    int index;

    probe_phase("ps_make");
    probe_forget_windows(1);
    if (probe_cc.PropertySheetA == NULL) {
        q50_answer("sheet_fn", 0);
        return 1;
    }
    probe_zero(q50_page_table, sizeof(q50_page_table));
    for (index = 0; index < 2; index++) {
        q50_page_table[index].dwSize = Q50_PSP_SIZE;
        q50_page_table[index].dwFlags = PSP_DEFAULT;
        q50_page_table[index].hInstance = q50_instance;
        q50_page_table[index].pszTemplate = index == 0 ? "Q50P1" : "Q50P2";
        q50_page_table[index].pfnDlgProc = (DLGPROC) q50_page_proc;
        q50_page_table[index].lParam = index + 1;
    }
    probe_zero(&q50_header, sizeof(q50_header));
    q50_header.dwSize = Q50_PSH_SIZE;
    q50_header.dwFlags = PSH_PROPSHEETPAGE | PSH_MODELESS | PSH_USECALLBACK;
    q50_header.hwndParent = q50_p;
    q50_header.hInstance = q50_instance;
    q50_header.pszCaption = "Q50 sheet";
    q50_header.nPages = 2;
    q50_header.nStartPage = 0;
    q50_header.ppsp = q50_page_table;
    q50_header.pfnCallback = q50_sheet_callback;
    /* Should the sheet run a loop of its own after all, Escape ends it. */
    probe_in_watch(4000);
    answer = probe_cc.PropertySheetA(&q50_header);
    probe_in_watch_off();
    q50_s = answer != 0 && answer != -1 ? (HWND) answer : NULL;
    probe_start("sheet");
    probe_set("r", q50_s);
    probe_u32("bad", (DWORD) (answer == -1));
    probe_end();
    if (q50_s == NULL) {
        return 1;
    }
    q50_name(q50_s, "s");
    q50_stc = (HWND) probe_ask(q50_s, PSM_GETTABCONTROL, 0, 0);
    q50_name(q50_stc, "stc");
    q50_apply = GetDlgItem(q50_s, PROBE_CC_ID_APPLY);
    q50_name(q50_apply, "apply");
    GetWindowRect(q50_s, &rect);
    GetClientRect(q50_s, &client);
    probe_start("psw");
    probe_rect("rc", &rect);
    probe_rect("cl", &client);
    probe_hex("style", (DWORD) GetWindowLongA(q50_s, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q50_s, GWL_EXSTYLE));
    probe_end();
    q50_ps_button("ok", IDOK);
    q50_ps_button("cancel", IDCANCEL);
    q50_ps_button("apply", PROBE_CC_ID_APPLY);
    q50_ps_button("help", Q50_IDHELP);
    if (q50_stc != NULL) {
        GetWindowRect(q50_stc, &rect);
        q50_to_sheet(&rect);
        probe_start("pstc");
        probe_rect("rc", &rect);
        probe_end();
        q50_tab_info(q50_stc, "sheet");
        q50_tab_rects(q50_stc, "sheet");
    }
    q50_ps_current("made");
    return 1;
}

static int q50_ps_paint(void)
{
    RECT rect;
    RECT item;
    RECT box;
    COLORREF face = GetSysColor(COLOR_BTNFACE);

    probe_phase("ps_paint");
    probe_in_park();
    if (q50_s == NULL) {
        return 1;
    }
    /* The frame below the buttons and left of the tabs: edges, no caption. */
    GetWindowRect(q50_s, &rect);
    q50_strip("ps_bot", rect.left, rect.bottom - 4, rect.right - rect.left, 4);
    q50_strip("ps_lft", rect.left, (rect.top + rect.bottom) / 2, 8, 4);
    if (q50_stc != NULL) {
        GetWindowRect(q50_stc, &rect);
        q50_strip("pt_bot", rect.left, rect.bottom - 3, rect.right - rect.left, 3);
        q50_strip("pt_lft", rect.left, rect.bottom - 12, 4, 9);
        q50_tab_inside(q50_stc, 0, &item);
        q50_ink("pt_ink0", &item, face, &box);
        q50_tab_inside(q50_stc, 1, &item);
        q50_ink("pt_ink1", &item, face, &box);
    }
    q50_button_ink("pb_ok", IDOK);
    q50_button_ink("pb_can", IDCANCEL);
    q50_button_ink("pb_app", PROBE_CC_ID_APPLY);
    return 1;
}

static int q50_ps_changed(void)
{
    HWND page;
    LRESULT answer;

    probe_phase("ps_chg");
    if (q50_s == NULL) {
        return 1;
    }
    page = (HWND) probe_ask(q50_s, PSM_GETCURRENTPAGEHWND, 0, 0);
    answer = SendMessageA(q50_s, PSM_CHANGED, (WPARAM) page, 0);
    q50_answer("changed", (long) answer);
    q50_ps_button("apply", PROBE_CC_ID_APPLY);
    return 1;
}

/* Ctrl stays down until the next tick, so the Tab is read with it held. */
static int q50_ps_ctab(void)
{
    int brought = 0;

    probe_phase("ps_ctab");
    if (q50_s == NULL) {
        return 1;
    }
    if (GetForegroundWindow() != q50_s) {
        brought = SetForegroundWindow(q50_s) != 0;
    }
    q50_answer("brought", brought);
    q50_focus_state("ctab");
    probe_in_watch(3000);
    probe_in_key_down(VK_CONTROL);
    probe_in_key(VK_TAB);
    return 1;
}

static int q50_ps_ctab_up(void)
{
    probe_in_key_up(VK_CONTROL);
    q50_ps_current("ctab");
    q50_focus_state("ctab");
    return 1;
}

static int q50_ps_cstab(void)
{
    probe_phase("ps_cstab");
    if (q50_s == NULL) {
        return 1;
    }
    probe_in_key_down(VK_CONTROL);
    probe_in_key_down(VK_SHIFT);
    probe_in_key(VK_TAB);
    return 1;
}

static int q50_ps_cstab_up(void)
{
    probe_in_key_up(VK_SHIFT);
    probe_in_key_up(VK_CONTROL);
    probe_in_watch_off();
    q50_ps_current("cstab");
    q50_focus_state("cstab");
    return 1;
}

static int q50_ps_setcur(void)
{
    LRESULT answer;

    probe_phase("ps_setc");
    if (q50_s == NULL) {
        return 1;
    }
    answer = SendMessageA(q50_s, PSM_SETCURSEL, 1, 0);
    q50_answer("setcursel", (long) answer);
    q50_ps_current("setcur");
    return 1;
}

static int q50_ps_apply(void)
{
    RECT rect;

    probe_phase("ps_apply");
    if (q50_s == NULL || q50_apply == NULL) {
        return 1;
    }
    q50_ps_button("apply", PROBE_CC_ID_APPLY);
    GetWindowRect(q50_apply, &rect);
    probe_in_click((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    probe_in_park();
    return 1;
}

static int q50_ps_ok(void)
{
    LRESULT answer;

    q50_ps_button("apply", PROBE_CC_ID_APPLY);
    q50_ps_current("applied");
    q50_focus_state("applied");
    probe_phase("ps_ok");
    if (q50_s == NULL) {
        return 1;
    }
    answer = SendMessageA(q50_s, PSM_PRESSBUTTON, PSBTN_OK, 0);
    q50_answer("pressbutton", (long) answer);
    if (q50_s != NULL) {
        q50_ps_current("ok");
        if (probe_ask(q50_s, PSM_GETCURRENTPAGEHWND, 0, 0) == 0) {
            q50_sheet_done("step");
        }
    }
    return 1;
}

static int q50_ps_end(void)
{
    probe_start("psgone");
    probe_u32("alive", (DWORD) (q50_s != NULL && IsWindow(q50_s)));
    probe_end();
    probe_phase("ps_end");
    if (q50_s != NULL) {
        q50_sheet_done("forced");
    }
    q50_focus_state("end");
    return 1;
}

static int q50_end(void)
{
    probe_phase("end_p");
    probe_in_park();
    KillTimer(q50_p, Q50_TIMER);
    probe_env("end");
    DestroyWindow(q50_p);
    return 1;
}

static const Q50Step q50_steps[] = {
    q50_bind,

    q50_tc_make,    q50_tc_read,  q50_tc_three,  q50_tc_four,  q50_tc_keys,    q50_tc_setcur,
    q50_tc_px,      q50_tc_px2,   q50_tc_px3,    q50_tc_hover, q50_wait,       q50_wait,
    q50_tc_tip,     q50_tc_multi, q50_tc_buttons, q50_tc_press, q50_tc_held,   q50_tc_super,
    q50_tc_end,

    q50_hd_make,    q50_hd_read,  q50_hd_click,  q50_hd_press, q50_hd_held,    q50_hd_drag,
    q50_hd_move10,  q50_hd_move20, q50_hd_drop,  q50_hd_full,  q50_hd_move10,  q50_hd_move20,
    q50_hd_drop,    q50_hd_refuse, q50_hd_drop,  q50_hd_dbl,   q50_hd_cursor,  q50_hd_cursor2,
    q50_hd_super,   q50_hd_end,

    q50_ps_make,    q50_ps_paint, q50_ps_changed, q50_ps_ctab, q50_ps_ctab_up, q50_ps_cstab,
    q50_ps_cstab_up, q50_ps_setcur, q50_ps_apply, q50_ps_ok,   q50_ps_end,

    q50_end,
};

/* A step that opens a loop of its own must not have its own tick run it again. */
static void q50_tick(void)
{
    if (q50_busy) {
        return;
    }
    q50_busy = 1;
    if (q50_step < sizeof(q50_steps) / sizeof(q50_steps[0]) && q50_steps[q50_step]()) {
        q50_step++;
    }
    q50_busy = 0;
}

/* ---- procedure and program ------------------------------------------------- */

static LRESULT q50_notify(HWND window, WPARAM wparam, LPARAM lparam)
{
    const NMHDR *header = (const NMHDR *) lparam;
    UINT code = header->code;

    if (code == TCN_SELCHANGING && q50_refuse_tab) {
        q50_refuse_tab = 0;
        q50_refused++;
        return TRUE;
    }
    if (code == HDN_BEGINTRACKA && q50_refuse_track) {
        q50_refuse_track = 0;
        q50_refused++;
        return TRUE;
    }
    if (code == TTN_NEEDTEXTA) {
        TOOLTIPTEXTA *tip = (TOOLTIPTEXTA *) lparam;

        tip->lpszText = (LPSTR) (header->idFrom < Q50_TABS ? q50_tip_texts[header->idFrom] : "Tip");
        tip->hinst = NULL;
        return 0;
    }
    if (code == TTN_NEEDTEXTW) {
        Q50TipW *tip = (Q50TipW *) lparam;

        tip->lpszText = (WCHAR *) q50_tip_wide;
        tip->hinst = NULL;
        return 0;
    }
    if (code == TCN_SELCHANGE && probe_quiet == 0) {
        q50_tab_info(header->hwndFrom, "chg");
    }
    return DefWindowProcA(window, WM_NOTIFY, wparam, lparam);
}

static LRESULT CALLBACK q50_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != Q50_WM_SYSTIMER;
    LRESULT result;

    if (message == WM_NCCREATE && q50_p == NULL) {
        probe_name_window(window, "p");
    }
    /* A control still being made already names itself in what it sends its parent. */
    if (q50_pending != NULL && message == WM_NOTIFYFORMAT && wparam != 0) {
        probe_name_window((HWND) wparam, q50_pending);
    }
    if (q50_pending != NULL && message == WM_PARENTNOTIFY && LOWORD(wparam) == WM_CREATE &&
        lparam != 0) {
        probe_name_window((HWND) lparam, q50_pending);
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_NOTIFY) {
            probe_cc_notify(lparam);
        }
    }
    if (message == WM_TIMER && wparam == Q50_TIMER) {
        q50_tick();
        result = 0;
    } else if (message == WM_NOTIFY && lparam != 0) {
        result = q50_notify(window, wparam, lparam);
    } else if (message == WM_DESTROY && window == q50_p) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q50_ID);
    probe_in_init(Q50_ID);
    q50_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q50_proc;
    wc.hInstance = q50_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "W95T_Q50";
    RegisterClassA(&wc);

    probe_phase("create");
    q50_p = CreateWindowExA(0, "W95T_Q50", "Q50", WS_OVERLAPPEDWINDOW, 10, 10, 600, 420, NULL, NULL,
                            q50_instance, NULL);
    probe_check(q50_p != NULL, "created");
    if (q50_p == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q50_p, SW_SHOW);
    UpdateWindow(q50_p);
    SetForegroundWindow(q50_p);
    probe_phase("settle");
    SetTimer(q50_p, Q50_TIMER, Q50_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != Q50_WM_SYSTIMER) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        if (q50_s != NULL && SendMessageA(q50_s, PSM_ISDIALOGMESSAGE, 0, (LPARAM) &message)) {
            if (q50_s != NULL && probe_ask(q50_s, PSM_GETCURRENTPAGEHWND, 0, 0) == 0) {
                q50_sheet_done("loop");
            }
            continue;
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_start("done");
    probe_u32("steps", q50_step);
    probe_u32("refused", q50_refused);
    probe_u32("watch", probe_in_watch_fired());
    probe_u32("fired", probe_in_fired());
    probe_end();
    probe_check(probe_cc.module != NULL, "comctl32");
    probe_check(!IsWindow(q50_p), "closed");
    /* A COMCTL32 loop may hold the step timer up while a button is down: counted, not failed. */
    probe_start("fired");
    probe_u32("n", probe_in_fired());
    probe_end();
    probe_finish();
}
