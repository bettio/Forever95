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
 * COMCTL32 4.70's tree and list views in the shapes Windows 95's REGEDIT
 * makes them, and what REGEDIT asks of them that Q51CCD did not.
 *
 * Window p (a WS_OVERLAPPEDWINDOW at 10,10 600x440) holds both controls at
 * once, as REGEDIT's frame does:
 *   tv  SysTreeView32, WS_EX_CLIENTEDGE and style 0x5001001F (lines, buttons,
 *       lines at the root, label editing, TVS_DISABLEDRAGDROP), 200x300 at
 *       10,10 of p's client, id 1;
 *   lv  SysListView32, WS_EX_CLIENTEDGE and style 0x52018A41 (report,
 *       LVS_SHAREIMAGELISTS, label editing, LVS_ALIGNLEFT, LVS_NOSORTHEADER),
 *       360x300 at 220,10, id 2, with the columns Name and Data; lh is its
 *       header, tt the tree's tooltip.
 * Both share one image list made as REGEDIT makes its own:
 * ImageList_Create(SM_CXSMICON, SM_CYSMICON, ILC_MASK, 6, 1) filled with
 * ImageList_ReplaceIcon(-1) and given COLOR_WINDOW behind it, then
 * LVM_SETBKCOLOR with the same colour. The six icons are this probe's own,
 * drawn at run time.
 *
 * The tree is filled as REGEDIT fills it: a root (lParam 1) with cChildren 1
 * and five keys under it (10 to 50), expanded and selected by message. Keys
 * 10, 40 and the child 12 get their children only when p is told
 * TVN_ITEMEXPANDING for an item never expanded before; keys 20 and 50 have
 * cChildren 1 and get none; 30 has cChildren 0. Items are told apart by
 * lParam, never by handle.
 *
 * lv and tv are subclassed, so everything the system sends them is traced
 * under their names; a WM_NOTIFY to p is followed by CC470's lines for its
 * code. NM_CUSTOMDRAW is counted, never traced. The probe's own messages to a
 * control go to its procedure directly, past the tracing subclass, which
 * would print their pointers. Pixels are never printed: a strip is a CRC and
 * a count of colours ("pxc"), a text is ink ("ink").
 *
 * Lines of this probe's own: il, ilr (an icon replaced), setil, col, item,
 * ins, kids (children added on expansion), sty (a control's styles), ilinfo,
 * walk (the tree as lParams, children in parentheses), tst (an item's state
 * and cChildren), trun (hit tests along a row, as runs), exp (TVM_EXPAND),
 * ens, sort, bk, lsel, ltext, lcnt, fc (focus and capture), pxc, ink, ilc
 * (the shared list's count), ans.
 *
 * Steps, one a tick of 500 ms: both made and read; key 10 opened by its
 * button (children added), key 20 by its button (none); child 12 by the Right
 * key (children added), key 50 by the key (none); key 40 toggled open and
 * shut; key 10 collapsed with TVE_COLLAPSERESET and opened again;
 * TVM_ENSUREVISIBLE on the last child of 40; TVM_SORTCHILDREN on the root;
 * a right click and Enter on the tree, then on the list; LVM_SETBKCOLOR,
 * ENSUREVISIBLE, SETITEMA, DELETEITEM and DELETEALLITEMS; a click on the
 * header; a drag begun in the tree; strips; the list destroyed, the shared
 * image list counted, the tree destroyed, the list destroyed.
 */

#include "PROBEPX.H"
#include "CC470.H"

#define Q81_ID "Q81CCE"
#define Q81_TIMER 1
#define Q81_TICK_MS 500
#define Q81_TV_ID 1
#define Q81_LV_ID 2
#define Q81_TV_STYLE 0x5001001FUL
#define Q81_LV_STYLE 0x52018A41UL
#define Q81_ICONS 6
#define Q81_VALUES 24
#define Q81_NODES 48
#define Q81_TEXT 32
#define Q81_WALK 97
#define Q81_RUNS 12
#define Q81_HOLD_MS 2500
#define Q81_WATCH_MS 3000
#define Q81_LV_COLOUR RGB(255, 255, 192)

/* Newer than CC470.H: 4.70 has it, Q51CCD never asked. */
#define Q81_TVM_GETTOOLTIPS (TV_FIRST + 25)

/* The static nodes, by lParam. */
#define Q81_ROOT 1
#define Q81_KIDS_A 10
#define Q81_NONE_B 20
#define Q81_LEAF_C 30
#define Q81_MANY_D 40
#define Q81_NONE_E 50
#define Q81_INNER 12
#define Q81_LAST_D 412

typedef struct Q81Node
{
    const char *text;
    long param;
    long parent;
    int children;
} Q81Node;

/* Inserted at the start, in this order: the texts do not sort as inserted. */
static const Q81Node q81_static_nodes[] = {
    {"My Computer", Q81_ROOT, 0, 1},  {"Zulu", Q81_KIDS_A, Q81_ROOT, 1},
    {"Bravo", Q81_NONE_B, Q81_ROOT, 1}, {"Charlie", Q81_LEAF_C, Q81_ROOT, 0},
    {"Alpha", Q81_MANY_D, Q81_ROOT, 1}, {"Echo", Q81_NONE_E, Q81_ROOT, 1},
};

/* Added when their parent first expands. */
static const Q81Node q81_late_nodes[] = {
    {"One", 11, Q81_KIDS_A, 0},      {"Two", Q81_INNER, Q81_KIDS_A, 1},
    {"Three", 13, Q81_KIDS_A, 0},    {"Inner X", 121, Q81_INNER, 0},
    {"Inner Y", 122, Q81_INNER, 0},  {"Item 01", 401, Q81_MANY_D, 0},
    {"Item 02", 402, Q81_MANY_D, 0}, {"Item 03", 403, Q81_MANY_D, 0},
    {"Item 04", 404, Q81_MANY_D, 0}, {"Item 05", 405, Q81_MANY_D, 0},
    {"Item 06", 406, Q81_MANY_D, 0}, {"Item 07", 407, Q81_MANY_D, 0},
    {"Item 08", 408, Q81_MANY_D, 0}, {"Item 09", 409, Q81_MANY_D, 0},
    {"Item 10", 410, Q81_MANY_D, 0}, {"Item 11", 411, Q81_MANY_D, 0},
    {"Item 12", Q81_LAST_D, Q81_MANY_D, 0},
};

/* The six icons' colours: this probe's own, nothing of Windows 95's. */
static const COLORREF q81_icon_colours[Q81_ICONS] = {
    RGB(0, 128, 0),   RGB(128, 0, 0), RGB(192, 160, 0),
    RGB(255, 224, 0), RGB(0, 0, 160), RGB(128, 0, 128),
};

typedef struct Q81Item
{
    long param;
    HTREEITEM item;
} Q81Item;

static HINSTANCE q81_instance;
static DWORD q81_started;
static HWND q81_p;
static HWND q81_tv;
static HWND q81_lv;
static HWND q81_lh;
static HWND q81_tt;
static WNDPROC q81_tv_base;
static WNDPROC q81_lv_base;
static HIMAGELIST q81_images;
static Q81Item q81_items[Q81_NODES];
static DWORD q81_item_count;
static DWORD q81_step;
static int q81_busy;
static const char *q81_pending;
static DWORD q81_custom_count;
static DWORD q81_runs;
static int q81_made;
static char q81_walk_text[Q81_WALK];
static DWORD q81_walk_length;

/* ---- helpers --------------------------------------------------------------- */

static void q81_answer(const char *name, long result)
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
static LRESULT q81_call(HWND window, WNDPROC base, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (window == NULL || base == NULL) {
        return 0;
    }
    return CallWindowProcA((FARPROC) base, window, message, wparam, lparam);
}

static void q81_focus(const char *when)
{
    probe_start("fc");
    probe_str("when", when);
    probe_window("foc", GetFocus());
    probe_window("cap", GetCapture());
    probe_end();
}

/* "<prefix><number>", for a strip's or an ink box's name. */
static void q81_name(char *out, const char *prefix, long value)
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

/* ---- the image list --------------------------------------------------------------- */

/* Each icon's shape, drawn the same into its mask (black) and its colour (its own). */
static void q81_shape(HDC dc, int index, long width, long height, HBRUSH brush)
{
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, GetStockObject(NULL_PEN));
    RECT rect;
    POINT points[4];

    switch (index) {
        case 0:
            Rectangle(dc, 1, 1, width, height);
            break;
        case 1:
            Rectangle(dc, 1, 1, width / 2 + 1, height);
            break;
        case 2:
            Rectangle(dc, 1, height / 4, width, height - 1);
            break;
        case 3:
            Rectangle(dc, 1, height / 4, width - 2, height - 1);
            Rectangle(dc, 3, height / 2, width, height - 1);
            break;
        case 4:
            points[0].x = width / 2;
            points[0].y = 0;
            points[1].x = width - 1;
            points[1].y = height / 2;
            points[2].x = width / 2;
            points[2].y = height - 1;
            points[3].x = 0;
            points[3].y = height / 2;
            Polygon(dc, points, 4);
            break;
        default:
            rect.left = 1;
            rect.top = 1;
            rect.right = width - 1;
            rect.bottom = height - 1;
            FrameRect(dc, &rect, brush);
            rect.left = 2;
            rect.top = 2;
            rect.right = width - 2;
            rect.bottom = height - 2;
            FrameRect(dc, &rect, brush);
            break;
    }
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
}

static HICON q81_make_icon(int index, long width, long height)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP mask = CreateBitmap((int) width, (int) height, 1, 1, NULL);
    HBITMAP colour = CreateCompatibleBitmap(screen, (int) width, (int) height);
    HBRUSH brush = CreateSolidBrush(q81_icon_colours[index]);
    HGDIOBJ old;
    ICONINFO info;
    HICON icon = NULL;

    if (dc != NULL && mask != NULL && colour != NULL && brush != NULL) {
        old = SelectObject(dc, mask);
        PatBlt(dc, 0, 0, (int) width, (int) height, WHITENESS);
        q81_shape(dc, index, width, height, (HBRUSH) GetStockObject(BLACK_BRUSH));
        SelectObject(dc, colour);
        PatBlt(dc, 0, 0, (int) width, (int) height, BLACKNESS);
        q81_shape(dc, index, width, height, brush);
        SelectObject(dc, old);
        probe_zero(&info, sizeof(info));
        info.fIcon = TRUE;
        info.hbmMask = mask;
        info.hbmColor = colour;
        icon = CreateIconIndirect(&info);
    }
    if (brush != NULL) {
        DeleteObject(brush);
    }
    if (colour != NULL) {
        DeleteObject(colour);
    }
    if (mask != NULL) {
        DeleteObject(mask);
    }
    if (dc != NULL) {
        DeleteDC(dc);
    }
    ReleaseDC(NULL, screen);
    return icon;
}

/* REGEDIT's list: small icons, a mask, room for six, one more at a time. */
static void q81_make_images(void)
{
    long cx = GetSystemMetrics(SM_CXSMICON);
    long cy = GetSystemMetrics(SM_CYSMICON);
    int index;
    int count = -1;
    int width = 0;
    int height = 0;

    if (probe_cc.ImageList_Create != NULL) {
        q81_images = probe_cc.ImageList_Create((int) cx, (int) cy, ILC_MASK, Q81_ICONS, 1);
    }
    probe_start("il");
    probe_point("sm", cx, cy);
    probe_set("h", q81_images);
    probe_end();
    if (q81_images == NULL || probe_cc.ImageList_ReplaceIcon == NULL) {
        return;
    }
    for (index = 0; index < Q81_ICONS; index++) {
        HICON icon = q81_make_icon(index, cx, cy);
        int at = -2;

        if (icon != NULL) {
            at = probe_cc.ImageList_ReplaceIcon(q81_images, -1, icon);
            DestroyIcon(icon);
        }
        probe_start("ilr");
        probe_s32("i", index);
        probe_set("icon", icon);
        probe_s32("r", at);
        probe_end();
    }
    if (probe_cc.ImageList_GetImageCount != NULL) {
        count = probe_cc.ImageList_GetImageCount(q81_images);
    }
    if (probe_cc.ImageList_GetIconSize != NULL) {
        probe_cc.ImageList_GetIconSize(q81_images, &width, &height);
    }
    probe_start("ilinfo");
    probe_s32("n", count);
    probe_point("sz", width, height);
    probe_end();
}

static void q81_set_list(const char *which, LRESULT old)
{
    probe_start("setil");
    probe_str("f", which);
    probe_set("old", (const void *) old);
    probe_end();
}

/* ---- the tree's items ---------------------------------------------------------------- */

static void q81_remember(long param, HTREEITEM item)
{
    DWORD index;

    for (index = 0; index < q81_item_count; index++) {
        if (q81_items[index].param == param) {
            q81_items[index].item = item;
            return;
        }
    }
    if (q81_item_count < Q81_NODES) {
        q81_items[q81_item_count].param = param;
        q81_items[q81_item_count].item = item;
        q81_item_count++;
    }
}

static HTREEITEM q81_item(long param)
{
    DWORD index;

    for (index = 0; index < q81_item_count; index++) {
        if (q81_items[index].param == param) {
            return q81_items[index].item;
        }
    }
    return NULL;
}

/* An item the tree deleted is forgotten, by the lParam it was told. */
static void q81_forget(long param)
{
    q81_remember(param, NULL);
}

static HTREEITEM q81_tv_next(HTREEITEM item, UINT how)
{
    return (HTREEITEM) probe_ask(q81_tv, TVM_GETNEXTITEM, how, (LPARAM) item);
}

static long q81_tv_param(HTREEITEM item)
{
    TVITEMA tvi;

    if (item == NULL) {
        return -1;
    }
    probe_zero(&tvi, sizeof(tvi));
    tvi.mask = TVIF_PARAM | TVIF_HANDLE;
    tvi.hItem = item;
    tvi.lParam = -2;
    if (!probe_ask(q81_tv, TVM_GETITEMA, 0, (LPARAM) &tvi)) {
        return -2;
    }
    return (long) tvi.lParam;
}

/* REGEDIT's insertion: text, image 2 and selected image 3 (0 for the root), cChildren. */
static void q81_insert(const Q81Node *node)
{
    TVINSERTSTRUCTA insert;
    HTREEITEM item;

    probe_zero(&insert, sizeof(insert));
    insert.hParent = node->parent == 0 ? TVI_ROOT : q81_item(node->parent);
    insert.hInsertAfter = TVI_LAST;
    insert.item.mask =
        TVIF_TEXT | TVIF_IMAGE | TVIF_PARAM | TVIF_SELECTEDIMAGE | TVIF_CHILDREN;
    insert.item.pszText = (LPSTR) node->text;
    insert.item.iImage = node->parent == 0 ? 0 : 2;
    insert.item.iSelectedImage = node->parent == 0 ? 0 : 3;
    insert.item.cChildren = node->children;
    insert.item.lParam = node->param;
    item = (HTREEITEM) q81_call(q81_tv, q81_tv_base, TVM_INSERTITEMA, 0, (LPARAM) &insert);
    q81_remember(node->param, item);
    probe_start("ins");
    probe_s32("l", node->param);
    probe_s32("ch", node->children);
    probe_set("r", item);
    probe_end();
}

/* What REGEDIT does when a key opens for the first time: its subkeys go in. */
static void q81_add_children(long parent)
{
    DWORD index;
    DWORD added = 0;

    for (index = 0; index < sizeof(q81_late_nodes) / sizeof(q81_late_nodes[0]); index++) {
        if (q81_late_nodes[index].parent == parent) {
            q81_insert(&q81_late_nodes[index]);
            added++;
        }
    }
    probe_start("kids");
    probe_s32("l", parent);
    probe_u32("n", added);
    probe_end();
}

static void q81_state(const char *when, long param)
{
    TVITEMA tvi;
    HTREEITEM item = q81_item(param);
    LRESULT ok = 0;

    probe_zero(&tvi, sizeof(tvi));
    tvi.mask = TVIF_STATE | TVIF_CHILDREN | TVIF_HANDLE;
    tvi.hItem = item;
    tvi.stateMask = 0xFFFF;
    tvi.cChildren = -7;
    if (q81_tv != NULL && item != NULL) {
        ok = probe_ask(q81_tv, TVM_GETITEMA, 0, (LPARAM) &tvi);
    }
    probe_start("tst");
    probe_str("when", when);
    probe_s32("l", param);
    probe_s32("ok", (long) ok);
    probe_hex("st", tvi.state);
    probe_s32("ch", tvi.cChildren);
    probe_s32("kid", q81_tv_param(item != NULL ? q81_tv_next(item, TVGN_CHILD) : NULL));
    probe_end();
}

static void q81_caret(const char *when)
{
    probe_start("caret");
    probe_str("when", when);
    probe_s32("l", q81_tv_param(q81_tv_next(NULL, TVGN_CARET)));
    probe_s32("top", q81_tv_param(q81_tv_next(NULL, TVGN_FIRSTVISIBLE)));
    probe_s32("drop", q81_tv_param(q81_tv_next(NULL, TVGN_DROPHILITE)));
    probe_end();
}

static void q81_walk_put(char value)
{
    if (q81_walk_length + 1 < sizeof(q81_walk_text)) {
        q81_walk_text[q81_walk_length] = value;
        q81_walk_length++;
    }
}

static void q81_walk_level(HTREEITEM item, int depth)
{
    char number[16];
    int first = 1;
    int guard;
    DWORD index;

    for (guard = 0; item != NULL && guard < Q81_NODES; guard++) {
        HTREEITEM child = q81_tv_next(item, TVGN_CHILD);

        if (!first) {
            q81_walk_put(',');
        }
        first = 0;
        q81_name(number, "", q81_tv_param(item));
        for (index = 0; number[index] != '\0'; index++) {
            q81_walk_put(number[index]);
        }
        if (child != NULL && depth < 4) {
            q81_walk_put('(');
            q81_walk_level(child, depth + 1);
            q81_walk_put(')');
        }
        item = q81_tv_next(item, TVGN_NEXT);
    }
}

/*
 * The whole tree by ROOT, CHILD and NEXT, as lParams, in four 24-character
 * pieces over two lines; "cut" says if more came.
 */
static void q81_walk(const char *when)
{
    char fields[4][25];
    static const char *const keys[4] = {"w0", "w1", "w2", "w3"};
    DWORD field;
    DWORD at;

    if (q81_tv == NULL) {
        return;
    }
    q81_walk_length = 0;
    q81_walk_level(q81_tv_next(NULL, TVGN_ROOT), 0);
    q81_walk_text[q81_walk_length] = '\0';
    for (field = 0; field < 4; field++) {
        for (at = 0; at < 24 && field * 24 + at < q81_walk_length; at++) {
            fields[field][at] = q81_walk_text[field * 24 + at];
        }
        fields[field][at] = '\0';
    }
    probe_start("walk");
    probe_str("when", when);
    for (field = 0; field < 2; field++) {
        probe_str(keys[field], fields[field][0] != '\0' ? fields[field] : "-");
    }
    probe_end();
    if (q81_walk_length > 48) {
        probe_start("walk2");
        probe_str("when", when);
        for (field = 2; field < 4; field++) {
            probe_str(keys[field], fields[field][0] != '\0' ? fields[field] : "-");
        }
        probe_u32("cut", q81_walk_length > 96);
        probe_end();
    }
}

/* The rectangle comes back zeroed when there is none: it went out holding the item. */
static BOOL q81_tv_rect(HTREEITEM item, BOOL text_only, RECT *rect)
{
    BOOL ok;

    probe_zero(rect, sizeof(*rect));
    if (item == NULL || q81_tv == NULL) {
        return FALSE;
    }
    rect->left = (LONG) item;
    ok = (BOOL) probe_ask(q81_tv, TVM_GETITEMRECT, (WPARAM) text_only, (LPARAM) rect);
    if (!ok) {
        probe_zero(rect, sizeof(*rect));
    }
    return ok;
}

static UINT q81_tv_hit(long x, long y)
{
    TVHITTESTINFO hit;

    probe_zero(&hit, sizeof(hit));
    hit.pt.x = x;
    hit.pt.y = y;
    probe_ask(q81_tv, TVM_HITTEST, 0, (LPARAM) &hit);
    return hit.flags;
}

/*
 * The middle of an item's button, scanned along its row with TVM_HITTEST;
 * the runs of the first row scanned are printed, the layout's own record.
 */
static long q81_button_x(long param, long *row_y)
{
    RECT row;
    RECT text;
    UINT flags;
    UINT previous = 0;
    long start = 0;
    long found = -1;
    long x;

    if (!q81_tv_rect(q81_item(param), FALSE, &row) ||
        !q81_tv_rect(q81_item(param), TRUE, &text)) {
        return -1;
    }
    *row_y = (row.top + row.bottom) / 2;
    for (x = 0; x <= text.right + 8 && x < row.right; x++) {
        flags = q81_tv_hit(x, *row_y);
        if (x != 0 && flags != previous) {
            if ((previous & TVHT_ONITEMBUTTON) != 0 && found < 0) {
                found = (start + x) / 2;
            }
            if (q81_runs < Q81_RUNS) {
                q81_runs++;
                probe_start("trun");
                probe_s32("l", param);
                probe_s32("x0", start);
                probe_s32("x1", x);
                probe_hex("fl", previous);
                probe_end();
            }
            start = x;
        }
        previous = flags;
    }
    return found;
}

static void q81_tv_click_button(long param)
{
    POINT point;
    long y = 0;
    long x = q81_button_x(param, &y);

    if (x < 0) {
        q81_answer("nobutton", param);
        return;
    }
    point.x = x;
    point.y = y;
    ClientToScreen(q81_tv, &point);
    probe_in_click(point.x, point.y);
}

/* The middle of an item's label, on the screen; FALSE when it has none. */
static BOOL q81_tv_label(long param, POINT *point)
{
    RECT text;

    if (!q81_tv_rect(q81_item(param), TRUE, &text)) {
        return FALSE;
    }
    point->x = (text.left + text.right) / 2;
    point->y = (text.top + text.bottom) / 2;
    return ClientToScreen(q81_tv, point);
}

static void q81_expand(const char *name, long param, UINT how)
{
    LRESULT answer = q81_call(q81_tv, q81_tv_base, TVM_EXPAND, how, (LPARAM) q81_item(param));

    probe_start("exp");
    probe_str("f", name);
    probe_s32("l", param);
    probe_hex("how", how);
    probe_s32("r", (long) answer);
    probe_end();
    q81_state(name, param);
}

/* Selected quietly, with the focus: the key that follows does what it names. */
static void q81_tv_select(long param)
{
    probe_ask(q81_tv, TVM_SELECTITEM, TVGN_CARET, (LPARAM) q81_item(param));
    probe_quiet++;
    SetFocus(q81_tv);
    probe_quiet--;
}

/* ---- the list's items ----------------------------------------------------------------- */

static void q81_value_text(char *out, const char *prefix, int index)
{
    lstrcpyA(out, prefix);
    q81_name(out + lstrlenA(out), "", index / 10);
    q81_name(out + lstrlenA(out), "", index % 10);
}

/* REGEDIT's values: a name with an icon, then the data in the second column. */
static LRESULT q81_value(int index)
{
    LVITEMA item;
    LRESULT at;
    char name[16];
    char data[16];

    q81_value_text(name, "Value ", index);
    q81_value_text(data, "data ", index);
    probe_zero(&item, sizeof(item));
    item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
    item.iItem = index;
    item.pszText = name;
    item.iImage = 4 + index % 2;
    item.lParam = 500 + index;
    at = q81_call(q81_lv, q81_lv_base, LVM_INSERTITEMA, 0, (LPARAM) &item);
    probe_zero(&item, sizeof(item));
    item.iSubItem = 1;
    item.pszText = data;
    q81_call(q81_lv, q81_lv_base, LVM_SETITEMTEXTA, (WPARAM) at, (LPARAM) &item);
    return at;
}

static void q81_column(int index, const char *text, int width)
{
    LVCOLUMNA column;
    LRESULT answer;

    probe_zero(&column, sizeof(column));
    column.mask = LVCF_WIDTH | LVCF_TEXT;
    column.cx = width;
    column.pszText = (LPSTR) text;
    answer = q81_call(q81_lv, q81_lv_base, LVM_INSERTCOLUMNA, (WPARAM) index, (LPARAM) &column);
    probe_start("col");
    probe_s32("i", index);
    probe_s32("r", (long) answer);
    probe_end();
}

static BOOL q81_lv_rect(int item, int code, RECT *rect)
{
    BOOL ok;

    probe_zero(rect, sizeof(*rect));
    rect->left = code;
    ok = (BOOL) probe_ask(q81_lv, LVM_GETITEMRECT, (WPARAM) item, (LPARAM) rect);
    if (!ok) {
        probe_zero(rect, sizeof(*rect));
    }
    return ok;
}

static BOOL q81_lv_label(int item, POINT *point)
{
    RECT rect;

    if (!q81_lv_rect(item, LVIR_LABEL, &rect) || rect.right <= rect.left) {
        return FALSE;
    }
    point->x = (rect.left + rect.right) / 2;
    point->y = (rect.top + rect.bottom) / 2;
    return ClientToScreen(q81_lv, point);
}

static void q81_lv_state(const char *when)
{
    char list[25];
    DWORD used = 0;
    int index = -1;
    int guard;
    long count;
    long focus;

    if (q81_lv == NULL) {
        return;
    }
    count = (long) probe_ask(q81_lv, LVM_GETSELECTEDCOUNT, 0, 0);
    focus = (long) probe_ask(q81_lv, LVM_GETNEXTITEM, (WPARAM) -1, LVNI_FOCUSED);
    for (guard = 0; guard < Q81_VALUES; guard++) {
        index = (int) probe_ask(q81_lv, LVM_GETNEXTITEM, (WPARAM) index, LVNI_SELECTED);
        if (index < 0 || used + 4 >= sizeof(list)) {
            break;
        }
        if (used != 0) {
            list[used++] = ',';
        }
        q81_name(list + used, "", index);
        used = (DWORD) lstrlenA(list);
    }
    list[used] = '\0';
    probe_start("lsel");
    probe_str("when", when);
    probe_str("sel", used != 0 ? list : "-");
    probe_s32("n", count);
    probe_s32("foc", focus);
    probe_s32("top", (long) probe_ask(q81_lv, LVM_GETTOPINDEX, 0, 0));
    probe_end();
}

static void q81_lv_text(const char *when, int index)
{
    LVITEMA item;
    char text[Q81_TEXT];
    LRESULT ok;

    probe_zero(&item, sizeof(item));
    text[0] = '\0';
    item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
    item.iItem = index;
    item.pszText = text;
    item.cchTextMax = sizeof(text);
    item.iImage = -9;
    item.lParam = -9;
    ok = probe_ask(q81_lv, LVM_GETITEMA, 0, (LPARAM) &item);
    text[sizeof(text) - 1] = '\0';
    probe_start("ltext");
    probe_str("when", when);
    probe_s32("i", index);
    probe_s32("ok", (long) ok);
    probe_str("t", text);
    probe_s32("img", item.iImage);
    probe_s32("l", (long) item.lParam);
    probe_end();
}

static void q81_lv_count(const char *when)
{
    probe_start("lcnt");
    probe_str("when", when);
    probe_s32("n", (long) probe_ask(q81_lv, LVM_GETITEMCOUNT, 0, 0));
    probe_end();
}

/* ---- pixels ------------------------------------------------------------------------ */

/*
 * A screen rectangle as a CRC of its pixels, row by row, and how many colours
 * it holds (at most 16 counted); the pixels themselves never leave.
 */
static void q81_crc(const char *name, long left, long top, long width, long height)
{
    HDC dc = GetDC(NULL);
    COLORREF seen[16];
    DWORD colours = 0;
    DWORD crc = 0;
    long x;
    long y;

    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            COLORREF pixel = GetPixel(dc, left + x, top + y);
            DWORD index;

            crc = probe_crc32(crc, &pixel, sizeof(pixel));
            for (index = 0; index < colours && seen[index] != pixel; index++) {
            }
            if (index == colours && colours < 16) {
                seen[colours] = pixel;
                colours++;
            }
        }
    }
    ReleaseDC(NULL, dc);
    probe_start("pxc");
    probe_str("f", name);
    probe_point("at", left, top);
    probe_point("sz", width, height);
    probe_hex("crc", crc);
    probe_u32("nc", colours);
    probe_end();
}

static void q81_crc_client(const char *name, HWND window, long left, long top, long width,
                           long height)
{
    POINT origin;

    if (window == NULL || width <= 0 || height <= 0) {
        q81_answer(name, -1);
        return;
    }
    origin.x = left;
    origin.y = top;
    ClientToScreen(window, &origin);
    q81_crc(name, origin.x, origin.y, width, height);
}

/* A window's own top-left corner, frame included: its edges. */
static void q81_crc_edges(const char *name, HWND window)
{
    RECT rect;
    char strip[16];

    if (window == NULL || !GetWindowRect(window, &rect)) {
        q81_answer(name, -1);
        return;
    }
    lstrcpyA(strip, name);
    lstrcatA(strip, "_t");
    q81_crc(strip, rect.left, rect.top, 40, 4);
    lstrcpyA(strip, name);
    lstrcatA(strip, "_l");
    q81_crc(strip, rect.left, rect.top, 4, 40);
    lstrcpyA(strip, name);
    lstrcatA(strip, "_br");
    q81_crc(strip, rect.right - 40, rect.bottom - 4, 40, 4);
}

/* Ink inside a client rectangle, kept off its edges where a focus rectangle runs. */
static void q81_ink(const char *name, HWND window, const RECT *client, COLORREF background)
{
    RECT rect;
    HDC screen;

    rect.left = client->left + 1;
    rect.top = client->top + 1;
    rect.right = client->right - 1;
    rect.bottom = client->bottom - 1;
    if (rect.right <= rect.left || rect.bottom <= rect.top) {
        q81_answer(name, -1);
        return;
    }
    MapWindowPoints(window, NULL, (POINT *) &rect, 2);
    screen = GetDC(NULL);
    probe_px_ink(name, screen, &rect, background);
    ReleaseDC(NULL, screen);
}

/* ---- steps ---------------------------------------------------------------------------- */

static void q81_styles(const char *when)
{
    if (q81_tv != NULL) {
        probe_start("sty");
        probe_str("when", when);
        probe_str("f", "tv");
        probe_hex("st", (DWORD) GetWindowLongA(q81_tv, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(q81_tv, GWL_EXSTYLE));
        probe_end();
    }
    if (q81_lv != NULL) {
        probe_start("sty");
        probe_str("when", when);
        probe_str("f", "lv");
        probe_hex("st", (DWORD) GetWindowLongA(q81_lv, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(q81_lv, GWL_EXSTYLE));
        probe_end();
    }
    if (q81_lh != NULL) {
        probe_start("sty");
        probe_str("when", when);
        probe_str("f", "lh");
        probe_hex("st", (DWORD) GetWindowLongA(q81_lh, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(q81_lh, GWL_EXSTYLE));
        probe_end();
    }
}

static int q81_make(void)
{
    DWORD index;

    probe_forget_windows(1);
    probe_phase("make");
    /* Each control asks p WM_NOTIFYFORMAT with its own handle before CreateWindowExA returns. */
    q81_pending = "tv";
    q81_tv = CreateWindowExA(WS_EX_CLIENTEDGE, WC_TREEVIEWA, NULL, Q81_TV_STYLE, 10, 10, 200, 300,
                             q81_p, (HMENU) Q81_TV_ID, q81_instance, NULL);
    q81_pending = "lv";
    q81_lv = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, NULL, Q81_LV_STYLE, 220, 10, 360, 300,
                             q81_p, (HMENU) Q81_LV_ID, q81_instance, NULL);
    q81_pending = NULL;
    q81_answer("tv", q81_tv != NULL);
    q81_answer("lv", q81_lv != NULL);
    if (q81_tv == NULL || q81_lv == NULL) {
        return 1;
    }
    q81_made = 1;
    q81_tv_base = (WNDPROC) GetWindowLongA(q81_tv, GWL_WNDPROC);
    q81_lv_base = (WNDPROC) GetWindowLongA(q81_lv, GWL_WNDPROC);
    probe_subclass(q81_tv, "tv");
    probe_subclass(q81_lv, "lv");
    q81_tt = (HWND) probe_ask(q81_tv, Q81_TVM_GETTOOLTIPS, 0, 0);
    if (q81_tt != NULL) {
        probe_name_window(q81_tt, "tt");
    }
    q81_lh = (HWND) probe_ask(q81_lv, LVM_GETHEADER, 0, 0);
    if (q81_lh != NULL) {
        probe_name_window(q81_lh, "lh");
    }
    probe_start("parts");
    probe_set("tt", q81_tt);
    probe_set("lh", q81_lh);
    probe_end();
    q81_styles("made");

    /* REGEDIT's order: the list, then both controls told of it, then its colour. */
    q81_make_images();
    q81_set_list("tv", q81_call(q81_tv, q81_tv_base, TVM_SETIMAGELIST, TVSIL_NORMAL,
                                (LPARAM) q81_images));
    q81_set_list("lv", q81_call(q81_lv, q81_lv_base, LVM_SETIMAGELIST, LVSIL_SMALL,
                                (LPARAM) q81_images));
    if (q81_images != NULL && probe_cc.ImageList_SetBkColor != NULL) {
        COLORREF old = probe_cc.ImageList_SetBkColor(q81_images, GetSysColor(COLOR_WINDOW));

        probe_start("ilbk");
        probe_u32("win", (DWORD) (old == GetSysColor(COLOR_WINDOW)));
        probe_hex("old", (DWORD) old);
        probe_end();
    }
    q81_answer("lvbk", (long) q81_call(q81_lv, q81_lv_base, LVM_SETBKCOLOR, 0,
                                       (LPARAM) GetSysColor(COLOR_WINDOW)));
    q81_column(0, "Name", 120);
    q81_column(1, "Data", 200);

    for (index = 0; index < sizeof(q81_static_nodes) / sizeof(q81_static_nodes[0]); index++) {
        q81_insert(&q81_static_nodes[index]);
    }
    for (index = 0; index < Q81_VALUES; index++) {
        LRESULT at = q81_value((int) index);

        if (at != (LRESULT) index) {
            q81_answer("value", (long) at);
        }
    }
    q81_lv_count("made");
    q81_expand("root", Q81_ROOT, TVE_EXPAND);
    q81_answer("select", (long) q81_call(q81_tv, q81_tv_base, TVM_SELECTITEM, TVGN_CARET,
                                         (LPARAM) q81_item(Q81_ROOT)));
    q81_walk("make");
    return 1;
}

static int q81_read(void)
{
    RECT rect;
    LRESULT count;
    LRESULT indent;
    LRESULT shown;
    long index;

    probe_phase("read");
    if (q81_tv == NULL) {
        return 1;
    }
    count = probe_ask(q81_tv, TVM_GETCOUNT, 0, 0);
    indent = probe_ask(q81_tv, TVM_GETINDENT, 0, 0);
    shown = probe_ask(q81_tv, TVM_GETVISIBLECOUNT, 0, 0);
    probe_start("tvinfo");
    probe_s32("n", (long) count);
    probe_s32("ind", (long) indent);
    probe_s32("vis", (long) shown);
    probe_u32("il", (DWORD) (probe_ask(q81_tv, TVM_GETIMAGELIST, TVSIL_NORMAL, 0) ==
                             (LRESULT) q81_images));
    probe_end();
    probe_start("lvinfo");
    probe_s32("n", (long) probe_ask(q81_lv, LVM_GETITEMCOUNT, 0, 0));
    probe_s32("page", (long) probe_ask(q81_lv, LVM_GETCOUNTPERPAGE, 0, 0));
    probe_u32("il", (DWORD) (probe_ask(q81_lv, LVM_GETIMAGELIST, LVSIL_SMALL, 0) ==
                             (LRESULT) q81_images));
    probe_u32("bkwin", (DWORD) (probe_ask(q81_lv, LVM_GETBKCOLOR, 0, 0) ==
                                (LRESULT) GetSysColor(COLOR_WINDOW)));
    probe_s32("hn", q81_lh != NULL ? (long) probe_ask(q81_lh, HDM_GETITEMCOUNT, 0, 0) : -1);
    probe_end();
    for (index = 0; index < 6; index++) {
        long param = q81_static_nodes[index].param;
        RECT whole;

        q81_tv_rect(q81_item(param), TRUE, &rect);
        q81_tv_rect(q81_item(param), FALSE, &whole);
        probe_start("trc");
        probe_s32("l", param);
        probe_rect("t", &rect);
        probe_rect("w", &whole);
        probe_end();
    }
    for (index = 0; index < 2; index++) {
        RECT bounds;
        RECT icon;
        RECT label;

        q81_lv_rect((int) index, LVIR_BOUNDS, &bounds);
        q81_lv_rect((int) index, LVIR_ICON, &icon);
        q81_lv_rect((int) index, LVIR_LABEL, &label);
        probe_start("lrc");
        probe_s32("i", index);
        probe_rect("b", &bounds);
        probe_rect("c", &icon);
        probe_rect("l", &label);
        probe_end();
    }
    for (index = 0; index < 2; index++) {
        probe_zero(&rect, sizeof(rect));
        if (q81_lh != NULL) {
            probe_ask(q81_lh, HDM_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
        }
        probe_start("hrc");
        probe_s32("i", index);
        probe_rect("rc", &rect);
        probe_end();
    }
    q81_state("read", Q81_ROOT);
    q81_state("read", Q81_KIDS_A);
    q81_state("read", Q81_LEAF_C);
    q81_caret("read");
    q81_lv_state("read");
    q81_focus("read");
    return 1;
}

static int q81_button_a(void)
{
    probe_in_park();
    probe_phase("btn_a");
    q81_tv_click_button(Q81_KIDS_A);
    return 1;
}

static int q81_button_b(void)
{
    q81_state("btn_a", Q81_KIDS_A);
    q81_caret("btn_a");
    q81_walk("btn_a");
    probe_in_park();
    probe_phase("btn_b");
    q81_tv_click_button(Q81_NONE_B);
    return 1;
}

static int q81_key_inner(void)
{
    q81_state("btn_b", Q81_NONE_B);
    q81_caret("btn_b");
    probe_in_park();
    q81_tv_select(Q81_INNER);
    q81_caret("setup");
    probe_phase("key_a2");
    probe_in_key(VK_RIGHT);
    return 1;
}

static int q81_key_e(void)
{
    q81_state("key_a2", Q81_INNER);
    q81_caret("key_a2");
    q81_tv_select(Q81_NONE_E);
    probe_phase("key_e");
    probe_in_key(VK_RIGHT);
    return 1;
}

static int q81_toggle(void)
{
    q81_state("key_e", Q81_NONE_E);
    q81_caret("key_e");
    q81_walk("keys");
    probe_phase("toggle");
    q81_expand("toggle", Q81_MANY_D, TVE_TOGGLE);
    q81_walk("toggle");
    probe_phase("toggle2");
    q81_expand("toggle2", Q81_MANY_D, TVE_TOGGLE);
    return 1;
}

static int q81_reset(void)
{
    probe_phase("reset");
    q81_expand("reset", Q81_KIDS_A, TVE_COLLAPSE | TVE_COLLAPSERESET);
    q81_walk("reset");
    probe_phase("reexp");
    q81_expand("reexp", Q81_KIDS_A, TVE_EXPAND);
    q81_walk("reexp");
    return 1;
}

static int q81_ensure(void)
{
    LRESULT answer;

    probe_phase("ensure");
    answer = q81_call(q81_tv, q81_tv_base, TVM_ENSUREVISIBLE, 0,
                      (LPARAM) q81_item(Q81_LAST_D));
    probe_start("ens");
    probe_s32("r", (long) answer);
    probe_end();
    q81_state("ensure", Q81_MANY_D);
    q81_caret("ensure");
    return 1;
}

static int q81_sort(void)
{
    LRESULT answer;

    q81_caret("ens2");
    probe_phase("sort");
    q81_walk("unsorted");
    answer = q81_call(q81_tv, q81_tv_base, TVM_SORTCHILDREN, FALSE, (LPARAM) q81_item(Q81_ROOT));
    probe_start("sort");
    probe_s32("r", (long) answer);
    probe_end();
    q81_walk("sorted");
    q81_caret("sorted");
    return 1;
}

static int q81_rclick_tree(void)
{
    POINT point;

    probe_in_park();
    probe_phase("rclick_tv");
    if (!q81_tv_label(Q81_NONE_B, &point)) {
        q81_answer("noitem", Q81_NONE_B);
        return 1;
    }
    probe_in_rclick(point.x, point.y);
    return 1;
}

static int q81_enter_tree(void)
{
    q81_caret("rclick_tv");
    q81_focus("rclick_tv");
    probe_in_park();
    q81_tv_select(Q81_LEAF_C);
    probe_phase("enter_tv");
    probe_in_key(VK_RETURN);
    return 1;
}

static int q81_rclick_list(void)
{
    POINT point;

    q81_caret("enter_tv");
    q81_focus("enter_tv");
    probe_in_park();
    probe_phase("rclick_lv");
    if (!q81_lv_label(2, &point)) {
        q81_answer("noitem", 2);
        return 1;
    }
    probe_in_rclick(point.x, point.y);
    return 1;
}

static int q81_enter_list(void)
{
    q81_lv_state("rclick_lv");
    q81_focus("rclick_lv");
    probe_in_park();
    probe_quiet++;
    SetFocus(q81_lv);
    probe_quiet--;
    probe_phase("enter_lv");
    probe_in_key(VK_RETURN);
    return 1;
}

static void q81_background(const char *name, COLORREF colour)
{
    LRESULT answer = q81_call(q81_lv, q81_lv_base, LVM_SETBKCOLOR, 0, (LPARAM) colour);
    LRESULT now = probe_ask(q81_lv, LVM_GETBKCOLOR, 0, 0);

    probe_start("bk");
    probe_str("f", name);
    probe_s32("r", (long) answer);
    probe_hex("get", (DWORD) now);
    probe_u32("win", (DWORD) (now == (LRESULT) GetSysColor(COLOR_WINDOW)));
    probe_end();
}

static int q81_list_background(void)
{
    RECT row;

    q81_lv_state("enter_lv");
    q81_focus("enter_lv");
    probe_phase("lv_bk");
    q81_background("mine", Q81_LV_COLOUR);
    probe_quiet++;
    UpdateWindow(q81_lv);
    probe_quiet--;
    if (q81_lv_rect(5, LVIR_BOUNDS, &row)) {
        q81_crc_client("lvbk_row", q81_lv, row.left, row.top, row.right - row.left,
                       row.bottom - row.top);
    }
    q81_background("none", CLR_NONE);
    q81_background("window", GetSysColor(COLOR_WINDOW));
    return 1;
}

static int q81_list_ensure(void)
{
    LRESULT answer;

    probe_phase("lv_ensure");
    answer = q81_call(q81_lv, q81_lv_base, LVM_ENSUREVISIBLE, Q81_VALUES - 1, FALSE);
    q81_answer("ensure", (long) answer);
    q81_lv_state("ensure");
    answer = q81_call(q81_lv, q81_lv_base, LVM_ENSUREVISIBLE, 0, TRUE);
    q81_answer("ensure0", (long) answer);
    q81_lv_state("ensure0");
    return 1;
}

static int q81_list_set(void)
{
    LVITEMA item;
    LRESULT answer;

    probe_phase("lv_set");
    probe_zero(&item, sizeof(item));
    item.mask = LVIF_TEXT | LVIF_IMAGE;
    item.iItem = 1;
    item.pszText = "Renamed";
    item.iImage = 1;
    answer = q81_call(q81_lv, q81_lv_base, LVM_SETITEMA, 0, (LPARAM) &item);
    q81_answer("set", (long) answer);
    q81_lv_text("set", 1);
    item.mask = LVIF_TEXT;
    item.iItem = 1;
    item.iSubItem = 1;
    item.pszText = "new data";
    answer = q81_call(q81_lv, q81_lv_base, LVM_SETITEMA, 0, (LPARAM) &item);
    q81_answer("setsub", (long) answer);
    item.iItem = 99;
    item.iSubItem = 0;
    answer = q81_call(q81_lv, q81_lv_base, LVM_SETITEMA, 0, (LPARAM) &item);
    q81_answer("set99", (long) answer);
    return 1;
}

static int q81_list_delete(void)
{
    LRESULT answer;
    int index;

    probe_phase("lv_delete");
    /* Most go quietly, so the two traced deletions are of a short list. */
    probe_quiet++;
    for (index = Q81_VALUES - 1; index >= 4; index--) {
        q81_call(q81_lv, q81_lv_base, LVM_DELETEITEM, (WPARAM) index, 0);
    }
    probe_quiet--;
    q81_lv_count("trimmed");
    answer = q81_call(q81_lv, q81_lv_base, LVM_DELETEITEM, 0, 0);
    q81_answer("delete", (long) answer);
    q81_lv_count("delete");
    q81_lv_text("delete", 0);
    probe_phase("lv_delall");
    answer = q81_call(q81_lv, q81_lv_base, LVM_DELETEALLITEMS, 0, 0);
    q81_answer("deleteall", (long) answer);
    q81_lv_count("deleteall");
    return 1;
}

/* The middle of the Data column's header item, clear of both dividers. */
static int q81_header_click(void)
{
    RECT rect;
    POINT point;

    probe_in_park();
    probe_phase("hdr");
    probe_zero(&rect, sizeof(rect));
    if (q81_lh == NULL || !probe_ask(q81_lh, HDM_GETITEMRECT, 1, (LPARAM) &rect)) {
        q81_answer("nohdr", 0);
        return 1;
    }
    point.x = (rect.left + rect.right) / 2;
    point.y = (rect.top + rect.bottom) / 2;
    ClientToScreen(q81_lh, &point);
    probe_in_click(point.x, point.y);
    return 1;
}

/*
 * The moves are queued behind the press, so COMCTL32's drag-detect loop finds
 * the first one already there; TVS_DISABLEDRAGDROP decides what follows. The
 * item is not the selected one, where a press would start a label edit.
 */
static int q81_drag(void)
{
    POINT point;

    q81_focus("hdr");
    q81_caret("hdr");
    probe_phase("tv_drag");
    if (!q81_tv_label(Q81_NONE_B, &point)) {
        q81_answer("noitem", Q81_NONE_B);
        return 1;
    }
    probe_in_watch(Q81_WATCH_MS);
    if (probe_in_press(point.x, point.y, Q81_HOLD_MS)) {
        probe_in_move(point.x + 6, point.y);
        probe_in_move(point.x + 12, point.y + 4);
    }
    return 1;
}

static int q81_drop(void)
{
    probe_phase("tv_drop");
    probe_in_release();
    probe_in_watch_off();
    return 1;
}

static int q81_strip_prep(void)
{
    LVITEMA state;
    int index;

    q81_caret("drop");
    q81_focus("drop");
    probe_in_park();
    probe_phase("prep");
    /* A known picture: three values, the second selected and focused, the tree's caret on 30. */
    probe_quiet++;
    for (index = 0; index < 3; index++) {
        q81_value(index);
    }
    probe_zero(&state, sizeof(state));
    state.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
    state.state = LVIS_SELECTED | LVIS_FOCUSED;
    probe_ask(q81_lv, LVM_SETITEMSTATE, 1, (LPARAM) &state);
    probe_ask(q81_tv, TVM_SELECTITEM, TVGN_CARET, (LPARAM) q81_item(Q81_LEAF_C));
    SetFocus(q81_tv);
    probe_quiet--;
    return 1;
}

/*
 * The tree's left edge (dotted lines and button boxes) a row at a time, the
 * client edges of both controls, the header, and the rows of the list; every
 * label as ink.
 */
static int q81_strips(void)
{
    RECT row;
    HTREEITEM item;
    HTREEITEM caret;
    char name[16];
    int guard;

    probe_phase("strips");
    probe_quiet++;
    UpdateWindow(q81_tv);
    UpdateWindow(q81_lv);
    probe_quiet--;
    q81_caret("strips");
    q81_lv_state("strips");
    q81_crc_edges("tv", q81_tv);
    q81_crc_edges("lv", q81_lv);
    if (q81_lh != NULL && GetWindowRect(q81_lh, &row)) {
        q81_crc("hdr", row.left, row.top, row.right - row.left, row.bottom - row.top);
    }
    caret = q81_tv_next(NULL, TVGN_CARET);
    item = q81_tv_next(NULL, TVGN_FIRSTVISIBLE);
    for (guard = 0; item != NULL && guard < 16; guard++) {
        RECT text;

        if (q81_tv_rect(item, FALSE, &row) && q81_tv_rect(item, TRUE, &text)) {
            q81_name(name, "tr", q81_tv_param(item));
            q81_crc_client(name, q81_tv, 0, row.top, text.left, row.bottom - row.top);
            q81_name(name, "ti", q81_tv_param(item));
            q81_ink(name, q81_tv, &text,
                    GetSysColor(item == caret ? COLOR_HIGHLIGHT : COLOR_WINDOW));
        }
        item = q81_tv_next(item, TVGN_NEXTVISIBLE);
    }
    for (guard = 0; guard < 3; guard++) {
        RECT label;

        if (q81_lv_rect(guard, LVIR_BOUNDS, &row)) {
            q81_name(name, "lr", guard);
            q81_crc_client(name, q81_lv, row.left, row.top, row.right - row.left,
                           row.bottom - row.top);
        }
        if (q81_lv_rect(guard, LVIR_LABEL, &label)) {
            q81_name(name, "li", guard);
            q81_ink(name, q81_lv, &label, GetSysColor(guard == 1 ? COLOR_HIGHLIGHT : COLOR_WINDOW));
        }
    }
    q81_styles("strips");
    return 1;
}

static void q81_count(const char *when)
{
    probe_start("ilc");
    probe_str("when", when);
    probe_s32("n", q81_images != NULL && probe_cc.ImageList_GetImageCount != NULL
                       ? probe_cc.ImageList_GetImageCount(q81_images)
                       : -1);
    probe_end();
}

static int q81_list_kill(void)
{
    probe_phase("lv_kill");
    if (q81_lv != NULL) {
        probe_unsubclass(q81_lv);
        DestroyWindow(q81_lv);
        q81_lv = NULL;
        q81_lh = NULL;
    }
    q81_count("lv_gone");
    return 1;
}

static int q81_tree_kill(void)
{
    probe_phase("tv_kill");
    if (q81_tv != NULL) {
        probe_unsubclass(q81_tv);
        DestroyWindow(q81_tv);
        q81_tv = NULL;
        q81_tt = NULL;
    }
    q81_count("tv_gone");
    if (q81_images != NULL && probe_cc.ImageList_Destroy != NULL) {
        q81_answer("ildestroy", probe_cc.ImageList_Destroy(q81_images));
        q81_images = NULL;
    }
    probe_start("cdn");
    probe_u32("n", q81_custom_count);
    probe_end();
    return 1;
}

static int q81_end(void)
{
    probe_forget_windows(1);
    probe_phase("end_p");
    probe_in_park();
    KillTimer(q81_p, Q81_TIMER);
    probe_env("end");
    DestroyWindow(q81_p);
    return 1;
}

typedef int (*Q81Step)(void);

static const Q81Step q81_steps[] = {
    q81_make,         q81_read,          q81_button_a,         q81_button_b,
    q81_key_inner,    q81_key_e,         q81_toggle,           q81_reset,
    q81_ensure,       q81_sort,          q81_rclick_tree,      q81_enter_tree,
    q81_rclick_list,  q81_enter_list,    q81_list_background,  q81_list_ensure,
    q81_list_set,     q81_list_delete,   q81_header_click,     q81_drag,
    q81_drop,         q81_strip_prep,    q81_strips,           q81_list_kill,
    q81_tree_kill,    q81_end,
};

/*
 * A step never runs inside another: COMCTL32's drag-detect loop dispatches
 * this timer too, and only the next tick may move on.
 */
static void q81_tick(void)
{
    if (q81_busy || q81_step >= sizeof(q81_steps) / sizeof(q81_steps[0])) {
        return;
    }
    q81_busy = 1;
    if (q81_steps[q81_step]()) {
        q81_step++;
    }
    q81_busy = 0;
}

/* ---- procedure and program ------------------------------------------------- */

/* TVN_ITEMEXPANDINGA on an item never opened before: its children go in, as REGEDIT's do. */
static void q81_expanding(const NMTREEVIEWA *tree)
{
    TVITEMA tvi;

    probe_zero(&tvi, sizeof(tvi));
    tvi.mask = TVIF_STATE | TVIF_PARAM | TVIF_HANDLE;
    tvi.hItem = tree->itemNew.hItem;
    tvi.stateMask = 0xFFFF;
    if (!probe_ask(q81_tv, TVM_GETITEMA, 0, (LPARAM) &tvi)) {
        return;
    }
    if ((tvi.state & (TVIS_EXPANDED | TVIS_EXPANDEDONCE)) == 0) {
        q81_add_children((long) tvi.lParam);
    }
}

static BOOL q81_notify(const NMHDR *header, LRESULT *result)
{
    if (header->code == NM_CUSTOMDRAW) {
        *result = CDRF_DODEFAULT;
        return TRUE;
    }
    if (header->code == TVN_ITEMEXPANDINGA && header->hwndFrom == q81_tv) {
        q81_expanding((const NMTREEVIEWA *) header);
        *result = FALSE;
        return TRUE;
    }
    if (header->code == TVN_DELETEITEMA && header->hwndFrom == q81_tv) {
        q81_forget((long) ((const NMTREEVIEWA *) header)->itemOld.lParam);
        *result = 0;
        return TRUE;
    }
    return FALSE;
}

static LRESULT CALLBACK q81_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int custom = message == WM_NOTIFY && lparam != 0 &&
                 ((const NMHDR *) lparam)->code == NM_CUSTOMDRAW;
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118 && !custom;
    LRESULT result = 0;

    if (message == WM_NCCREATE && q81_p == NULL) {
        probe_name_window(window, "p");
    }
    /* Its wParam is the asking control, being made: named before it is printed. */
    if (message == WM_NOTIFYFORMAT && q81_pending != NULL) {
        probe_name_window((HWND) wparam, q81_pending);
        q81_pending = NULL;
    }
    if (custom) {
        q81_custom_count++;
    }
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_NOTIFY) {
            probe_cc_notify(lparam);
        }
    }
    if (message == WM_TIMER && wparam == Q81_TIMER) {
        q81_tick();
        result = 0;
    } else if (message == WM_DESTROY && window == q81_p) {
        PostQuitMessage(0);
        result = 0;
    } else if (message != WM_NOTIFY || lparam == 0 ||
               !q81_notify((const NMHDR *) lparam, &result)) {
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

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q81_started = GetTickCount();
    probe_begin(Q81_ID);
    probe_in_init(Q81_ID);
    q81_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();

    probe_phase("bind");
    probe_cc_bind(NULL);
    if (probe_cc.InitCommonControls != NULL) {
        probe_cc.InitCommonControls();
    }

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q81_proc;
    wc.hInstance = q81_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "W95T_Q81";
    RegisterClassA(&wc);

    probe_phase("create");
    q81_p = CreateWindowExA(0, "W95T_Q81", "Q81", WS_OVERLAPPEDWINDOW, 10, 10, 600, 440, NULL, NULL,
                            q81_instance, NULL);
    probe_phase("show");
    ShowWindow(q81_p, SW_SHOW);
    UpdateWindow(q81_p);
    SetForegroundWindow(q81_p);
    probe_phase("settle");
    SetTimer(q81_p, Q81_TIMER, Q81_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (probe_quiet == 0 && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(probe_cc.module != NULL, "comctl32");
    probe_check(q81_made, "controls");
    probe_check(!IsWindow(q81_p), "closed");
    /* A COMCTL32 loop may hold the step timer up while a button is down: counted, not failed. */
    probe_start("fired");
    probe_u32("n", probe_in_fired());
    probe_end();
    probe_start("time");
    probe_u32("ms", GetTickCount() - q81_started);
    probe_end();
    probe_finish();
}
