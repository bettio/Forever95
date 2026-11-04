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
 * COMCTL32 4.70's list view and tree view: what the system sends them, what
 * they tell their parent, how they answer, and what they draw.
 *
 * Window p (a WS_OVERLAPPEDWINDOW at 10,10 600x440) holds one control at a
 * time, each at 10,10 in p's client:
 *   lv  SysListView32, report view, LVS_SHOWSELALWAYS | LVS_EDITLABELS,
 *       400x200: columns Name, Size and Kind; items "Item A" to "Item H",
 *       lParams 100 to 107, images 0 to 7 of this probe's CC16 (small) and
 *       CC32 (normal) strips; lh is its header, le its label editor;
 *   ls  a superclassed list view traced from its first message: made hidden,
 *       given a column quietly (the header that makes would put its own handle
 *       in the trace), two items, then shown;
 *   tv  SysTreeView32, lines, buttons, lines at the root, TVS_SHOWSELALWAYS |
 *       TVS_EDITLABELS, 400x260: R1 (lParam 1) holding C10, C11 (with G111 and
 *       G112) and C12; R2 holding Zeta (21), Alpha (22) and Mid (23), inserted
 *       with TVI_SORT; R3; te is its label editor;
 *   ts  a superclassed tree view traced from its first message, two items,
 *       TVS_NOTOOLTIPS for the same reason as ls's quiet column.
 * lv and tv are subclassed, so everything the system sends them is traced
 * under their names. Trace kinds: S, D, G and R as in every probe. A WM_NOTIFY
 * to p is followed by CC470's lines for its code. NM_CUSTOMDRAW is traced only
 * in one step per control, which answers CDRF_NOTIFYITEMDRAW, and is counted
 * otherwise ("cdn" when the control goes). COMCTL32 is taken by name.
 *
 * The probe's own messages to a control carry pointers, so they go to its
 * procedure directly (CallWindowProcA): its subclass would print their
 * addresses, while what the control tells p meanwhile is still traced.
 * Readings are asked quietly and printed on lines of their own; items are
 * told apart by index and lParam, never by handle; the controls' own pictures
 * and text never go into a strip: edges, lines, button boxes, bars and focus
 * rectangles do, text is "ink".
 *
 * Lines of this probe's own: il (an image list loaded), setil, col, item,
 * lvinfo, colw, irb/iri/irl (an item's bounds, icon and label), src (a
 * subitem), hrc (a header item), lhit (LVM_HITTEST), lsel (selected indexes
 * and focus), fc (focus and capture), sort, find, edit/etext (a label editor),
 * ltext/ttext (an item's text), exst, vrc/vrl/arr/org (a view), lsitems, ins,
 * walk (the tree by ROOT, CHILD and NEXT as lParams, children in
 * parentheses), tvinfo, trc/trw (a tree item's text and row), trun
 * (TVM_HITTEST along R1's row, as runs), thit, exp, caret, ans, cdn.
 *
 * Steps, one a tick of 500 ms: lv made and filled; its rectangles, widths,
 * header and hit tests; clicks on items 2, Ctrl+4 and Shift+6; Down, End,
 * Home and Space; the Size column's header; LVM_SORTITEMS by lParam,
 * descending, and LVM_FINDITEMA; three label edits of item 0 (accepted,
 * cancelled, refused); a drag begun on item 3; a double-click on item 5; grid
 * lines and full-row selection, with strips; the custom-draw step; the icon,
 * small icon and list views; ls. Then tv made; its counts, rectangles and hit
 * tests; R1 expanded and collapsed by message, then opened by its button; C11
 * clicked and double-clicked; Down, Right, Left, Left, the keypad's *, Home,
 * End and G; two label edits of C12; a drag begun on R3; TVM_SORTCHILDREN on
 * R1 (again once C10 reads "zz"), R2 deleted; strips; the custom-draw step;
 * ts. About 26 seconds.
 */

#include "PROBEPX.H"
#include "CC470.H"

#define Q51_ID "Q51CCD"
#define Q51_TIMER 1
#define Q51_TICK_MS 500
#define Q51_LV_ID 101
#define Q51_TV_ID 102
#define Q51_LS_ID 103
#define Q51_TS_ID 104
#define Q51_ITEMS 8
#define Q51_KEY RGB(255, 0, 255)
#define Q51_SORT_PARAM 0x51
#define Q51_TEXT 32
#define Q51_WALK 73
#define Q51_RUNS 12
#define Q51_HOLD_MS 2500
#define Q51_WATCH_MS 3000

#define Q51_LV_STYLE \
    (WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_EDITLABELS)
#define Q51_TV_STYLE                                                                    \
    (WS_CHILD | WS_VISIBLE | WS_BORDER | TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | \
     TVS_SHOWSELALWAYS | TVS_EDITLABELS)

/* Indexes into q51_nodes and q51_tree. */
#define Q51_R1 0
#define Q51_R2 1
#define Q51_R3 2
#define Q51_C11 3
#define Q51_C12 4
#define Q51_C10 5
#define Q51_NODES 11

/* Where a node goes among its siblings. */
#define Q51_LAST 0
#define Q51_FIRST 1
#define Q51_SORTED 2

typedef struct Q51Node
{
    const char *text;
    long param;
    int parent;
    int where;
    int image;
} Q51Node;

/* Each node's parent comes before it. */
static const Q51Node q51_nodes[Q51_NODES] = {
    {"R1", 1, -1, Q51_LAST, 0},
    {"R2", 2, -1, Q51_LAST, 0},
    {"R3", 3, -1, Q51_LAST, 0},
    {"C11", 11, Q51_R1, Q51_LAST, 2},
    {"C12", 12, Q51_R1, Q51_LAST, 2},
    {"C10", 10, Q51_R1, Q51_FIRST, 2},
    {"G111", 111, Q51_C11, Q51_LAST, 4},
    {"G112", 112, Q51_C11, Q51_LAST, 4},
    {"Zeta", 21, Q51_R2, Q51_SORTED, 6},
    {"Alpha", 22, Q51_R2, Q51_SORTED, 6},
    {"Mid", 23, Q51_R2, Q51_SORTED, 6},
};

/* No descenders anywhere: a strip next to a row's edge never meets a glyph. */
static const char *const q51_names[Q51_ITEMS] = {
    "Item A", "Item B", "Item C", "Item D", "Item E", "Item F", "Item G", "Item H",
};
static const char *const q51_sizes[Q51_ITEMS] = {
    "7", "14", "21", "28", "35", "42", "49", "56",
};
static const char *const q51_kinds[Q51_ITEMS] = {
    "Box", "Disc", "Tri", "Diam", "Cross", "Halo", "Bars", "Check",
};

static HINSTANCE q51_instance;
static HWND q51_p;
static HWND q51_lv;
static HWND q51_lh;
static HWND q51_tv;
static HWND q51_ls;
static HWND q51_ts;
static HWND q51_editor;
static WNDPROC q51_lv_base;
static WNDPROC q51_tv_base;
static WNDPROC q51_again_original;
static HIMAGELIST q51_tree_images;
static HTREEITEM q51_tree[Q51_NODES];
static DWORD q51_step;
static int q51_busy;
static const char *q51_pending;
static int q51_custom;
static DWORD q51_custom_count;
static LRESULT q51_lv_accept;
static LRESULT q51_tv_accept;
static DWORD q51_compares;
static LPARAM q51_sort_seen;
static long q51_button_x = -1;
static long q51_icon_x = -1;
static long q51_indent_x = -1;
static DWORD q51_runs;
static int q51_made_lv;
static int q51_made_tv;
static char q51_walk_text[Q51_WALK];
static DWORD q51_walk_length;

/* ---- helpers --------------------------------------------------------------- */

static void q51_answer(const char *name, long result)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    probe_end();
}

/*
 * A control's own procedure, called past the tracing subclass: the subclass
 * would print a pointer argument's address, while what the control tells p as
 * it works is still traced.
 */
static LRESULT q51_call(HWND window, WNDPROC base, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (window == NULL || base == NULL) {
        return 0;
    }
    return CallWindowProcA((FARPROC) base, window, message, wparam, lparam);
}

/* PROBEMS's subclass procedure, for the case q51_subclass() describes. */
static LRESULT CALLBACK q51_again_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    result = CallWindowProcA((FARPROC) q51_again_original, window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/*
 * Windows 95 hands a new window the handle of one destroyed before it, and
 * PROBEMS's table keeps the old window's entry under that handle, so
 * probe_subclass() refuses tv when it gets lv's old handle. The same tracing
 * is put in place here instead; the trace reads the same either way.
 */
static void q51_subclass(HWND window, const char *name)
{
    probe_name_window(window, name);
    if (probe_subclass(window, name)) {
        return;
    }
    q51_again_original = (WNDPROC) GetWindowLongA(window, GWL_WNDPROC);
    SetWindowLongA(window, GWL_WNDPROC, (LONG) q51_again_proc);
}

static void q51_focus(const char *when)
{
    HWND focus = GetFocus();
    HWND capture = GetCapture();

    probe_start("fc");
    probe_str("when", when);
    probe_window("foc", focus);
    probe_window("cap", capture);
    probe_end();
}

/* "<prefix><number>", for an ink box's name. */
static void q51_name(char *out, const char *prefix, long value)
{
    char digits[10];
    DWORD length = 0;
    int count = 0;
    DWORD magnitude = value < 0 ? 0 : (DWORD) value;

    while (prefix[length] != '\0' && length < 4) {
        out[length] = prefix[length];
        length++;
    }
    do {
        digits[count] = (char) ('0' + magnitude % 10);
        magnitude /= 10;
        count++;
    } while (magnitude != 0 && count < 10);
    while (count > 0) {
        count--;
        out[length] = digits[count];
        length++;
    }
    out[length] = '\0';
}

static HIMAGELIST q51_images(const char *name, int size)
{
    HIMAGELIST list = NULL;
    int count = -1;
    int cx = 0;
    int cy = 0;

    if (probe_cc.ImageList_LoadImageA != NULL) {
        list = probe_cc.ImageList_LoadImageA(q51_instance, name, size, 1, Q51_KEY, IMAGE_BITMAP,
                                             LR_DEFAULTCOLOR);
    }
    if (list != NULL && probe_cc.ImageList_GetImageCount != NULL) {
        count = probe_cc.ImageList_GetImageCount(list);
    }
    if (list != NULL && probe_cc.ImageList_GetIconSize != NULL) {
        probe_cc.ImageList_GetIconSize(list, &cx, &cy);
    }
    probe_start("il");
    probe_str("f", name);
    probe_set("h", list);
    probe_s32("n", count);
    probe_point("sz", cx, cy);
    probe_end();
    return list;
}

static void q51_set_list(const char *which, LRESULT old)
{
    probe_start("setil");
    probe_str("f", which);
    probe_set("old", (const void *) old);
    probe_end();
}

/* What is already owed is painted first, counted; then one whole paint is traced. */
static void q51_draw_traced(HWND window)
{
    if (window == NULL) {
        return;
    }
    probe_quiet++;
    UpdateWindow(window);
    probe_quiet--;
    q51_custom = 1;
    InvalidateRect(window, NULL, TRUE);
    UpdateWindow(window);
    q51_custom = 0;
}

/* Ink inside a client rectangle, kept off its edges where a focus rectangle runs. */
static void q51_ink(const char *name, HWND window, const RECT *client, long inset_x,
                    long inset_y, COLORREF background)
{
    RECT rect;
    HDC screen;

    rect.left = client->left + inset_x;
    rect.top = client->top + inset_y;
    rect.right = client->right - inset_x;
    rect.bottom = client->bottom - inset_y;
    if (rect.right <= rect.left || rect.bottom <= rect.top) {
        q51_answer(name, -1);
        return;
    }
    MapWindowPoints(window, NULL, (POINT *) &rect, 2);
    screen = GetDC(NULL);
    probe_px_ink(name, screen, &rect, background);
    ReleaseDC(NULL, screen);
}

/*
 * One label edit. The editor the control makes is named and described, then
 * what is typed into it is real input; nothing is typed unless it has the
 * focus, so no key can land in the control itself.
 */
static void q51_label(HWND control, WNDPROC base, UINT edit, WPARAM wparam, LPARAM lparam,
                      UINT get, DWORD keep, const char *name, const char *typed)
{
    HWND made;
    HWND asked;
    HWND focus;
    RECT rect;
    char text[Q51_TEXT];

    if (control == NULL) {
        return;
    }
    /* The list view makes no editor unless it has the focus itself. */
    SetFocus(control);
    made = (HWND) q51_call(control, base, edit, wparam, lparam);
    asked = (HWND) probe_ask(control, get, 0, 0);
    probe_forget_windows(keep);
    if (asked != NULL) {
        probe_name_window(asked, name);
    }
    q51_editor = asked;
    probe_zero(&rect, sizeof(rect));
    text[0] = '\0';
    if (asked != NULL) {
        GetWindowRect(asked, &rect);
        MapWindowPoints(NULL, control, (POINT *) &rect, 2);
        GetWindowTextA(asked, text, sizeof(text));
    }
    focus = GetFocus();
    probe_start("edit");
    probe_str("f", name);
    probe_set("h", asked);
    probe_u32("same", made == asked);
    probe_rect("rc", &rect);
    probe_end();
    probe_start("etext");
    probe_str("f", name);
    probe_str("t", text);
    probe_window("foc", focus);
    probe_end();
    if (asked == NULL || focus != asked) {
        q51_answer("notyped", 0);
        return;
    }
    if (typed != NULL) {
        probe_in_type(typed);
        probe_in_key(VK_RETURN);
    } else {
        probe_in_key(VK_ESCAPE);
    }
}

/* ---- the list view's helpers ------------------------------------------------- */

static BOOL q51_lv_rect(int item, int code, RECT *rect)
{
    BOOL ok;

    probe_zero(rect, sizeof(*rect));
    rect->left = code;
    ok = (BOOL) probe_ask(q51_lv, LVM_GETITEMRECT, (WPARAM) item, (LPARAM) rect);
    if (!ok) {
        probe_zero(rect, sizeof(*rect));
    }
    return ok;
}

static BOOL q51_lv_sub_rect(int item, int sub, RECT *rect)
{
    BOOL ok;

    probe_zero(rect, sizeof(*rect));
    rect->top = sub;
    rect->left = LVIR_BOUNDS;
    ok = (BOOL) probe_ask(q51_lv, LVM_GETSUBITEMRECT, (WPARAM) item, (LPARAM) rect);
    if (!ok) {
        probe_zero(rect, sizeof(*rect));
    }
    return ok;
}

/* The middle of an item's part, on the screen; FALSE when the item has none. */
static BOOL q51_lv_point(int item, int code, POINT *point)
{
    RECT rect;

    if (!q51_lv_rect(item, code, &rect) || rect.right <= rect.left) {
        return FALSE;
    }
    point->x = (rect.left + rect.right) / 2;
    point->y = (rect.top + rect.bottom) / 2;
    return ClientToScreen(q51_lv, point);
}

/* A click on an item's label, with a modifier held round it when one is given. */
static void q51_lv_click(int item, BYTE modifier)
{
    POINT point;

    if (!q51_lv_point(item, LVIR_LABEL, &point)) {
        q51_answer("noitem", item);
        return;
    }
    if (modifier != 0) {
        probe_in_key_down(modifier);
    }
    probe_in_click(point.x, point.y);
    if (modifier != 0) {
        probe_in_key_up(modifier);
    }
}

static long q51_lv_param(int index)
{
    LVITEMA item;

    probe_zero(&item, sizeof(item));
    item.mask = LVIF_PARAM;
    item.iItem = index;
    item.lParam = -1;
    if (!probe_ask(q51_lv, LVM_GETITEMA, 0, (LPARAM) &item)) {
        return -1;
    }
    return (long) item.lParam;
}

/* The selected indexes by LVNI_SELECTED from -1, the count, and the focused one. */
static void q51_lv_state(const char *when)
{
    char list[25];
    DWORD used = 0;
    int index = -1;
    int guard;
    long count;
    long focus;

    if (q51_lv == NULL) {
        return;
    }
    count = (long) probe_ask(q51_lv, LVM_GETSELECTEDCOUNT, 0, 0);
    focus = (long) probe_ask(q51_lv, LVM_GETNEXTITEM, (WPARAM) -1, LVNI_FOCUSED);
    for (guard = 0; guard < Q51_ITEMS; guard++) {
        index = (int) probe_ask(q51_lv, LVM_GETNEXTITEM, (WPARAM) index, LVNI_SELECTED);
        if (index < 0) {
            break;
        }
        if (used != 0) {
            list[used] = ',';
            used++;
        }
        list[used] = (char) (index < 10 ? '0' + index : '?');
        used++;
    }
    list[used] = '\0';
    probe_start("lsel");
    probe_str("when", when);
    probe_str("sel", used != 0 ? list : "-");
    probe_s32("n", count);
    probe_s32("foc", focus);
    probe_end();
}

static void q51_lv_text(const char *when, int index)
{
    LVITEMA item;
    char text[Q51_TEXT];
    LRESULT length;
    BOOL editor = q51_editor != NULL && IsWindow(q51_editor);

    probe_zero(&item, sizeof(item));
    text[0] = '\0';
    item.iSubItem = 0;
    item.pszText = text;
    item.cchTextMax = sizeof(text);
    length = probe_ask(q51_lv, LVM_GETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
    text[sizeof(text) - 1] = '\0';
    probe_start("ltext");
    probe_str("when", when);
    probe_s32("i", index);
    probe_str("t", text);
    probe_s32("n", (long) length);
    probe_u32("ed", (DWORD) editor);
    probe_end();
}

static void q51_lv_after(const char *when)
{
    q51_lv_text(when, 0);
    q51_focus(when);
}

static void q51_lv_hit(const char *name, long x, long y)
{
    LVHITTESTINFO hit;
    LRESULT answer;

    probe_zero(&hit, sizeof(hit));
    hit.pt.x = x;
    hit.pt.y = y;
    hit.iItem = -99;
    answer = probe_ask(q51_lv, LVM_HITTEST, 0, (LPARAM) &hit);
    probe_start("lhit");
    probe_str("f", name);
    probe_point("pt", x, y);
    probe_hex("fl", hit.flags);
    probe_s32("i", hit.iItem);
    probe_s32("r", (long) answer);
    probe_end();
}

/* The version 1 layout: mask, fmt, cx, pszText, cchTextMax and iSubItem. */
static void q51_column(HWND list, int index, const char *text, int width, int format)
{
    LVCOLUMNA column;
    LRESULT answer;

    probe_zero(&column, sizeof(column));
    column.mask = LVCF_FMT | LVCF_WIDTH | LVCF_TEXT | LVCF_SUBITEM;
    column.fmt = format;
    column.cx = width;
    column.pszText = (LPSTR) text;
    column.iSubItem = index;
    answer = q51_call(list, q51_lv_base, LVM_INSERTCOLUMNA, (WPARAM) index, (LPARAM) &column);
    probe_start("col");
    probe_s32("i", index);
    probe_s32("r", (long) answer);
    probe_end();
}

/* LVITEMA without iIndent, as 4.70 reads it; then the two subitems' texts. */
static void q51_item(int index)
{
    LVITEMA item;
    LRESULT at;
    LRESULT size;
    LRESULT kind;

    probe_zero(&item, sizeof(item));
    item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
    item.iItem = index;
    item.pszText = (LPSTR) q51_names[index];
    item.iImage = index;
    item.lParam = 100 + index;
    at = q51_call(q51_lv, q51_lv_base, LVM_INSERTITEMA, 0, (LPARAM) &item);
    probe_zero(&item, sizeof(item));
    item.iSubItem = 1;
    item.pszText = (LPSTR) q51_sizes[index];
    size = q51_call(q51_lv, q51_lv_base, LVM_SETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
    item.iSubItem = 2;
    item.pszText = (LPSTR) q51_kinds[index];
    kind = q51_call(q51_lv, q51_lv_base, LVM_SETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
    probe_start("item");
    probe_s32("i", index);
    probe_s32("at", (long) at);
    probe_s32("s1", (long) size);
    probe_s32("s2", (long) kind);
    probe_end();
}

static void q51_find(const char *name, UINT flags, const char *text, LPARAM param)
{
    LVFINDINFOA find;
    LRESULT answer;

    probe_zero(&find, sizeof(find));
    find.flags = flags;
    find.psz = text;
    find.lParam = param;
    answer = probe_ask(q51_lv, LVM_FINDITEMA, (WPARAM) -1, (LPARAM) &find);
    probe_start("find");
    probe_str("f", name);
    probe_s32("r", (long) answer);
    probe_end();
}

/* lParam descending; the calls are counted, the order is COMCTL32's to choose. */
static int CALLBACK q51_compare(LPARAM first, LPARAM second, LPARAM sort)
{
    q51_compares++;
    q51_sort_seen = sort;
    return (int) (second - first);
}

static void q51_lv_view(const char *phase, DWORD view)
{
    LONG style;
    RECT bounds;
    RECT label;
    RECT whole;
    POINT origin;
    LRESULT arranged;
    LRESULT viewed;
    LRESULT placed;
    int index;

    probe_phase(phase);
    if (q51_lv == NULL) {
        return;
    }
    style = GetWindowLongA(q51_lv, GWL_STYLE);
    SetWindowLongA(q51_lv, GWL_STYLE, (style & ~LVS_TYPEMASK) | (LONG) view);
    for (index = 0; index < 4; index++) {
        q51_lv_rect(index, LVIR_BOUNDS, &bounds);
        q51_lv_rect(index, LVIR_LABEL, &label);
        probe_start("vrc");
        probe_u32("v", view);
        probe_s32("i", index);
        probe_rect("b", &bounds);
        probe_end();
        probe_start("vrl");
        probe_u32("v", view);
        probe_s32("i", index);
        probe_rect("l", &label);
        probe_end();
    }
    arranged = q51_call(q51_lv, q51_lv_base, LVM_ARRANGE, LVA_DEFAULT, 0);
    probe_zero(&whole, sizeof(whole));
    viewed = probe_ask(q51_lv, LVM_GETVIEWRECT, 0, (LPARAM) &whole);
    origin.x = -1;
    origin.y = -1;
    placed = probe_ask(q51_lv, LVM_GETORIGIN, 0, (LPARAM) &origin);
    probe_start("arr");
    probe_u32("v", view);
    probe_s32("r", (long) arranged);
    probe_s32("vr", (long) viewed);
    probe_rect("view", &whole);
    probe_end();
    probe_start("org");
    probe_u32("v", view);
    probe_s32("r", (long) placed);
    probe_point("pt", origin.x, origin.y);
    probe_end();
}

/* ---- the tree view's helpers ------------------------------------------------- */

static HTREEITEM q51_tv_next(HTREEITEM item, UINT how)
{
    return (HTREEITEM) probe_ask(q51_tv, TVM_GETNEXTITEM, how, (LPARAM) item);
}

static long q51_tv_param(HTREEITEM item)
{
    TVITEMA tvi;

    if (item == NULL) {
        return -1;
    }
    probe_zero(&tvi, sizeof(tvi));
    tvi.mask = TVIF_PARAM | TVIF_HANDLE;
    tvi.hItem = item;
    tvi.lParam = -2;
    if (!probe_ask(q51_tv, TVM_GETITEMA, 0, (LPARAM) &tvi)) {
        return -2;
    }
    return (long) tvi.lParam;
}

static UINT q51_tv_state(HTREEITEM item)
{
    TVITEMA tvi;

    if (item == NULL) {
        return 0;
    }
    probe_zero(&tvi, sizeof(tvi));
    tvi.mask = TVIF_STATE | TVIF_HANDLE;
    tvi.hItem = item;
    tvi.stateMask = 0xFFFF;
    if (!probe_ask(q51_tv, TVM_GETITEMA, 0, (LPARAM) &tvi)) {
        return 0xFFFFFFFF;
    }
    return tvi.state;
}

/* The rectangle comes back zeroed when there is none: it went out holding the item. */
static BOOL q51_tv_rect(HTREEITEM item, BOOL text_only, RECT *rect)
{
    BOOL ok;

    probe_zero(rect, sizeof(*rect));
    if (item == NULL) {
        return FALSE;
    }
    rect->left = (LONG) item;
    ok = (BOOL) probe_ask(q51_tv, TVM_GETITEMRECT, (WPARAM) text_only, (LPARAM) rect);
    if (!ok) {
        probe_zero(rect, sizeof(*rect));
    }
    return ok;
}

static void q51_tv_rects(const char *name, int node)
{
    RECT text;
    RECT whole;

    q51_tv_rect(q51_tree[node], TRUE, &text);
    q51_tv_rect(q51_tree[node], FALSE, &whole);
    probe_start("trc");
    probe_str("f", name);
    probe_rect("t", &text);
    probe_end();
    probe_start("trw");
    probe_str("f", name);
    probe_rect("w", &whole);
    probe_end();
}

static void q51_tv_caret(const char *when)
{
    HTREEITEM caret;
    long param;
    UINT r1;
    UINT c11;

    if (q51_tv == NULL) {
        return;
    }
    caret = q51_tv_next(NULL, TVGN_CARET);
    param = q51_tv_param(caret);
    r1 = q51_tv_state(q51_tree[Q51_R1]);
    c11 = q51_tv_state(q51_tree[Q51_C11]);
    probe_start("caret");
    probe_str("when", when);
    probe_s32("l", param);
    probe_hex("r1", r1);
    probe_hex("c11", c11);
    probe_end();
}

static void q51_tv_text(const char *when, int node)
{
    TVITEMA tvi;
    char text[Q51_TEXT];
    LRESULT ok = 0;

    probe_zero(&tvi, sizeof(tvi));
    text[0] = '\0';
    tvi.mask = TVIF_TEXT | TVIF_HANDLE;
    tvi.hItem = q51_tree[node];
    tvi.pszText = text;
    tvi.cchTextMax = sizeof(text);
    if (q51_tv != NULL && q51_tree[node] != NULL) {
        ok = probe_ask(q51_tv, TVM_GETITEMA, 0, (LPARAM) &tvi);
    }
    text[sizeof(text) - 1] = '\0';
    probe_start("ttext");
    probe_str("when", when);
    probe_s32("l", q51_nodes[node].param);
    probe_str("t", text);
    probe_s32("r", (long) ok);
    probe_end();
}

static void q51_walk_put(char value)
{
    if (q51_walk_length + 1 < sizeof(q51_walk_text)) {
        q51_walk_text[q51_walk_length] = value;
        q51_walk_length++;
    }
}

static void q51_walk_level(HTREEITEM item, int depth)
{
    char number[16];
    int first = 1;
    int guard;
    DWORD index;

    for (guard = 0; item != NULL && guard < Q51_NODES + 2; guard++) {
        HTREEITEM child = q51_tv_next(item, TVGN_CHILD);

        if (!first) {
            q51_walk_put(',');
        }
        first = 0;
        q51_name(number, "", q51_tv_param(item));
        for (index = 0; number[index] != '\0'; index++) {
            q51_walk_put(number[index]);
        }
        if (child != NULL && depth < 4) {
            q51_walk_put('(');
            q51_walk_level(child, depth + 1);
            q51_walk_put(')');
        }
        item = q51_tv_next(item, TVGN_NEXT);
    }
}

/*
 * The whole tree by ROOT, CHILD and NEXT, as lParams, in two 24-character
 * pieces: the eleven nodes take 34 at most, and "cut" says if more came.
 */
static void q51_walk(const char *when)
{
    char fields[2][25];
    DWORD field;
    DWORD at;

    if (q51_tv == NULL) {
        return;
    }
    q51_walk_length = 0;
    q51_walk_level(q51_tv_next(NULL, TVGN_ROOT), 0);
    q51_walk_text[q51_walk_length] = '\0';
    for (field = 0; field < 2; field++) {
        for (at = 0; at < 24 && field * 24 + at < q51_walk_length; at++) {
            fields[field][at] = q51_walk_text[field * 24 + at];
        }
        fields[field][at] = '\0';
    }
    probe_start("walk");
    probe_str("when", when);
    probe_str("w0", fields[0][0] != '\0' ? fields[0] : "-");
    probe_str("w1", fields[1][0] != '\0' ? fields[1] : "-");
    probe_u32("cut", q51_walk_length > 48);
    probe_end();
}

static void q51_insert(HWND tree, int index)
{
    TVINSERTSTRUCTA insert;
    const Q51Node *node = &q51_nodes[index];
    HTREEITEM item;

    probe_zero(&insert, sizeof(insert));
    insert.hParent = node->parent < 0 ? TVI_ROOT : q51_tree[node->parent];
    if (node->where == Q51_FIRST) {
        insert.hInsertAfter = TVI_FIRST;
    } else if (node->where == Q51_SORTED) {
        insert.hInsertAfter = TVI_SORT;
    } else {
        insert.hInsertAfter = TVI_LAST;
    }
    insert.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    insert.item.pszText = (LPSTR) node->text;
    insert.item.iImage = node->image;
    insert.item.iSelectedImage = node->image + 1;
    insert.item.lParam = node->param;
    item = (HTREEITEM) q51_call(tree, q51_tv_base, TVM_INSERTITEMA, 0, (LPARAM) &insert);
    q51_tree[index] = item;
    probe_start("ins");
    probe_s32("l", node->param);
    probe_set("r", item);
    probe_end();
}

static UINT q51_tv_hit_flags(long x, long y, HTREEITEM *item)
{
    TVHITTESTINFO hit;

    probe_zero(&hit, sizeof(hit));
    hit.pt.x = x;
    hit.pt.y = y;
    *item = (HTREEITEM) probe_ask(q51_tv, TVM_HITTEST, 0, (LPARAM) &hit);
    return hit.flags;
}

static void q51_tv_hit(const char *name, long x, long y)
{
    HTREEITEM item;
    UINT flags = q51_tv_hit_flags(x, y, &item);
    long param = q51_tv_param(item);

    probe_start("thit");
    probe_str("f", name);
    probe_point("pt", x, y);
    probe_hex("fl", flags);
    probe_s32("l", param);
    probe_end();
}

/* One run of R1's row; the first button, icon and indent runs give the points to hit. */
static void q51_tv_run(long y, long from, long to, UINT flags)
{
    long middle = (from + to) / 2;

    if ((flags & TVHT_ONITEMBUTTON) != 0 && q51_button_x < 0) {
        q51_button_x = middle;
    }
    if ((flags & TVHT_ONITEMICON) != 0 && q51_icon_x < 0) {
        q51_icon_x = middle;
    }
    if ((flags & TVHT_ONITEMINDENT) != 0 && q51_indent_x < 0) {
        q51_indent_x = middle;
    }
    if (q51_runs >= Q51_RUNS) {
        return;
    }
    q51_runs++;
    probe_start("trun");
    probe_s32("y", y);
    probe_s32("x0", from);
    probe_s32("x1", to);
    probe_hex("fl", flags);
    probe_end();
}

static void q51_tv_click(int node, int twice)
{
    RECT text;
    POINT point;

    if (!q51_tv_rect(q51_tree[node], TRUE, &text)) {
        q51_answer("noitem", q51_nodes[node].param);
        return;
    }
    point.x = (text.left + text.right) / 2;
    point.y = (text.top + text.bottom) / 2;
    ClientToScreen(q51_tv, &point);
    if (twice) {
        probe_in_dblclick(point.x, point.y);
    } else {
        probe_in_click(point.x, point.y);
    }
}

static void q51_expand(const char *name, int node, UINT how)
{
    LRESULT answer = q51_call(q51_tv, q51_tv_base, TVM_EXPAND, how, (LPARAM) q51_tree[node]);
    UINT state = q51_tv_state(q51_tree[node]);

    probe_start("exp");
    probe_str("f", name);
    probe_u32("how", how);
    probe_s32("r", (long) answer);
    probe_hex("st", state);
    probe_end();
}

static void q51_tv_ink(HTREEITEM item, int selected)
{
    char name[16];
    RECT text;

    q51_name(name, "ti", q51_tv_param(item));
    if (!q51_tv_rect(item, TRUE, &text)) {
        q51_answer(name, -1);
        return;
    }
    q51_ink(name, q51_tv, &text, 1, 1,
            GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
}

/* ---- steps: bind and the list view ------------------------------------------- */

static int q51_lv_make(void)
{
    HIMAGELIST small;
    HIMAGELIST large;
    int index;

    probe_forget_windows(1);
    probe_phase("lv_make");
    /* lv asks p WM_NOTIFYFORMAT with its own handle before CreateWindowExA returns. */
    q51_pending = "lv";
    q51_lv = CreateWindowExA(0, WC_LISTVIEWA, NULL, Q51_LV_STYLE, 10, 10, 400, 200, q51_p,
                             (HMENU) Q51_LV_ID, q51_instance, NULL);
    q51_pending = NULL;
    q51_answer("lv", q51_lv != NULL);
    if (q51_lv == NULL) {
        return 1;
    }
    q51_made_lv = 1;
    q51_lv_base = (WNDPROC) GetWindowLongA(q51_lv, GWL_WNDPROC);
    q51_subclass(q51_lv, "lv");
    small = q51_images("Q51S", 16);
    large = q51_images("Q51L", 32);
    q51_set_list("small", q51_call(q51_lv, q51_lv_base, LVM_SETIMAGELIST, LVSIL_SMALL,
                                   (LPARAM) small));
    q51_set_list("normal", q51_call(q51_lv, q51_lv_base, LVM_SETIMAGELIST, LVSIL_NORMAL,
                                    (LPARAM) large));
    q51_column(q51_lv, 0, "Name", 100, LVCFMT_LEFT);
    q51_column(q51_lv, 1, "Size", 60, LVCFMT_RIGHT);
    q51_column(q51_lv, 2, "Kind", 80, LVCFMT_CENTER);
    for (index = 0; index < Q51_ITEMS; index++) {
        q51_item(index);
    }
    return 1;
}

static int q51_lv_read(void)
{
    RECT bounds;
    RECT icon;
    RECT label;
    RECT sub;
    RECT last;
    LRESULT count;
    LRESULT top;
    LRESULT page;
    LRESULT width;
    LRESULT columns;
    long widths[3];
    DWORD got;
    int index;

    probe_phase("lv_read");
    if (q51_lv == NULL) {
        return 1;
    }
    count = probe_ask(q51_lv, LVM_GETITEMCOUNT, 0, 0);
    top = probe_ask(q51_lv, LVM_GETTOPINDEX, 0, 0);
    page = probe_ask(q51_lv, LVM_GETCOUNTPERPAGE, 0, 0);
    width = probe_ask(q51_lv, LVM_GETSTRINGWIDTHA, 0, (LPARAM) "Item A");
    q51_lh = (HWND) probe_ask(q51_lv, LVM_GETHEADER, 0, 0);
    if (q51_lh != NULL) {
        probe_name_window(q51_lh, "lh");
    }
    columns = q51_lh != NULL ? probe_ask(q51_lh, HDM_GETITEMCOUNT, 0, 0) : -1;
    for (index = 0; index < 3; index++) {
        widths[index] = (long) probe_ask(q51_lv, LVM_GETCOLUMNWIDTH, (WPARAM) index, 0);
    }
    probe_start("lvinfo");
    probe_s32("n", (long) count);
    probe_s32("top", (long) top);
    probe_s32("page", (long) page);
    probe_s32("sw", (long) width);
    probe_set("hdr", q51_lh);
    probe_s32("hn", (long) columns);
    probe_end();
    probe_start("colw");
    probe_s32("w0", widths[0]);
    probe_s32("w1", widths[1]);
    probe_s32("w2", widths[2]);
    probe_end();
    for (index = 0; index < 3; index++) {
        got = q51_lv_rect(index, LVIR_BOUNDS, &bounds) ? 1 : 0;
        got |= q51_lv_rect(index, LVIR_ICON, &icon) ? 2 : 0;
        got |= q51_lv_rect(index, LVIR_LABEL, &label) ? 4 : 0;
        probe_start("irb");
        probe_s32("i", index);
        probe_u32("ok", got);
        probe_rect("b", &bounds);
        probe_end();
        probe_start("iri");
        probe_s32("i", index);
        probe_rect("c", &icon);
        probe_end();
        probe_start("irl");
        probe_s32("i", index);
        probe_rect("l", &label);
        probe_end();
    }
    for (index = 1; index <= 2; index++) {
        got = q51_lv_sub_rect(1, index, &sub) ? 1 : 0;
        probe_start("src");
        probe_s32("i", 1);
        probe_s32("s", index);
        probe_u32("ok", got);
        probe_rect("rc", &sub);
        probe_end();
    }
    for (index = 0; index < 3; index++) {
        RECT item;
        LRESULT ok = 0;

        probe_zero(&item, sizeof(item));
        if (q51_lh != NULL) {
            ok = probe_ask(q51_lh, HDM_GETITEMRECT, (WPARAM) index, (LPARAM) &item);
        }
        probe_start("hrc");
        probe_s32("i", index);
        probe_s32("ok", (long) ok);
        probe_rect("rc", &item);
        probe_end();
    }
    /* Item 0's label, its icon and its Size cell, and the space under the last item. */
    q51_lv_rect(0, LVIR_LABEL, &label);
    q51_lv_rect(0, LVIR_ICON, &icon);
    q51_lv_sub_rect(0, 1, &sub);
    q51_lv_rect(Q51_ITEMS - 1, LVIR_BOUNDS, &last);
    q51_lv_hit("label", (label.left + label.right) / 2, (label.top + label.bottom) / 2);
    q51_lv_hit("icon", (icon.left + icon.right) / 2, (icon.top + icon.bottom) / 2);
    q51_lv_hit("sub", (sub.left + sub.right) / 2, (sub.top + sub.bottom) / 2);
    q51_lv_hit("empty", 20, last.bottom + 10);
    return 1;
}

static int q51_lv_click2(void)
{
    probe_in_park();
    probe_phase("lv_click2");
    q51_lv_click(2, 0);
    return 1;
}

static int q51_lv_ctrl4(void)
{
    q51_lv_state("click2");
    probe_phase("lv_ctrl4");
    q51_lv_click(4, VK_CONTROL);
    return 1;
}

static int q51_lv_shift6(void)
{
    q51_lv_state("ctrl4");
    probe_phase("lv_shift6");
    q51_lv_click(6, VK_SHIFT);
    return 1;
}

static int q51_lv_down(void)
{
    q51_lv_state("shift6");
    q51_focus("shift6");
    probe_in_park();
    probe_phase("lv_down");
    if (q51_lv != NULL) {
        SetFocus(q51_lv);
    }
    probe_in_key(VK_DOWN);
    return 1;
}

static int q51_lv_end(void)
{
    q51_lv_state("down");
    probe_phase("lv_end");
    probe_in_key(VK_END);
    return 1;
}

static int q51_lv_home(void)
{
    q51_lv_state("end");
    probe_phase("lv_home");
    probe_in_key(VK_HOME);
    return 1;
}

static int q51_lv_space(void)
{
    q51_lv_state("home");
    probe_phase("lv_space");
    probe_in_key(VK_SPACE);
    return 1;
}

/* The middle of the Size column's header item, well clear of both dividers. */
static int q51_lv_col(void)
{
    RECT rect;
    POINT point;

    q51_lv_state("space");
    probe_phase("lv_col");
    probe_zero(&rect, sizeof(rect));
    if (q51_lh == NULL || !probe_ask(q51_lh, HDM_GETITEMRECT, 1, (LPARAM) &rect)) {
        q51_answer("nohdr", 0);
        return 1;
    }
    point.x = (rect.left + rect.right) / 2;
    point.y = (rect.top + rect.bottom) / 2;
    ClientToScreen(q51_lh, &point);
    probe_in_click(point.x, point.y);
    return 1;
}

static int q51_lv_sort(void)
{
    char order[Q51_ITEMS + 1];
    LRESULT answer;
    long param;
    int index;

    q51_focus("col");
    probe_in_park();
    probe_phase("lv_sort");
    if (q51_lv == NULL) {
        return 1;
    }
    q51_compares = 0;
    q51_sort_seen = 0;
    answer = q51_call(q51_lv, q51_lv_base, LVM_SORTITEMS, Q51_SORT_PARAM, (LPARAM) q51_compare);
    for (index = 0; index < Q51_ITEMS; index++) {
        param = q51_lv_param(index);
        order[index] = (char) (param >= 100 && param < 100 + Q51_ITEMS ? '0' + (param - 100) : '?');
    }
    order[Q51_ITEMS] = '\0';
    probe_start("sort");
    probe_s32("r", (long) answer);
    probe_u32("calls", q51_compares);
    probe_hex("lp", (DWORD) q51_sort_seen);
    probe_str("ord", order);
    probe_end();
    probe_phase("lv_find");
    q51_find("str", LVFI_STRING, "Item C", 0);
    q51_find("part", LVFI_PARTIAL | LVFI_STRING, "Item", 0);
    q51_find("part1", LVFI_PARTIAL, "Item", 0);
    q51_find("param", LVFI_PARAM, NULL, 105);
    return 1;
}

static int q51_lv_edit1(void)
{
    probe_phase("lv_edit1");
    q51_lv_accept = TRUE;
    q51_label(q51_lv, q51_lv_base, LVM_EDITLABELA, 0, 0, LVM_GETEDITCONTROL, 3, "le", "abc");
    return 1;
}

static int q51_lv_edit2(void)
{
    q51_lv_after("edit1");
    probe_phase("lv_edit2");
    q51_lv_accept = TRUE;
    q51_label(q51_lv, q51_lv_base, LVM_EDITLABELA, 0, 0, LVM_GETEDITCONTROL, 3, "le", NULL);
    return 1;
}

static int q51_lv_edit3(void)
{
    q51_lv_after("edit2");
    probe_phase("lv_edit3");
    q51_lv_accept = FALSE;
    q51_label(q51_lv, q51_lv_base, LVM_EDITLABELA, 0, 0, LVM_GETEDITCONTROL, 3, "le", "zz");
    return 1;
}

/*
 * The moves are queued behind the press, so COMCTL32's drag-detect loop finds
 * the first one already there and the drag begins without waiting for a tick.
 */
static int q51_lv_drag(void)
{
    POINT point;

    q51_lv_after("edit3");
    probe_phase("lv_drag");
    if (q51_lv == NULL || !q51_lv_point(3, LVIR_LABEL, &point)) {
        q51_answer("noitem", 3);
        return 1;
    }
    probe_in_watch(Q51_WATCH_MS);
    if (probe_in_press(point.x, point.y, Q51_HOLD_MS)) {
        probe_in_move(point.x + 5, point.y);
        probe_in_move(point.x + 10, point.y);
    }
    return 1;
}

static int q51_lv_drop(void)
{
    probe_phase("lv_drop");
    probe_in_release();
    probe_in_watch_off();
    return 1;
}

static int q51_lv_dbl(void)
{
    POINT point;

    q51_lv_state("drop");
    q51_focus("drop");
    probe_phase("lv_dbl");
    if (q51_lv != NULL && q51_lv_point(5, LVIR_LABEL, &point)) {
        probe_in_dblclick(point.x, point.y);
    } else {
        q51_answer("noitem", 5);
    }
    return 1;
}

static int q51_lv_ex(void)
{
    LVITEMA state;
    LRESULT old;
    LRESULT now;

    q51_lv_state("dbl");
    probe_in_park();
    probe_phase("lv_ex");
    if (q51_lv == NULL) {
        return 1;
    }
    old = q51_call(q51_lv, q51_lv_base, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
                   LVS_EX_GRIDLINES | LVS_EX_FULLROWSELECT);
    now = probe_ask(q51_lv, LVM_GETEXTENDEDLISTVIEWSTYLE, 0, 0);
    probe_start("exst");
    probe_hex("r", (DWORD) old);
    probe_hex("get", (DWORD) now);
    probe_end();
    /* A known picture for the strips: item 1 alone selected and focused, lv focused. */
    probe_zero(&state, sizeof(state));
    state.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
    probe_ask(q51_lv, LVM_SETITEMSTATE, (WPARAM) -1, (LPARAM) &state);
    state.state = LVIS_SELECTED | LVIS_FOCUSED;
    probe_ask(q51_lv, LVM_SETITEMSTATE, 1, (LPARAM) &state);
    probe_quiet++;
    SetFocus(q51_lv);
    probe_quiet--;
    return 1;
}

/*
 * Item 1's top edge with the row above, and its bottom edge with item 2's
 * first rows: the bar's ends, the grid lines and the focus rectangle, and no
 * glyph. The texts are ink.
 */
static int q51_lv_strip(void)
{
    RECT one;
    RECT client;
    RECT cell;
    long width;

    probe_phase("lv_strip");
    probe_in_park();
    if (q51_lv == NULL) {
        return 1;
    }
    probe_quiet++;
    UpdateWindow(q51_lv);
    probe_quiet--;
    q51_focus("strip");
    GetClientRect(q51_lv, &client);
    if (!q51_lv_rect(1, LVIR_BOUNDS, &one)) {
        q51_answer("nostrip", 1);
        return 1;
    }
    width = one.right + 16;
    if (width > client.right) {
        width = client.right;
    }
    if (width > 0) {
        probe_px_client("lv_bar", q51_lv, 0, one.top - 1, width, 3);
        probe_px_client("lv_grid", q51_lv, 0, one.bottom - 2, width, 4);
    }
    if (q51_lv_rect(1, LVIR_LABEL, &cell)) {
        q51_ink("lv_ink1", q51_lv, &cell, 1, 2, GetSysColor(COLOR_HIGHLIGHT));
    }
    if (q51_lv_sub_rect(1, 1, &cell)) {
        q51_ink("lv_ink1s", q51_lv, &cell, 1, 2, GetSysColor(COLOR_HIGHLIGHT));
    }
    if (q51_lv_sub_rect(1, 2, &cell)) {
        q51_ink("lv_ink1k", q51_lv, &cell, 1, 2, GetSysColor(COLOR_HIGHLIGHT));
    }
    if (q51_lv_rect(2, LVIR_LABEL, &cell)) {
        q51_ink("lv_ink2", q51_lv, &cell, 1, 2, GetSysColor(COLOR_WINDOW));
    }
    return 1;
}

static int q51_lv_cdraw(void)
{
    probe_phase("lv_cdraw");
    q51_draw_traced(q51_lv);
    return 1;
}

static int q51_lv_icon(void)
{
    q51_lv_view("lv_icon", LVS_ICON);
    return 1;
}

static int q51_lv_small(void)
{
    q51_lv_view("lv_small", LVS_SMALLICON);
    return 1;
}

static int q51_lv_list(void)
{
    q51_lv_view("lv_list", LVS_LIST);
    return 1;
}

static int q51_lv_super(void)
{
    LVITEMA item;
    LRESULT first;
    LRESULT second;
    int made;

    probe_phase("lv_kill");
    if (q51_lv != NULL) {
        DestroyWindow(q51_lv);
        q51_lv = NULL;
    }
    probe_forget_windows(1);
    probe_phase("lv_super");
    made = probe_cc_superclass(WC_LISTVIEWA, "W95T_LV", "ls");
    q51_answer("superlv", made);
    q51_ls = CreateWindowExA(0, "W95T_LV", NULL, WS_CHILD | WS_BORDER | LVS_REPORT, 10, 10, 300,
                             120, q51_p, (HMENU) Q51_LS_ID, q51_instance, NULL);
    q51_answer("ls", q51_ls != NULL);
    if (q51_ls == NULL || q51_lv_base == NULL) {
        return 1;
    }
    /* The first column makes the header, which asks ls about its own handle. */
    probe_quiet++;
    q51_column(q51_ls, 0, "Only", 120, LVCFMT_LEFT);
    probe_quiet--;
    probe_zero(&item, sizeof(item));
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.pszText = "One";
    item.lParam = 201;
    first = q51_call(q51_ls, q51_lv_base, LVM_INSERTITEMA, 0, (LPARAM) &item);
    item.iItem = 1;
    item.pszText = "Two";
    item.lParam = 202;
    second = q51_call(q51_ls, q51_lv_base, LVM_INSERTITEMA, 0, (LPARAM) &item);
    probe_start("lsitems");
    probe_s32("i0", (long) first);
    probe_s32("i1", (long) second);
    probe_end();
    probe_phase("ls_show");
    ShowWindow(q51_ls, SW_SHOW);
    return 1;
}

static int q51_ls_kill(void)
{
    probe_phase("ls_kill");
    if (q51_ls != NULL) {
        DestroyWindow(q51_ls);
        q51_ls = NULL;
    }
    probe_start("cdn");
    probe_str("f", "listview");
    probe_u32("n", q51_custom_count);
    probe_end();
    q51_custom_count = 0;
    return 1;
}

/* ---- steps: the tree view ---------------------------------------------------- */

static int q51_tv_make(void)
{
    int index;

    probe_forget_windows(1);
    probe_phase("tv_make");
    q51_pending = "tv";
    q51_tv = CreateWindowExA(0, WC_TREEVIEWA, NULL, Q51_TV_STYLE, 10, 10, 400, 260, q51_p,
                             (HMENU) Q51_TV_ID, q51_instance, NULL);
    q51_pending = NULL;
    q51_answer("tv", q51_tv != NULL);
    if (q51_tv == NULL) {
        return 1;
    }
    q51_made_tv = 1;
    q51_tv_base = (WNDPROC) GetWindowLongA(q51_tv, GWL_WNDPROC);
    q51_subclass(q51_tv, "tv");
    /* A list of its own: lv destroyed the first ones, the tree never destroys its own. */
    q51_tree_images = q51_images("Q51S", 16);
    q51_set_list("tree", q51_call(q51_tv, q51_tv_base, TVM_SETIMAGELIST, TVSIL_NORMAL,
                                  (LPARAM) q51_tree_images));
    for (index = 0; index < Q51_NODES; index++) {
        q51_insert(q51_tv, index);
    }
    q51_walk("make");
    return 1;
}

static int q51_tv_read(void)
{
    RECT row;
    RECT text;
    RECT last;
    HTREEITEM item = NULL;
    HTREEITEM visible;
    LRESULT count;
    LRESULT indent;
    LRESULT shown;
    UINT flags;
    UINT previous = 0;
    long y;
    long x;
    long end;
    long start = 0;
    int guard;

    probe_phase("tv_read");
    if (q51_tv == NULL) {
        return 1;
    }
    count = probe_ask(q51_tv, TVM_GETCOUNT, 0, 0);
    indent = probe_ask(q51_tv, TVM_GETINDENT, 0, 0);
    shown = probe_ask(q51_tv, TVM_GETVISIBLECOUNT, 0, 0);
    probe_start("tvinfo");
    probe_s32("n", (long) count);
    probe_s32("ind", (long) indent);
    probe_s32("vis", (long) shown);
    probe_end();
    q51_tv_rects("r1", Q51_R1);
    if (!q51_tv_rect(q51_tree[Q51_R1], FALSE, &row) ||
        !q51_tv_rect(q51_tree[Q51_R1], TRUE, &text)) {
        q51_answer("noscan", 0);
        return 1;
    }
    y = (row.top + row.bottom) / 2;
    end = text.right + 24;
    if (end > row.right) {
        end = row.right;
    }
    for (x = 0; x < end; x++) {
        flags = q51_tv_hit_flags(x, y, &visible);
        if (x != 0 && flags != previous) {
            q51_tv_run(y, start, x, previous);
            start = x;
        }
        previous = flags;
    }
    q51_tv_run(y, start, end, previous);
    q51_tv_hit("button", q51_button_x >= 0 ? q51_button_x : 0, y);
    q51_tv_hit("icon", q51_icon_x >= 0 ? q51_icon_x : text.left - 8, y);
    q51_tv_hit("label", (text.left + text.right) / 2, y);
    q51_tv_hit("right", text.right + 10, y);
    q51_tv_hit("indent", q51_indent_x >= 0 ? q51_indent_x : 0, y);
    visible = q51_tv_next(NULL, TVGN_FIRSTVISIBLE);
    for (guard = 0; visible != NULL && guard < 16; guard++) {
        item = visible;
        visible = q51_tv_next(visible, TVGN_NEXTVISIBLE);
    }
    if (q51_tv_rect(item, FALSE, &last)) {
        q51_tv_hit("below", text.left + 4, last.bottom + 8);
    }
    return 1;
}

static int q51_tv_expand(void)
{
    probe_phase("tv_expand");
    if (q51_tv == NULL) {
        return 1;
    }
    q51_expand("r1", Q51_R1, TVE_EXPAND);
    q51_tv_rects("c11", Q51_C11);
    probe_phase("tv_collap");
    q51_expand("r1", Q51_R1, TVE_COLLAPSE);
    return 1;
}

static int q51_tv_button(void)
{
    RECT row;
    POINT point;

    probe_in_park();
    probe_phase("tv_button");
    if (q51_button_x < 0 || !q51_tv_rect(q51_tree[Q51_R1], FALSE, &row)) {
        q51_answer("nobutton", 0);
        return 1;
    }
    point.x = q51_button_x;
    point.y = (row.top + row.bottom) / 2;
    ClientToScreen(q51_tv, &point);
    probe_in_click(point.x, point.y);
    return 1;
}

static int q51_tv_sel(void)
{
    q51_tv_caret("button");
    q51_focus("tbutton");
    probe_in_park();
    probe_phase("tv_sel");
    q51_tv_click(Q51_C11, 0);
    return 1;
}

static int q51_tv_dbl(void)
{
    q51_tv_caret("sel");
    probe_in_park();
    probe_phase("tv_dbl");
    q51_tv_click(Q51_C11, 1);
    return 1;
}

/* The keys start from C10 with C11 closed, set quietly, so each key does what it names. */
static int q51_tv_down(void)
{
    q51_tv_caret("dbl");
    q51_focus("tdbl");
    probe_in_park();
    if (q51_tv == NULL) {
        return 1;
    }
    probe_ask(q51_tv, TVM_EXPAND, TVE_COLLAPSE, (LPARAM) q51_tree[Q51_C11]);
    probe_ask(q51_tv, TVM_SELECTITEM, TVGN_CARET, (LPARAM) q51_tree[Q51_C10]);
    probe_quiet++;
    SetFocus(q51_tv);
    probe_quiet--;
    q51_tv_caret("setup");
    probe_phase("tv_down");
    probe_in_key(VK_DOWN);
    return 1;
}

static int q51_tv_key(const char *when, const char *phase, BYTE key)
{
    q51_tv_caret(when);
    probe_phase(phase);
    probe_in_key(key);
    return 1;
}

static int q51_tv_right(void)
{
    return q51_tv_key("down", "tv_right", VK_RIGHT);
}

static int q51_tv_left(void)
{
    return q51_tv_key("right", "tv_left", VK_LEFT);
}

static int q51_tv_left2(void)
{
    return q51_tv_key("left", "tv_left2", VK_LEFT);
}

static int q51_tv_star(void)
{
    return q51_tv_key("left2", "tv_star", VK_MULTIPLY);
}

static int q51_tv_home(void)
{
    return q51_tv_key("star", "tv_home", VK_HOME);
}

static int q51_tv_end(void)
{
    return q51_tv_key("home", "tv_end", VK_END);
}

/* A tick with no key, so the '*' the keypad typed has left the incremental search. */
static int q51_tv_wait(void)
{
    q51_tv_caret("end");
    return 1;
}

static int q51_tv_g(void)
{
    return q51_tv_key("wait", "tv_g", 'G');
}

static int q51_tv_edit1(void)
{
    q51_tv_caret("g");
    probe_phase("tv_edit1");
    q51_tv_accept = TRUE;
    q51_label(q51_tv, q51_tv_base, TVM_EDITLABELA, 0, (LPARAM) q51_tree[Q51_C12],
              TVM_GETEDITCONTROL, 2, "te", "x");
    return 1;
}

static int q51_tv_edit2(void)
{
    q51_tv_text("edit1", Q51_C12);
    q51_focus("tedit1");
    probe_phase("tv_edit2");
    q51_tv_accept = TRUE;
    q51_label(q51_tv, q51_tv_base, TVM_EDITLABELA, 0, (LPARAM) q51_tree[Q51_C12],
              TVM_GETEDITCONTROL, 2, "te", NULL);
    return 1;
}

static int q51_tv_drag(void)
{
    RECT text;
    POINT point;

    q51_tv_text("edit2", Q51_C12);
    q51_focus("tedit2");
    q51_tv_caret("edit2");
    probe_phase("tv_drag");
    if (!q51_tv_rect(q51_tree[Q51_R3], TRUE, &text)) {
        q51_answer("noitem", 3);
        return 1;
    }
    point.x = (text.left + text.right) / 2;
    point.y = (text.top + text.bottom) / 2;
    ClientToScreen(q51_tv, &point);
    probe_in_watch(Q51_WATCH_MS);
    if (probe_in_press(point.x, point.y, Q51_HOLD_MS)) {
        probe_in_move(point.x + 6, point.y);
        probe_in_move(point.x + 12, point.y);
    }
    return 1;
}

static int q51_tv_drop(void)
{
    probe_phase("tv_drop");
    probe_in_release();
    probe_in_watch_off();
    return 1;
}

/* R1's children are in order already, so C10 is renamed to give the sort a move. */
static int q51_tv_sort(void)
{
    TVITEMA rename;
    LRESULT answer;

    q51_tv_caret("drop");
    q51_focus("tdrop");
    probe_in_park();
    probe_phase("tv_sort");
    if (q51_tv == NULL) {
        return 1;
    }
    answer = q51_call(q51_tv, q51_tv_base, TVM_SORTCHILDREN, FALSE, (LPARAM) q51_tree[Q51_R1]);
    q51_answer("sort1", (long) answer);
    q51_walk("sort1");
    probe_zero(&rename, sizeof(rename));
    rename.mask = TVIF_TEXT | TVIF_HANDLE;
    rename.hItem = q51_tree[Q51_C10];
    rename.pszText = "zz";
    answer = q51_call(q51_tv, q51_tv_base, TVM_SETITEMA, 0, (LPARAM) &rename);
    q51_answer("rename", (long) answer);
    answer = q51_call(q51_tv, q51_tv_base, TVM_SORTCHILDREN, FALSE, (LPARAM) q51_tree[Q51_R1]);
    q51_answer("sort2", (long) answer);
    q51_walk("sort2");
    probe_phase("tv_delete");
    answer = q51_call(q51_tv, q51_tv_base, TVM_DELETEITEM, 0, (LPARAM) q51_tree[Q51_R2]);
    q51_answer("delete", (long) answer);
    q51_answer("count", (long) probe_ask(q51_tv, TVM_GETCOUNT, 0, 0));
    q51_walk("delete");
    return 1;
}

static int q51_tv_prep(void)
{
    probe_phase("tv_prep");
    probe_in_park();
    if (q51_tv == NULL) {
        return 1;
    }
    probe_ask(q51_tv, TVM_SELECTITEM, TVGN_CARET, (LPARAM) q51_tree[Q51_C11]);
    probe_quiet++;
    SetFocus(q51_tv);
    probe_quiet--;
    return 1;
}

/*
 * The left edge, where the dotted lines and the button boxes are; the
 * selection bar's top and bottom rows on C11; every shown label as ink.
 */
static int q51_tv_strip(void)
{
    RECT text;
    HTREEITEM item;
    HTREEITEM caret;
    int guard;

    probe_phase("tv_strip");
    probe_in_park();
    if (q51_tv == NULL) {
        return 1;
    }
    probe_quiet++;
    UpdateWindow(q51_tv);
    probe_quiet--;
    q51_tv_caret("strip");
    q51_focus("tstrip");
    probe_px_client("tv_lines", q51_tv, 0, 0, 24, 48);
    if (q51_tv_rect(q51_tree[Q51_C11], TRUE, &text)) {
        probe_px_client("tv_bar_t", q51_tv, text.left - 2, text.top, text.right - text.left + 4,
                        2);
        probe_px_client("tv_bar_b", q51_tv, text.left - 2, text.bottom - 2,
                        text.right - text.left + 4, 2);
    }
    caret = q51_tv_next(NULL, TVGN_CARET);
    item = q51_tv_next(NULL, TVGN_FIRSTVISIBLE);
    for (guard = 0; item != NULL && guard < 12; guard++) {
        q51_tv_ink(item, item == caret);
        item = q51_tv_next(item, TVGN_NEXTVISIBLE);
    }
    return 1;
}

static int q51_tv_cdraw(void)
{
    probe_phase("tv_cdraw");
    q51_draw_traced(q51_tv);
    return 1;
}

static int q51_tv_super(void)
{
    int index;
    int made;

    probe_phase("tv_kill");
    if (q51_tv != NULL) {
        DestroyWindow(q51_tv);
        q51_tv = NULL;
    }
    if (q51_tree_images != NULL && probe_cc.ImageList_Destroy != NULL) {
        q51_answer("ildestroy", probe_cc.ImageList_Destroy(q51_tree_images));
        q51_tree_images = NULL;
    }
    for (index = 0; index < Q51_NODES; index++) {
        q51_tree[index] = NULL;
    }
    probe_forget_windows(1);
    probe_phase("tv_super");
    made = probe_cc_superclass(WC_TREEVIEWA, "W95T_TV", "ts");
    q51_answer("supertv", made);
    /* No tooltip: it would ask ts twice about its own handle. */
    q51_ts = CreateWindowExA(0, "W95T_TV", NULL, Q51_TV_STYLE | TVS_NOTOOLTIPS, 10, 10, 200, 120,
                             q51_p, (HMENU) Q51_TS_ID, q51_instance, NULL);
    q51_answer("ts", q51_ts != NULL);
    if (q51_ts == NULL || q51_tv_base == NULL) {
        return 1;
    }
    q51_insert(q51_ts, Q51_R1);
    q51_insert(q51_ts, Q51_R2);
    return 1;
}

static int q51_ts_kill(void)
{
    probe_phase("ts_kill");
    if (q51_ts != NULL) {
        DestroyWindow(q51_ts);
        q51_ts = NULL;
    }
    probe_start("cdn");
    probe_str("f", "treeview");
    probe_u32("n", q51_custom_count);
    probe_end();
    q51_custom_count = 0;
    return 1;
}

static int q51_end(void)
{
    probe_forget_windows(1);
    probe_phase("end_p");
    probe_in_park();
    KillTimer(q51_p, Q51_TIMER);
    probe_env("end");
    DestroyWindow(q51_p);
    return 1;
}

typedef int (*Q51Step)(void);

static const Q51Step q51_steps[] = {
    q51_lv_make,   q51_lv_read,   q51_lv_click2, q51_lv_ctrl4,  q51_lv_shift6, q51_lv_down,
    q51_lv_end,    q51_lv_home,   q51_lv_space,  q51_lv_col,    q51_lv_sort,   q51_lv_edit1,
    q51_lv_edit2,  q51_lv_edit3,  q51_lv_drag,   q51_lv_drop,   q51_lv_dbl,    q51_lv_ex,
    q51_lv_strip,  q51_lv_cdraw,  q51_lv_icon,   q51_lv_small,  q51_lv_list,   q51_lv_super,
    q51_ls_kill,   q51_tv_make,   q51_tv_read,   q51_tv_expand, q51_tv_button, q51_tv_sel,
    q51_tv_dbl,    q51_tv_down,   q51_tv_right,  q51_tv_left,   q51_tv_left2,  q51_tv_star,
    q51_tv_home,   q51_tv_end,    q51_tv_wait,   q51_tv_g,      q51_tv_edit1,  q51_tv_edit2,
    q51_tv_drag,   q51_tv_drop,   q51_tv_sort,   q51_tv_prep,   q51_tv_strip,  q51_tv_cdraw,
    q51_tv_super,  q51_ts_kill,   q51_end,
};

/*
 * A step never runs inside another: COMCTL32's drag-detect loop dispatches
 * this timer too, and only the next tick may move on.
 */
static void q51_tick(void)
{
    if (q51_busy || q51_step >= sizeof(q51_steps) / sizeof(q51_steps[0])) {
        return;
    }
    q51_busy = 1;
    if (q51_steps[q51_step]()) {
        q51_step++;
    }
    q51_busy = 0;
}

/* ---- procedure and program ------------------------------------------------- */

/* The notifications p answers itself; FALSE leaves the rest to DefWindowProcA. */
static BOOL q51_notify(const NMHDR *header, LRESULT *result)
{
    if (header->code == NM_CUSTOMDRAW) {
        const NMCUSTOMDRAW *draw = (const NMCUSTOMDRAW *) header;

        *result = CDRF_DODEFAULT;
        if (q51_custom && draw->dwDrawStage == CDDS_PREPAINT) {
            *result = CDRF_NOTIFYITEMDRAW;
        }
        return TRUE;
    }
    if (header->code == LVN_ENDLABELEDITA) {
        *result = q51_lv_accept;
        return TRUE;
    }
    if (header->code == TVN_ENDLABELEDITA) {
        *result = q51_tv_accept;
        return TRUE;
    }
    return FALSE;
}

static LRESULT CALLBACK q51_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int custom = message == WM_NOTIFY && lparam != 0 &&
                 ((const NMHDR *) lparam)->code == NM_CUSTOMDRAW;
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118 &&
                 (!custom || q51_custom);
    LRESULT result = 0;

    if (message == WM_NCCREATE && q51_p == NULL) {
        probe_name_window(window, "p");
    }
    /* Its wParam is the asking control, being made: named before it is printed. */
    if (message == WM_NOTIFYFORMAT && q51_pending != NULL) {
        probe_name_window((HWND) wparam, q51_pending);
        q51_pending = NULL;
    }
    if (custom && !q51_custom) {
        q51_custom_count++;
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_NOTIFY) {
            probe_cc_notify(lparam);
        }
    }
    if (message == WM_TIMER && wparam == Q51_TIMER) {
        q51_tick();
        result = 0;
    } else if (message == WM_DESTROY && window == q51_p) {
        PostQuitMessage(0);
        result = 0;
    } else if (message != WM_NOTIFY || lparam == 0 ||
               !q51_notify((const NMHDR *) lparam, &result)) {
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
    probe_begin(Q51_ID);
    probe_in_init(Q51_ID);
    q51_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();

    probe_phase("bind");
    probe_cc_bind(NULL);
    if (probe_cc.InitCommonControls != NULL) {
        probe_cc.InitCommonControls();
    }

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q51_proc;
    wc.hInstance = q51_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "W95T_Q51";
    RegisterClassA(&wc);

    probe_phase("create");
    q51_p = CreateWindowExA(0, "W95T_Q51", "Q51", WS_OVERLAPPEDWINDOW, 10, 10, 600, 440, NULL,
                            NULL, q51_instance, NULL);
    probe_phase("show");
    ShowWindow(q51_p, SW_SHOW);
    UpdateWindow(q51_p);
    SetForegroundWindow(q51_p);
    probe_phase("settle");
    SetTimer(q51_p, Q51_TIMER, Q51_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(probe_cc.module != NULL, "comctl32");
    probe_check(q51_made_lv && q51_made_tv, "controls");
    probe_check(!IsWindow(q51_p), "closed");
    /* A COMCTL32 loop may hold the step timer up while a button is down: counted, not failed. */
    probe_start("fired");
    probe_u32("n", probe_in_fired());
    probe_end();
    probe_finish();
}
