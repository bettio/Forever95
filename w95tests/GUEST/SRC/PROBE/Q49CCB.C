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
 * COMCTL32 4.70's image lists, toolbars and tooltips, as Windows 95 OSR2 ships
 * them: what they answer, what they tell their parent, what the system sends
 * them, and how they draw this probe's own pictures.
 *
 * Window p (a WS_OVERLAPPEDWINDOW of class W95T_Q49 at 10,10 600x420) is the
 * parent of everything. COMCTL32 is loaded with LoadLibraryA and called only
 * through probe_cc. Image lists draw into a 24-bit DIB section filled with
 * 008080 before each draw. t1 is CreateToolbarEx's toolbar of the standard
 * images (subclassed; tt1 is the tooltip it makes), ts a toolbar of class
 * W95T_TB, a traced copy of ToolbarWindow32, holding this probe's images and
 * two strings; tt is a tooltip p owns, with a rectangle of p, the static st
 * and later a rectangle whose mouse messages p relays. Trace kinds: S, D, G
 * and R as in every probe. A WM_NOTIFY gets its NMHDR line and CC470's field
 * lines; p answers TTN_NEEDTEXTA with "tip <id>", the control id when idFrom
 * is a window.
 *
 * Left out of the trace because their count follows the clock, not the
 * controls: what COMCTL32's own timers make happen, except for the
 * notifications a tooltip's timer sends p (tooltips and the flat toolbar's
 * leave tracking poll the pointer every 100 ms through WindowFromPoint and
 * WM_NCHITTEST). COMCTL32 4.70 leaves some fields of its notifications unset:
 * TTN_NEEDTEXTA's hinst, a tooltip's NM_CUSTOMDRAW item fields, and
 * TBN_BEGINDRAG/ENDDRAG's button and text. They are cleared before their
 * lines, so no leftover reaches the trace. A WM_NOTIFYFORMAT from a window the
 * probe has no name for shows w=0. Windows 95's own pictures (the standard
 * toolbar images, text) appear only as a CRC or as ink boxes.
 *
 * Lines: il/ilbm/ilbm2 per image list kind; ops/ops2/bk a list's answers;
 * dib; dr/drx a draw's answer before its strip; merge, gi/gib, isz and ld;
 * drag/drag3; tbn/tbb/tbr a toolbar's buttons and rectangles; tbi/tbi2/tbs
 * commands and states; tbm/tbw rows, sizes, rectangles and styles; crc; tsa
 * ts's answers; tip/tip2 a tooltip window against the pointer and tipv its
 * visibility; tdl delays, tcol colours; tadd; te/tgi/tnr/tht tool infos with
 * tx texts, tgt, thtpt; trl the relay's answers; ttcd a tooltip's DrawText
 * flags; nm, CC470's own, with the id named when it is a window; sub whether
 * p's procedure is its own again; watch; ans single answers.
 *
 * Steps, one a tick of 500 ms: bind; image lists of each colour depth, a
 * list's operations, its ILD_ draws and DrawEx, merge, icon, icon size and
 * LoadImage; a drag image over p, hidden, then left; t1 made and read; ts made
 * and read, made flat and list and read again; t1 pressed and released on
 * New, the disabled Cut, Copy twice and Find, and pressed on Open and dragged
 * off; the pointer over a flat button of ts and away; p made narrower; t1's
 * tip; tt's rectangle tip, the static's, an inactive tooltip, a relayed tool;
 * p destroyed. About 28 s.
 */

#include "PROBEPX.H"
#include "CC470.H"

#define Q49_ID "Q49CCB"
#define Q49_TIMER 1
#define Q49_TICK_MS 500
#define Q49_T1_ID 1001
#define Q49_TS_ID 1002
#define Q49_ST_ID 1003
#define Q49_TB_BITMAP 491
#define Q49_T1_COUNT 10
#define Q49_TS_COUNT 4
#define Q49_MAX_BUTTONS 16
#define Q49_HOLD_MS 2500
#define Q49_WATCH_MS 2500
#define Q49_DRAG_WATCH_MS 3500
#define Q49_DIB_W 32
#define Q49_DIB_H 24
#define Q49_TEXT 128
#define Q49_TIP_DELAY 100

/* Newer than the VC++ 2.0 headers. */
#define Q49_WM_SYSTIMER 0x0118
#define Q49_COLOR_INFOBK 24
#ifndef SS_NOTIFY
#define SS_NOTIFY 0x00000100L
#endif

/* NMTTCUSTOMDRAW: a tooltip's custom draw carries its DrawText flags last. */
typedef struct Q49TipDraw
{
    NMCUSTOMDRAW nmcd;
    UINT uDrawFlags;
} Q49TipDraw;

/* Not const, as a program's own arrays are: COMCTL32 never gets read-only memory. */
static TBBUTTON q49_t1_buttons[Q49_T1_COUNT] = {
    {STD_FILENEW, 100, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {STD_FILEOPEN, 101, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {0, 0, 0, TBSTYLE_SEP, {0, 0}, 0, -1},
    {STD_CUT, 102, 0, TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {STD_COPY, 103, TBSTATE_ENABLED, TBSTYLE_CHECK, {0, 0}, 0, -1},
    {STD_PASTE, 104, TBSTATE_ENABLED | TBSTATE_HIDDEN, TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {0, 0, 0, TBSTYLE_SEP, {0, 0}, 0, -1},
    {STD_FIND, 105, TBSTATE_ENABLED, TBSTYLE_CHECKGROUP, {0, 0}, 0, -1},
    {STD_REPLACE, 106, TBSTATE_ENABLED | TBSTATE_CHECKED, TBSTYLE_CHECKGROUP, {0, 0}, 0, -1},
    {STD_PRINT, 107, TBSTATE_ENABLED | TBSTATE_INDETERMINATE, TBSTYLE_BUTTON, {0, 0}, 0, -1},
};

static TBBUTTON q49_ts_buttons[Q49_TS_COUNT] = {
    {0, 200, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {1, 201, TBSTATE_ENABLED, TBSTYLE_CHECK, {0, 0}, 0, 1},
    {2, 202, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, -1},
    {3, 203, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, -1},
};

static const UINT q49_commands[9] = {100, 101, 102, 103, 104, 105, 106, 107, 999};
static const char *const q49_command_keys[9] = {"c100", "c101", "c102", "c103", "c104",
                                                "c105", "c106", "c107", "c999"};

static HINSTANCE q49_instance;
static HWND q49_p;
static HWND q49_t1;
static HWND q49_tt1;
static HWND q49_ts;
static HWND q49_tt;
static HWND q49_st;
static DWORD q49_step;
static int q49_bound;
static int q49_relay;
static int q49_dragging;
static LONG q49_tip_quiet;
static HIMAGELIST q49_list;
static HIMAGELIST q49_drag_list;
static HDC q49_mem;
static HBITMAP q49_dib;
static HGDIOBJ q49_dib_old;
static HBRUSH q49_teal;
static char q49_text[Q49_TEXT];
static TOOLINFOA q49_info;
static TTHITTESTINFOA q49_hit;

static LRESULT CALLBACK q49_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/* ---- helpers --------------------------------------------------------------- */

static void q49_ans(const char *name, long value)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", value);
    probe_end();
}

static int q49_known(HWND window)
{
    return window != NULL && (window == q49_p || window == q49_t1 || window == q49_tt1 ||
                              window == q49_ts || window == q49_tt || window == q49_st);
}

/* Each phase names only the windows alive in it; p keeps the first name. */
static void q49_name_all(void)
{
    probe_forget_windows(1);
    if (q49_t1 != NULL) {
        probe_name_window(q49_t1, "t1");
    }
    if (q49_tt1 != NULL) {
        probe_name_window(q49_tt1, "tt1");
    }
    if (q49_ts != NULL) {
        probe_name_window(q49_ts, "ts");
    }
    if (q49_tt != NULL) {
        probe_name_window(q49_tt, "tt");
    }
    if (q49_st != NULL) {
        probe_name_window(q49_st, "st");
    }
}

static int q49_class_is(HWND window, const char *name)
{
    char text[32];

    text[0] = '\0';
    if (window != NULL) {
        GetClassNameA(window, text, sizeof(text));
    }
    return text[0] != '\0' && lstrcmpiA(text, name) == 0;
}

/*
 * A control that asks p something while it is being made has no name yet:
 * it gets its class's here, so its handle never reaches a line.
 */
static void q49_adopt(HWND window)
{
    if (window == NULL || q49_known(window)) {
        return;
    }
    if (q49_t1 == NULL && q49_class_is(window, TOOLBARCLASSNAMEA)) {
        q49_t1 = window;
        probe_name_window(window, "t1");
    } else if (q49_ts == NULL && q49_class_is(window, "W95T_TB")) {
        q49_ts = window;
        probe_name_window(window, "ts");
    } else if (q49_st == NULL && q49_class_is(window, "Static")) {
        q49_st = window;
        probe_name_window(window, "st");
    }
}

static HBITMAP q49_load(const char *name)
{
    return LoadBitmapA(q49_instance, name);
}

/* One 16x16 cell of a strip as a bitmap of its own, for ImageList_Replace. */
static HBITMAP q49_cell(const char *name, int index, int mono)
{
    HDC screen = GetDC(NULL);
    HDC from = CreateCompatibleDC(screen);
    HDC to = CreateCompatibleDC(screen);
    HBITMAP strip = q49_load(name);
    HBITMAP cell = mono ? CreateBitmap(16, 16, 1, 1, NULL) : CreateCompatibleBitmap(screen, 16, 16);

    if (from != NULL && to != NULL && strip != NULL && cell != NULL) {
        HGDIOBJ old_from = SelectObject(from, strip);
        HGDIOBJ old_to = SelectObject(to, cell);

        BitBlt(to, 0, 0, 16, 16, from, index * 16, 0, SRCCOPY);
        SelectObject(from, old_from);
        SelectObject(to, old_to);
    }
    if (strip != NULL) {
        DeleteObject(strip);
    }
    if (from != NULL) {
        DeleteDC(from);
    }
    if (to != NULL) {
        DeleteDC(to);
    }
    ReleaseDC(NULL, screen);
    return cell;
}

static HBITMAP q49_dib_new(HDC dc, long width, long height, void **bits)
{
    BITMAPINFO info;

    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    *bits = NULL;
    return CreateDIBSection(dc, &info, DIB_RGB_COLORS, bits, NULL, 0);
}

static int q49_drawable(void)
{
    return q49_mem != NULL && q49_dib != NULL && q49_dib_old != NULL && q49_teal != NULL;
}

static void q49_fill(void)
{
    RECT rect;

    SetRect(&rect, 0, 0, Q49_DIB_W, Q49_DIB_H);
    FillRect(q49_mem, &rect, q49_teal);
}

static void q49_describe(BITMAP *bitmap, HBITMAP handle)
{
    probe_zero(bitmap, sizeof(*bitmap));
    if (handle != NULL) {
        GetObjectA(handle, sizeof(*bitmap), bitmap);
    }
}

/* ---- steps: bind and image lists ------------------------------------------------ */

static int q49_bind(void)
{
    int missing;

    probe_phase("bind");
    missing = probe_cc_bind(NULL);
    q49_bound = missing >= 0 && probe_cc.InitCommonControls != NULL &&
                probe_cc.CreateToolbarEx != NULL && probe_cc.ImageList_Create != NULL &&
                probe_cc.ImageList_Destroy != NULL && probe_cc.ImageList_GetImageCount != NULL &&
                probe_cc.ImageList_Add != NULL && probe_cc.ImageList_AddMasked != NULL &&
                probe_cc.ImageList_ReplaceIcon != NULL && probe_cc.ImageList_Replace != NULL &&
                probe_cc.ImageList_Remove != NULL && probe_cc.ImageList_SetBkColor != NULL &&
                probe_cc.ImageList_GetBkColor != NULL &&
                probe_cc.ImageList_SetOverlayImage != NULL &&
                probe_cc.ImageList_Draw != NULL && probe_cc.ImageList_DrawEx != NULL &&
                probe_cc.ImageList_GetIcon != NULL && probe_cc.ImageList_LoadImageA != NULL &&
                probe_cc.ImageList_GetIconSize != NULL && probe_cc.ImageList_SetIconSize != NULL &&
                probe_cc.ImageList_GetImageInfo != NULL && probe_cc.ImageList_Merge != NULL &&
                probe_cc.ImageList_BeginDrag != NULL && probe_cc.ImageList_EndDrag != NULL &&
                probe_cc.ImageList_DragEnter != NULL && probe_cc.ImageList_DragLeave != NULL &&
                probe_cc.ImageList_DragMove != NULL && probe_cc.ImageList_DragShowNolock != NULL;
    if (q49_bound) {
        probe_cc.InitCommonControls();
    }
    q49_ans("bound", q49_bound);
    return 1;
}

static void q49_kind(UINT flags)
{
    HIMAGELIST list = probe_cc.ImageList_Create(16, 16, flags, 4, 4);
    HBITMAP image = q49_load("Q49B");
    HBITMAP mask = q49_load("Q49M");
    IMAGEINFO info;
    BITMAP picture;
    BITMAP bits;
    int added = -2;
    int count = -1;
    int cx = 0;
    int cy = 0;
    BOOL ok = FALSE;
    BOOL destroyed = FALSE;

    probe_zero(&info, sizeof(info));
    if (list != NULL) {
        added = probe_cc.ImageList_Add(list, image, mask);
        count = probe_cc.ImageList_GetImageCount(list);
        probe_cc.ImageList_GetIconSize(list, &cx, &cy);
        ok = probe_cc.ImageList_GetImageInfo(list, 0, &info);
    }
    /* The list's own bitmaps are read before it goes. */
    q49_describe(&picture, ok ? info.hbmImage : NULL);
    q49_describe(&bits, ok ? info.hbmMask : NULL);
    if (list != NULL) {
        destroyed = probe_cc.ImageList_Destroy(list);
    }
    if (image != NULL) {
        DeleteObject(image);
    }
    if (mask != NULL) {
        DeleteObject(mask);
    }
    probe_start("il");
    probe_hex("f", flags);
    probe_set("h", list);
    probe_s32("add", added);
    probe_s32("n", count);
    probe_point("sz", cx, cy);
    probe_s32("del", destroyed);
    probe_end();
    probe_start("ilbm");
    probe_hex("f", flags);
    probe_s32("ok", ok);
    probe_rect("rc", &info.rcImage);
    probe_point("img", picture.bmWidth, picture.bmHeight);
    probe_u32("ip", picture.bmPlanes);
    probe_u32("ib", picture.bmBitsPixel);
    probe_set("ix", picture.bmBits);
    probe_end();
    probe_start("ilbm2");
    probe_hex("f", flags);
    probe_set("m", ok ? info.hbmMask : NULL);
    probe_point("msk", bits.bmWidth, bits.bmHeight);
    probe_u32("mp", bits.bmPlanes);
    probe_u32("mb", bits.bmBitsPixel);
    probe_set("mx", bits.bmBits);
    probe_end();
}

static int q49_il_kinds(void)
{
    static const UINT kinds[8] = {
        ILC_COLOR,
        ILC_COLOR | ILC_MASK,
        ILC_COLOR4 | ILC_MASK,
        ILC_COLOR8 | ILC_MASK,
        ILC_COLOR16 | ILC_MASK,
        ILC_COLOR24 | ILC_MASK,
        ILC_COLOR32 | ILC_MASK,
        ILC_COLORDDB | ILC_MASK,
    };
    DWORD index;

    probe_phase("ilist");
    q49_name_all();
    for (index = 0; index < 8; index++) {
        q49_kind(kinds[index]);
    }
    return 1;
}

/*
 * One list for every operation. Its images afterwards: 0 square, 1 triangle,
 * 2 diamond, 3 cross, 4 checker (Replace), 5 bars, 6 checker, 7-14 the eight
 * shapes again (AddMasked), 15 the icon.
 */
static int q49_il_ops(void)
{
    HBITMAP image;
    HBITMAP mask;
    HBITMAP masked;
    HBITMAP cell;
    HBITMAP cell_mask;
    HICON icon;
    int added;
    int count_added;
    int added_masked;
    int count_masked;
    int icon_index;
    int count_icon;
    BOOL replaced;
    BOOL removed;
    int count_removed;
    COLORREF set_none;
    COLORREF get_none;
    COLORREF set_navy;
    COLORREF get_navy;
    BOOL overlay;

    probe_phase("ilops");
    q49_list = probe_cc.ImageList_Create(16, 16, ILC_COLOR | ILC_MASK, 4, 4);
    if (q49_list == NULL) {
        q49_ans("create", 0);
        return 1;
    }
    image = q49_load("Q49B");
    mask = q49_load("Q49M");
    added = probe_cc.ImageList_Add(q49_list, image, mask);
    count_added = probe_cc.ImageList_GetImageCount(q49_list);
    /* AddMasked blackens its source's key colour, so it gets a copy of its own. */
    masked = q49_load("Q49B");
    added_masked = probe_cc.ImageList_AddMasked(q49_list, masked, RGB(255, 0, 255));
    count_masked = probe_cc.ImageList_GetImageCount(q49_list);
    icon = (HICON) LoadImageA(q49_instance, "Q49I", IMAGE_ICON, 16, 16, 0);
    icon_index = probe_cc.ImageList_ReplaceIcon(q49_list, -1, icon);
    count_icon = probe_cc.ImageList_GetImageCount(q49_list);
    cell = q49_cell("Q49B", 7, 0);
    cell_mask = q49_cell("Q49M", 7, 1);
    replaced = probe_cc.ImageList_Replace(q49_list, 5, cell, cell_mask);
    removed = probe_cc.ImageList_Remove(q49_list, 1);
    count_removed = probe_cc.ImageList_GetImageCount(q49_list);
    set_none = probe_cc.ImageList_SetBkColor(q49_list, CLR_NONE);
    get_none = probe_cc.ImageList_GetBkColor(q49_list);
    set_navy = probe_cc.ImageList_SetBkColor(q49_list, RGB(0, 0, 128));
    get_navy = probe_cc.ImageList_GetBkColor(q49_list);
    overlay = probe_cc.ImageList_SetOverlayImage(q49_list, 4, 1);
    if (image != NULL) {
        DeleteObject(image);
    }
    if (mask != NULL) {
        DeleteObject(mask);
    }
    if (masked != NULL) {
        DeleteObject(masked);
    }
    if (cell != NULL) {
        DeleteObject(cell);
    }
    if (cell_mask != NULL) {
        DeleteObject(cell_mask);
    }
    if (icon != NULL) {
        DestroyIcon(icon);
    }
    probe_start("ops");
    probe_s32("add", added);
    probe_s32("n", count_added);
    probe_s32("am", added_masked);
    probe_s32("n2", count_masked);
    probe_set("ico", icon);
    probe_s32("ri", icon_index);
    probe_s32("n3", count_icon);
    probe_end();
    probe_start("ops2");
    probe_s32("rep", replaced);
    probe_s32("rem", removed);
    probe_s32("n4", count_removed);
    probe_s32("ov", overlay);
    probe_end();
    probe_start("bk");
    probe_hex("s1", set_none);
    probe_hex("g1", get_none);
    probe_hex("s2", set_navy);
    probe_hex("g2", get_navy);
    probe_end();
    return 1;
}

static void q49_draw(const char *name, int index, UINT style)
{
    BOOL drawn;

    q49_fill();
    drawn = probe_cc.ImageList_Draw(q49_list, index, q49_mem, 0, 0, style);
    probe_start("dr");
    probe_str("f", name);
    probe_s32("i", index);
    probe_hex("st", style);
    probe_s32("r", drawn);
    probe_end();
    probe_px_dc(name, q49_mem, 0, 0, 16, 16);
}

static void q49_draw_ex(const char *name, int size, COLORREF back, COLORREF fore, UINT style)
{
    BOOL drawn;

    q49_fill();
    drawn = probe_cc.ImageList_DrawEx(q49_list, 2, q49_mem, 0, 0, size, size, back, fore, style);
    probe_start("drx");
    probe_str("f", name);
    probe_s32("r", drawn);
    probe_hex("bk", back);
    probe_hex("fg", fore);
    probe_hex("st", style);
    probe_end();
    probe_px_dc(name, q49_mem, 0, 0, size != 0 ? size : 16, size != 0 ? size : 16);
}

static int q49_il_draw(void)
{
    HDC screen = GetDC(NULL);
    void *bits = NULL;

    probe_phase("ildraw");
    q49_mem = CreateCompatibleDC(screen);
    q49_dib = q49_dib_new(screen, Q49_DIB_W, Q49_DIB_H, &bits);
    ReleaseDC(NULL, screen);
    q49_teal = CreateSolidBrush(RGB(0, 128, 128));
    if (q49_mem != NULL && q49_dib != NULL) {
        q49_dib_old = SelectObject(q49_mem, q49_dib);
    }
    probe_start("dib");
    probe_set("dc", q49_mem);
    probe_set("bm", q49_dib);
    probe_set("bits", bits);
    probe_end();
    if (!q49_drawable() || q49_list == NULL) {
        return 1;
    }
    q49_draw("nrm", 2, ILD_NORMAL);
    q49_draw("trn", 2, ILD_TRANSPARENT);
    q49_draw("msk", 2, ILD_MASK);
    q49_draw("b25", 2, ILD_BLEND25);
    q49_draw("b50", 2, ILD_BLEND50);
    q49_draw("sel", 2, ILD_TRANSPARENT | ILD_SELECTED);
    q49_draw("foc", 2, ILD_TRANSPARENT | ILD_FOCUS);
    q49_draw("ovl", 2, ILD_TRANSPARENT | INDEXTOOVERLAYMASK(1));
    q49_draw("am", 10, ILD_TRANSPARENT);
    q49_draw("rp", 4, ILD_TRANSPARENT);
    q49_draw("ri", 15, ILD_TRANSPARENT);
    return 1;
}

static int q49_il_draw_ex(void)
{
    probe_phase("ildrawx");
    if (!q49_drawable() || q49_list == NULL) {
        return 1;
    }
    q49_draw_ex("xnone", 0, CLR_NONE, CLR_DEFAULT, ILD_NORMAL);
    q49_draw_ex("xdef", 0, CLR_DEFAULT, CLR_DEFAULT, ILD_NORMAL);
    q49_draw_ex("xyel", 0, RGB(255, 255, 0), CLR_DEFAULT, ILD_NORMAL);
    q49_draw_ex("xgrn", 0, CLR_NONE, RGB(0, 255, 0), ILD_BLEND50);
    q49_draw_ex("xb25", 0, CLR_DEFAULT, CLR_DEFAULT, ILD_BLEND25);
    q49_draw_ex("x24", 24, CLR_NONE, CLR_DEFAULT, ILD_NORMAL);
    return 1;
}

static void q49_merge(void)
{
    HIMAGELIST merged = probe_cc.ImageList_Merge(q49_list, 0, q49_list, 4, 2, 2);
    int cx = 0;
    int cy = 0;
    int count = -1;
    BOOL drawn = FALSE;
    BOOL destroyed = FALSE;

    if (merged != NULL) {
        probe_cc.ImageList_GetIconSize(merged, &cx, &cy);
        count = probe_cc.ImageList_GetImageCount(merged);
    }
    q49_fill();
    if (merged != NULL) {
        drawn = probe_cc.ImageList_Draw(merged, 0, q49_mem, 0, 0, ILD_TRANSPARENT);
        destroyed = probe_cc.ImageList_Destroy(merged);
    }
    probe_start("merge");
    probe_set("h", merged);
    probe_point("sz", cx, cy);
    probe_s32("n", count);
    probe_s32("r", drawn);
    probe_s32("del", destroyed);
    probe_end();
    probe_px_dc("merge", q49_mem, 0, 0, 20, 20);
}

static void q49_get_icon(void)
{
    HICON icon = probe_cc.ImageList_GetIcon(q49_list, 0, ILD_NORMAL);
    ICONINFO info;
    BITMAP colour;
    BITMAP mask;
    BOOL ok = FALSE;
    BOOL drawn = FALSE;

    probe_zero(&info, sizeof(info));
    if (icon != NULL) {
        ok = GetIconInfo(icon, &info);
    }
    q49_describe(&colour, ok ? info.hbmColor : NULL);
    q49_describe(&mask, ok ? info.hbmMask : NULL);
    q49_fill();
    if (icon != NULL) {
        drawn = DrawIconEx(q49_mem, 0, 0, icon, 16, 16, 0, NULL, DI_NORMAL);
    }
    probe_start("gi");
    probe_set("icon", icon);
    probe_s32("ok", ok);
    probe_s32("fi", ok ? info.fIcon : 0);
    probe_point("hot", (long) info.xHotspot, (long) info.yHotspot);
    probe_s32("r", drawn);
    probe_end();
    probe_start("gib");
    probe_point("col", colour.bmWidth, colour.bmHeight);
    probe_u32("cp", colour.bmPlanes);
    probe_u32("cb", colour.bmBitsPixel);
    probe_point("msk", mask.bmWidth, mask.bmHeight);
    probe_u32("mp", mask.bmPlanes);
    probe_u32("mb", mask.bmBitsPixel);
    probe_end();
    probe_px_dc("icon", q49_mem, 0, 0, 16, 16);
    if (ok && info.hbmColor != NULL) {
        DeleteObject(info.hbmColor);
    }
    if (ok && info.hbmMask != NULL) {
        DeleteObject(info.hbmMask);
    }
    if (icon != NULL) {
        DestroyIcon(icon);
    }
}

static void q49_icon_size(void)
{
    BOOL set = probe_cc.ImageList_SetIconSize(q49_list, 20, 20);
    int count = probe_cc.ImageList_GetImageCount(q49_list);
    int cx = 0;
    int cy = 0;
    BOOL destroyed;

    probe_cc.ImageList_GetIconSize(q49_list, &cx, &cy);
    destroyed = probe_cc.ImageList_Destroy(q49_list);
    q49_list = NULL;
    probe_start("isz");
    probe_s32("r", set);
    probe_s32("n", count);
    probe_point("sz", cx, cy);
    probe_s32("del", destroyed);
    probe_end();
}

static void q49_load_list(const char *name, COLORREF key)
{
    HIMAGELIST list =
        probe_cc.ImageList_LoadImageA(q49_instance, "Q49B", 16, 0, key, IMAGE_BITMAP, 0);
    int count = -1;
    int cx = 0;
    int cy = 0;
    BOOL drawn = FALSE;
    BOOL destroyed = FALSE;
    int drawable = q49_drawable();

    if (list != NULL) {
        count = probe_cc.ImageList_GetImageCount(list);
        probe_cc.ImageList_GetIconSize(list, &cx, &cy);
    }
    if (drawable) {
        q49_fill();
        if (list != NULL) {
            drawn = probe_cc.ImageList_Draw(list, 1, q49_mem, 0, 0, ILD_TRANSPARENT);
        }
    }
    if (list != NULL) {
        destroyed = probe_cc.ImageList_Destroy(list);
    }
    probe_start("ld");
    probe_str("f", name);
    probe_set("h", list);
    probe_hex("key", key);
    probe_s32("n", count);
    probe_point("sz", cx, cy);
    probe_s32("r", drawn);
    probe_s32("del", destroyed);
    probe_end();
    if (drawable) {
        probe_px_dc(name, q49_mem, 0, 0, 16, 16);
    }
}

static int q49_il_more(void)
{
    probe_phase("ilmore");
    if (q49_list != NULL && q49_drawable()) {
        q49_merge();
        q49_get_icon();
    }
    if (q49_list != NULL) {
        q49_icon_size();
    }
    q49_load_list("ld1", CLR_DEFAULT);
    q49_load_list("ld2", RGB(255, 0, 255));
    if (q49_mem != NULL && q49_dib_old != NULL) {
        SelectObject(q49_mem, q49_dib_old);
    }
    if (q49_dib != NULL) {
        DeleteObject(q49_dib);
    }
    if (q49_mem != NULL) {
        DeleteDC(q49_mem);
    }
    if (q49_teal != NULL) {
        DeleteObject(q49_teal);
    }
    q49_mem = NULL;
    q49_dib = NULL;
    q49_dib_old = NULL;
    q49_teal = NULL;
    return 1;
}

/* ---- steps: a drag image over p ----------------------------------------------------- */

/* DragEnter and DragMove take window coordinates: the image's corner is the
 * point less the hot spot, so 200,180 puts it at 192,172 of p's window. */
static int q49_drag_enter(void)
{
    HBITMAP image = q49_load("Q49B");
    HBITMAP mask = q49_load("Q49M");
    int added = -2;
    BOOL entered = FALSE;
    BOOL moved = FALSE;
    BOOL moved_again = FALSE;

    probe_phase("drag");
    q49_name_all();
    q49_drag_list = probe_cc.ImageList_Create(16, 16, ILC_COLOR | ILC_MASK, 8, 4);
    if (q49_drag_list != NULL) {
        added = probe_cc.ImageList_Add(q49_drag_list, image, mask);
        q49_dragging = probe_cc.ImageList_BeginDrag(q49_drag_list, 2, 8, 8);
    }
    if (q49_dragging) {
        entered = probe_cc.ImageList_DragEnter(q49_p, 120, 150);
        moved = probe_cc.ImageList_DragMove(160, 170);
        moved_again = probe_cc.ImageList_DragMove(200, 180);
    }
    if (image != NULL) {
        DeleteObject(image);
    }
    if (mask != NULL) {
        DeleteObject(mask);
    }
    probe_start("drag");
    probe_s32("add", added);
    probe_s32("begin", q49_dragging);
    probe_s32("enter", entered);
    probe_s32("m1", moved);
    probe_s32("m2", moved_again);
    probe_end();
    return 1;
}

static int q49_drag_show(void)
{
    RECT rect;
    BOOL hidden = FALSE;

    GetWindowRect(q49_p, &rect);
    probe_px_screen("dshow", rect.left + 190, rect.top + 170, 20, 20);
    if (q49_dragging) {
        hidden = probe_cc.ImageList_DragShowNolock(FALSE);
    }
    probe_px_screen("dhide", rect.left + 190, rect.top + 170, 20, 20);
    q49_ans("shownolock", hidden);
    return 1;
}

static int q49_drag_leave(void)
{
    BOOL left = FALSE;
    BOOL destroyed = FALSE;

    if (q49_dragging) {
        left = probe_cc.ImageList_DragLeave(q49_p);
        probe_cc.ImageList_EndDrag();
        q49_dragging = 0;
    }
    if (q49_drag_list != NULL) {
        destroyed = probe_cc.ImageList_Destroy(q49_drag_list);
        q49_drag_list = NULL;
    }
    probe_start("drag3");
    probe_s32("leave", left);
    probe_s32("del", destroyed);
    probe_end();
    return 1;
}

/* ---- toolbar helpers ------------------------------------------------------------- */

static void q49_buttons(const char *name, HWND bar)
{
    int count;
    int index;

    if (bar == NULL) {
        return;
    }
    count = (int) probe_ask(bar, TB_BUTTONCOUNT, 0, 0);
    probe_start("tbn");
    probe_str("f", name);
    probe_s32("n", count);
    probe_end();
    for (index = 0; index < count && index < Q49_MAX_BUTTONS; index++) {
        TBBUTTON button;
        RECT rect;
        LRESULT got;
        LRESULT placed;

        probe_zero(&button, sizeof(button));
        probe_zero(&rect, sizeof(rect));
        got = probe_ask(bar, TB_GETBUTTON, (WPARAM) index, (LPARAM) &button);
        placed = probe_ask(bar, TB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
        probe_start("tbb");
        probe_str("f", name);
        probe_s32("i", index);
        probe_s32("ok", (long) got);
        probe_s32("bmp", button.iBitmap);
        probe_s32("cmd", button.idCommand);
        probe_u32("st", button.fsState);
        probe_u32("sty", button.fsStyle);
        probe_hex("data", button.dwData);
        probe_s32("str", button.iString);
        probe_end();
        probe_start("tbr");
        probe_str("f", name);
        probe_s32("i", index);
        probe_s32("ok", (long) placed);
        probe_rect("rc", &rect);
        probe_end();
    }
}

/* Where a toolbar is in p's client, its client size and its style. */
static void q49_window_line(const char *name, HWND window)
{
    RECT rect;
    RECT client;
    DWORD style = 0;

    probe_zero(&rect, sizeof(rect));
    probe_zero(&client, sizeof(client));
    if (window != NULL) {
        GetWindowRect(window, &rect);
        MapWindowPoints(NULL, q49_p, (POINT *) &rect, 2);
        GetClientRect(window, &client);
        style = (DWORD) GetWindowLongA(window, GWL_STYLE);
    }
    probe_start("tbw");
    probe_str("f", name);
    probe_rect("rc", &rect);
    probe_point("cl", client.right, client.bottom);
    probe_hex("sty", style);
    probe_end();
}

static void q49_state(UINT command)
{
    long state;
    long enabled;
    long checked;
    long pressed;
    long hidden;
    long indeterminate;

    if (q49_t1 == NULL) {
        return;
    }
    state = (long) probe_ask(q49_t1, TB_GETSTATE, command, 0);
    enabled = (long) probe_ask(q49_t1, TB_ISBUTTONENABLED, command, 0);
    checked = (long) probe_ask(q49_t1, TB_ISBUTTONCHECKED, command, 0);
    pressed = (long) probe_ask(q49_t1, TB_ISBUTTONPRESSED, command, 0);
    hidden = (long) probe_ask(q49_t1, TB_ISBUTTONHIDDEN, command, 0);
    indeterminate = (long) probe_ask(q49_t1, TB_ISBUTTONINDETERMINATE, command, 0);
    probe_start("tbs");
    probe_u32("c", command);
    probe_s32("st", state);
    probe_s32("en", enabled);
    probe_s32("ch", checked);
    probe_s32("pr", pressed);
    probe_s32("hi", hidden);
    probe_s32("in", indeterminate);
    probe_end();
}

/* Two lines, so that nine answers of any size fit. */
static void q49_commands_line(void)
{
    long found[9];
    DWORD index;

    for (index = 0; index < 9; index++) {
        found[index] = (long) probe_ask(q49_t1, TB_COMMANDTOINDEX, q49_commands[index], 0);
    }
    probe_start("tbi");
    for (index = 0; index < 5; index++) {
        probe_s32(q49_command_keys[index], found[index]);
    }
    probe_end();
    probe_start("tbi2");
    for (index = 5; index < 9; index++) {
        probe_s32(q49_command_keys[index], found[index]);
    }
    probe_end();
}

/*
 * The CRC of a window's client as a 24-bit top-down DIB, rows padded to four
 * bytes: t1 shows Windows 95's standard images, which no strip may copy.
 */
static void q49_crc(const char *name, HWND window)
{
    RECT client;
    DWORD crc = 0;

    probe_zero(&client, sizeof(client));
    if (window != NULL) {
        GetClientRect(window, &client);
    }
    if (window != NULL && client.right > 0 && client.bottom > 0) {
        HDC dc = GetDC(window);
        HDC mem = CreateCompatibleDC(dc);
        void *bits = NULL;
        HBITMAP dib = q49_dib_new(dc, client.right, client.bottom, &bits);

        if (mem != NULL && dib != NULL && bits != NULL) {
            HGDIOBJ old = SelectObject(mem, dib);
            DWORD stride = ((DWORD) client.right * 3 + 3) & ~(DWORD) 3;

            BitBlt(mem, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
            crc = probe_crc32(0, bits, stride * (DWORD) client.bottom);
            SelectObject(mem, old);
        }
        if (dib != NULL) {
            DeleteObject(dib);
        }
        if (mem != NULL) {
            DeleteDC(mem);
        }
        ReleaseDC(window, dc);
    }
    probe_start("crc");
    probe_str("f", name);
    probe_point("sz", client.right, client.bottom);
    probe_hex("crc", crc);
    probe_end();
}

/* A button's centre, or a point 3 pixels in from its top right corner: the
 * arrow pointer hangs down and right of its point, off the rows a strip reads. */
static int q49_button_point(HWND bar, int index, int corner, POINT *point)
{
    RECT rect;

    point->x = 0;
    point->y = 0;
    if (bar == NULL) {
        return 0;
    }
    probe_zero(&rect, sizeof(rect));
    probe_ask(bar, TB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
    if (corner) {
        point->x = rect.right - 3;
        point->y = rect.top + 3;
    } else {
        point->x = (rect.left + rect.right) / 2;
        point->y = (rect.top + rect.bottom) / 2;
    }
    ClientToScreen(bar, point);
    return rect.right > rect.left && rect.bottom > rect.top;
}

/* A button's two top and two bottom rows: its edges, never its picture. */
static void q49_rows(const char *prefix, HWND bar, int index)
{
    RECT rect;
    char name[8];
    DWORD length = 0;
    long width;

    if (bar == NULL) {
        return;
    }
    probe_zero(&rect, sizeof(rect));
    probe_ask(bar, TB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
    width = rect.right - rect.left;
    while (prefix[length] != '\0' && length < 5) {
        name[length] = prefix[length];
        length++;
    }
    name[length + 1] = '\0';
    name[length] = 't';
    probe_px_client(name, bar, rect.left, rect.top, width, 2);
    name[length] = 'b';
    probe_px_client(name, bar, rect.left, rect.bottom - 2, width, 2);
}

/*
 * ts's buttons: the edges of the two with text and ink boxes of their
 * insides, since text is the font's; the two without text whole, since
 * their pictures are this probe's.
 */
static void q49_ts_strips(char round)
{
    HDC screen;
    char name[6];
    int index;

    if (q49_ts == NULL) {
        return;
    }
    screen = GetDC(NULL);
    name[0] = 't';
    name[1] = round;
    name[4] = '\0';
    for (index = 0; index < Q49_TS_COUNT; index++) {
        RECT rect;
        RECT inner;

        probe_zero(&rect, sizeof(rect));
        probe_ask(q49_ts, TB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
        name[2] = (char) ('0' + index);
        if (index >= 2) {
            name[3] = 'a';
            probe_px_client(name, q49_ts, rect.left, rect.top, rect.right - rect.left,
                            rect.bottom - rect.top);
            continue;
        }
        name[3] = '\0';
        q49_rows(name, q49_ts, index);
        inner.left = rect.left + 2;
        inner.top = rect.top + 2;
        inner.right = rect.right - 2;
        inner.bottom = rect.bottom - 2;
        MapWindowPoints(q49_ts, NULL, (POINT *) &inner, 2);
        name[3] = 'i';
        probe_px_ink(name, screen, &inner, GetSysColor(COLOR_BTNFACE));
    }
    ReleaseDC(NULL, screen);
}

/* ---- steps: the standard toolbar t1 and the traced toolbar ts ----------------------- */

static int q49_tb_make(void)
{
    probe_phase("tbmake");
    q49_name_all();
    q49_t1 = probe_cc.CreateToolbarEx(q49_p, WS_CHILD | WS_VISIBLE | TBSTYLE_TOOLTIPS | CCS_TOP,
                                      Q49_T1_ID, 15, HINST_COMMCTRL, IDB_STD_SMALL_COLOR,
                                      q49_t1_buttons, Q49_T1_COUNT, 0, 0, 16, 15,
                                      sizeof(TBBUTTON));
    if (q49_t1 == NULL) {
        q49_ans("t1", 0);
        return 1;
    }
    probe_subclass(q49_t1, "t1");
    q49_tt1 = (HWND) probe_ask(q49_t1, TB_GETTOOLTIPS, 0, 0);
    if (q49_tt1 != NULL) {
        probe_name_window(q49_tt1, "tt1");
        /* Inactive until its own phase: no tip may race the presses. */
        probe_ask(q49_tt1, TTM_ACTIVATE, FALSE, 0);
    }
    SendMessageA(q49_t1, TB_AUTOSIZE, 0, 0);
    UpdateWindow(q49_t1);
    return 1;
}

static int q49_tb_read(void)
{
    RECT rect;
    RECT client;
    RECT separator;
    LRESULT rows;
    LRESULT size;
    HWND tips;
    DWORD index;

    probe_phase("tbread");
    probe_in_park();
    if (q49_t1 == NULL) {
        return 1;
    }
    q49_buttons("t1", q49_t1);
    q49_commands_line();
    for (index = 0; index < 8; index++) {
        q49_state(q49_commands[index]);
    }
    rows = probe_ask(q49_t1, TB_GETROWS, 0, 0);
    size = probe_ask(q49_t1, TB_GETBUTTONSIZE, 0, 0);
    tips = (HWND) probe_ask(q49_t1, TB_GETTOOLTIPS, 0, 0);
    probe_start("tbm");
    probe_s32("rows", (long) rows);
    probe_point("bsz", (long) LOWORD(size), (long) HIWORD(size));
    probe_window("tips", tips);
    probe_end();
    q49_window_line("t1", q49_t1);
    q49_crc("t1", q49_t1);
    /* The divider, wherever it is drawn, and a separator: edges and fills only. */
    GetWindowRect(q49_t1, &rect);
    GetClientRect(q49_t1, &client);
    probe_px_screen("t1top", rect.left, rect.top, rect.right - rect.left, 2);
    probe_px_client("t1bot", q49_t1, 0, client.bottom - 2, client.right, 2);
    probe_zero(&separator, sizeof(separator));
    probe_ask(q49_t1, TB_GETITEMRECT, 2, (LPARAM) &separator);
    probe_px_client("t1sep", q49_t1, separator.left, 0, separator.right - separator.left,
                    client.bottom);
    return 1;
}

static int q49_ts_make(void)
{
    TBADDBITMAP add;
    LRESULT size;
    LRESULT bitmap;
    LRESULT strings;
    LRESULT buttons;

    probe_phase("tsmake");
    if (!probe_cc_superclass(TOOLBARCLASSNAMEA, "W95T_TB", "ts")) {
        q49_ans("super", 0);
        return 1;
    }
    q49_ts = CreateWindowExA(0, "W95T_TB", NULL,
                             WS_CHILD | WS_VISIBLE | CCS_NOPARENTALIGN | CCS_NORESIZE, 10, 200,
                             400, 40, q49_p, (HMENU) Q49_TS_ID, q49_instance, NULL);
    if (q49_ts == NULL) {
        q49_ans("ts", 0);
        return 1;
    }
    size = SendMessageA(q49_ts, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    /* Pointer arguments are asked quietly: their values must not reach a line. */
    add.hInst = q49_instance;
    add.nID = Q49_TB_BITMAP;
    bitmap = probe_ask(q49_ts, TB_ADDBITMAP, 8, (LPARAM) &add);
    strings = probe_ask(q49_ts, TB_ADDSTRINGA, 0, (LPARAM) "One\0Two\0");
    buttons = probe_ask(q49_ts, TB_ADDBUTTONSA, Q49_TS_COUNT, (LPARAM) q49_ts_buttons);
    probe_start("tsa");
    probe_s32("bss", (long) size);
    probe_s32("bmp", (long) bitmap);
    probe_s32("str", (long) strings);
    probe_s32("btn", (long) buttons);
    probe_end();
    SendMessageA(q49_ts, TB_AUTOSIZE, 0, 0);
    InvalidateRect(q49_ts, NULL, TRUE);
    UpdateWindow(q49_ts);
    return 1;
}

static int q49_ts_read(void)
{
    q49_buttons("ts", q49_ts);
    q49_window_line("ts", q49_ts);
    q49_ts_strips('n');
    return 1;
}

static int q49_ts_flat(void)
{
    LONG style;

    probe_phase("tsflat");
    if (q49_ts == NULL) {
        return 1;
    }
    style = GetWindowLongA(q49_ts, GWL_STYLE);
    SetWindowLongA(q49_ts, GWL_STYLE, style | TBSTYLE_FLAT | TBSTYLE_LIST);
    SendMessageA(q49_ts, TB_AUTOSIZE, 0, 0);
    InvalidateRect(q49_ts, NULL, TRUE);
    UpdateWindow(q49_ts);
    return 1;
}

static int q49_ts_flat_read(void)
{
    q49_buttons("ts", q49_ts);
    q49_window_line("ts", q49_ts);
    q49_ts_strips('f');
    return 1;
}

/* ---- steps: presses on t1 -------------------------------------------------------- */

/* Held for one tick, so the pressed look can be read; the watchdog lets go
 * of anything left down. */
static void q49_press(const char *phase, int index, DWORD watch)
{
    POINT point;

    probe_phase(phase);
    if (!q49_button_point(q49_t1, index, 1, &point)) {
        return;
    }
    probe_in_watch(watch);
    probe_in_press(point.x, point.y, Q49_HOLD_MS);
}

/* The pointer leaves with the button, so no tip and no hot button waits on it. */
static void q49_up(void)
{
    probe_in_release();
    probe_in_park();
    probe_in_watch_off();
}

static int q49_new_press(void)
{
    q49_press("c_new", 0, Q49_WATCH_MS);
    return 1;
}

static int q49_new_up(void)
{
    q49_rows("c1", q49_t1, 0);
    q49_up();
    return 1;
}

static int q49_cut_press(void)
{
    q49_state(100);
    q49_press("c_cut", 3, Q49_WATCH_MS);
    return 1;
}

static int q49_cut_up(void)
{
    q49_rows("c2", q49_t1, 3);
    q49_up();
    return 1;
}

static int q49_copy_press(void)
{
    q49_state(102);
    q49_press("c_copy1", 4, Q49_WATCH_MS);
    return 1;
}

static int q49_copy_up(void)
{
    q49_rows("c3", q49_t1, 4);
    q49_up();
    return 1;
}

static int q49_copy_again(void)
{
    q49_state(103);
    q49_press("c_copy2", 4, Q49_WATCH_MS);
    return 1;
}

static int q49_copy_again_up(void)
{
    q49_rows("c4", q49_t1, 4);
    q49_up();
    return 1;
}

static int q49_find_press(void)
{
    q49_state(103);
    q49_press("c_find", 7, Q49_WATCH_MS);
    return 1;
}

static int q49_find_up(void)
{
    q49_rows("c5", q49_t1, 7);
    q49_up();
    return 1;
}

static int q49_open_press(void)
{
    q49_state(105);
    q49_state(106);
    q49_press("c_open", 1, Q49_DRAG_WATCH_MS);
    return 1;
}

static int q49_open_off(void)
{
    POINT point;

    q49_rows("c6", q49_t1, 1);
    point.x = 300;
    point.y = 150;
    ClientToScreen(q49_p, &point);
    probe_in_move(point.x, point.y);
    return 1;
}

static int q49_open_up(void)
{
    q49_rows("c7", q49_t1, 1);
    q49_up();
    return 1;
}

/* ---- steps: hot tracking, resize -------------------------------------------------- */

static int q49_hover_before(void)
{
    q49_state(101);
    probe_phase("hover");
    q49_rows("hv0", q49_ts, 2);
    return 1;
}

static int q49_hover_in(void)
{
    POINT point;

    if (q49_button_point(q49_ts, 2, 1, &point)) {
        probe_in_move(point.x, point.y);
    }
    return 1;
}

static int q49_hover_during(void)
{
    q49_rows("hv1", q49_ts, 2);
    probe_in_park();
    return 1;
}

static int q49_wait(void)
{
    return 1;
}

static int q49_hover_after(void)
{
    q49_rows("hv2", q49_ts, 2);
    return 1;
}

static int q49_resize(void)
{
    probe_phase("resize");
    SetWindowPos(q49_p, NULL, 0, 0, 500, 420, SWP_NOMOVE | SWP_NOZORDER);
    return 1;
}

static int q49_resize_read(void)
{
    q49_window_line("t1", q49_t1);
    q49_window_line("ts", q49_ts);
    probe_phase("ts_end");
    if (q49_ts != NULL) {
        DestroyWindow(q49_ts);
    }
    q49_ts = NULL;
    return 1;
}

/* ---- tooltip helpers -------------------------------------------------------------- */

static void q49_tip_state(const char *name, HWND tip)
{
    int visible = tip != NULL && IsWindowVisible(tip);

    probe_start("tipv");
    probe_str("f", name);
    probe_s32("vis", visible);
    probe_end();
}

/*
 * A tooltip window against the pointer, its styles, the left three columns
 * (border and background; the text starts further in) and its text's ink.
 */
static void q49_tip_read(const char *name, HWND tip)
{
    RECT rect;
    POINT point;
    DWORD class_style = 0;
    DWORD style = 0;
    DWORD ex_style = 0;
    int visible = 0;

    probe_zero(&rect, sizeof(rect));
    point.x = 0;
    point.y = 0;
    GetCursorPos(&point);
    if (tip != NULL) {
        visible = IsWindowVisible(tip);
        GetWindowRect(tip, &rect);
        class_style = GetClassLongA(tip, GCL_STYLE);
        style = (DWORD) GetWindowLongA(tip, GWL_STYLE);
        ex_style = (DWORD) GetWindowLongA(tip, GWL_EXSTYLE);
    }
    probe_start("tip");
    probe_str("f", name);
    probe_s32("vis", visible);
    probe_rect("rc", &rect);
    probe_point("pt", point.x, point.y);
    probe_end();
    probe_start("tip2");
    probe_str("f", name);
    probe_point("rel", rect.left - point.x, rect.top - point.y);
    probe_hex("cs", class_style);
    probe_hex("ws", style);
    probe_hex("ex", ex_style);
    probe_end();
    if (visible && rect.right - rect.left > 4 && rect.bottom - rect.top > 2) {
        RECT inner;
        HDC screen = GetDC(NULL);

        probe_px_screen(name, rect.left, rect.top, 3, rect.bottom - rect.top);
        inner.left = rect.left + 1;
        inner.top = rect.top + 1;
        inner.right = rect.right - 1;
        inner.bottom = rect.bottom - 1;
        probe_px_ink(name, screen, &inner, GetSysColor(Q49_COLOR_INFOBK));
        ReleaseDC(NULL, screen);
    }
}

static void q49_delays(const char *name, HWND tip)
{
    long initial = (long) probe_ask(tip, TTM_GETDELAYTIME, TTDT_INITIAL, 0);
    long autopop = (long) probe_ask(tip, TTM_GETDELAYTIME, TTDT_AUTOPOP, 0);
    long reshow = (long) probe_ask(tip, TTM_GETDELAYTIME, TTDT_RESHOW, 0);
    long automatic = (long) probe_ask(tip, TTM_GETDELAYTIME, TTDT_AUTOMATIC, 0);

    probe_start("tdl");
    probe_str("f", name);
    probe_s32("init", initial);
    probe_s32("pop", autopop);
    probe_s32("re", reshow);
    probe_s32("auto", automatic);
    probe_end();
}

static void q49_tool(UINT flags, HWND window, UINT id, LPSTR text)
{
    probe_zero(&q49_info, sizeof(q49_info));
    q49_info.cbSize = TOOLINFOA_V1_SIZE;
    q49_info.uFlags = flags;
    q49_info.hwnd = window;
    q49_info.uId = id;
    q49_info.lpszText = text;
    q49_text[0] = '\0';
}

static void q49_text_value(const char *key, const char *text)
{
    if (text == NULL) {
        probe_str(key, "null");
    } else if (text == LPSTR_TEXTCALLBACKA) {
        probe_str(key, "cb");
    } else if (text == q49_text) {
        probe_str(key, q49_text[0] != '\0' ? q49_text : "-");
    } else {
        probe_str(key, "ptr");
    }
}

static void q49_tool_line(const char *tag, long answer, const TOOLINFOA *info)
{
    probe_start(tag);
    probe_s32("r", answer);
    probe_hex("fl", info->uFlags);
    probe_window("w", info->hwnd);
    if ((info->uFlags & TTF_IDISHWND) != 0) {
        probe_window("id", (HWND) info->uId);
    } else {
        probe_u32("id", info->uId);
    }
    probe_rect("rc", &info->rect);
    probe_end();
    probe_start("tx");
    probe_str("f", tag);
    q49_text_value("t", info->lpszText);
    probe_set("inst", info->hinst);
    probe_end();
}

/* A tool's info read back into q49_info, its text into q49_text. */
static long q49_ask_tool(UINT message, WPARAM wparam, HWND window, UINT id)
{
    q49_tool(0, window, id, q49_text);
    return (long) probe_ask(q49_tt, message, wparam, (LPARAM) &q49_info);
}

static void q49_tools_read(void)
{
    long answer;
    long count;
    POINT point;
    COLORREF back;
    COLORREF fore;

    count = (long) probe_ask(q49_tt, TTM_GETTOOLCOUNT, 0, 0);
    q49_ans("tcount", count);
    answer = q49_ask_tool(TTM_ENUMTOOLSA, 0, NULL, 0);
    q49_tool_line("te0", answer, &q49_info);
    answer = q49_ask_tool(TTM_ENUMTOOLSA, 1, NULL, 0);
    q49_tool_line("te1", answer, &q49_info);
    answer = q49_ask_tool(TTM_ENUMTOOLSA, 2, NULL, 0);
    q49_tool_line("te2", answer, &q49_info);
    answer = q49_ask_tool(TTM_GETTOOLINFOA, 0, q49_p, 1);
    q49_tool_line("tgi", answer, &q49_info);
    q49_ask_tool(TTM_GETTEXTA, 0, q49_p, 1);
    probe_start("tgt");
    q49_text_value("t", q49_info.lpszText);
    probe_end();
    q49_tool(0, q49_p, 1, NULL);
    SetRect(&q49_info.rect, 40, 250, 170, 300);
    probe_ask(q49_tt, TTM_NEWTOOLRECTA, 0, (LPARAM) &q49_info);
    answer = q49_ask_tool(TTM_GETTOOLINFOA, 0, q49_p, 1);
    q49_tool_line("tnr", answer, &q49_info);
    /* TTM_HITTESTA copies the tool as it keeps it: its text is the tooltip's own. */
    probe_zero(&q49_hit, sizeof(q49_hit));
    q49_hit.hwnd = q49_p;
    q49_hit.pt.x = 100;
    q49_hit.pt.y = 275;
    q49_hit.ti.cbSize = TOOLINFOA_V1_SIZE;
    q49_hit.ti.lpszText = q49_text;
    point.x = q49_hit.pt.x;
    point.y = q49_hit.pt.y;
    answer = (long) probe_ask(q49_tt, TTM_HITTESTA, 0, (LPARAM) &q49_hit);
    q49_tool_line("tht", answer, &q49_hit.ti);
    probe_start("thtpt");
    probe_point("pt", point.x, point.y);
    probe_end();
    q49_delays("tt", q49_tt);
    back = (COLORREF) probe_ask(q49_tt, TTM_GETTIPBKCOLOR, 0, 0);
    fore = (COLORREF) probe_ask(q49_tt, TTM_GETTIPTEXTCOLOR, 0, 0);
    probe_start("tcol");
    probe_hex("bk", back);
    probe_hex("tx", fore);
    probe_end();
}

static void q49_move_client(long x, long y)
{
    POINT point;

    point.x = x;
    point.y = y;
    ClientToScreen(q49_p, &point);
    probe_in_move(point.x, point.y);
}

/* Whether p's procedure is its own again, and made so if it is not: a
 * subclass left by a tooltip that is gone would end the probe. */
static void q49_own_procedure(const char *when, int repair)
{
    int ours = GetWindowLongA(q49_p, GWL_WNDPROC) == (LONG) q49_proc;

    if (!ours && repair) {
        SetWindowLongA(q49_p, GWL_WNDPROC, (LONG) q49_proc);
    }
    probe_start("sub");
    probe_str("when", when);
    probe_s32("p", ours);
    probe_end();
}

/* ---- steps: tips --------------------------------------------------------------- */

static int q49_tip1(void)
{
    POINT point;

    probe_phase("tip1");
    if (q49_t1 != NULL) {
        q49_tt1 = (HWND) probe_ask(q49_t1, TB_GETTOOLTIPS, 0, 0);
    }
    q49_name_all();
    if (q49_t1 == NULL || q49_tt1 == NULL) {
        return 1;
    }
    probe_ask(q49_tt1, TTM_ACTIVATE, TRUE, 0);
    probe_ask(q49_tt1, TTM_SETDELAYTIME, TTDT_INITIAL, MAKELPARAM(Q49_TIP_DELAY, 0));
    q49_delays("tt1", q49_tt1);
    if (q49_button_point(q49_t1, 0, 0, &point)) {
        probe_in_move(point.x, point.y);
    }
    return 1;
}

static int q49_tip1_read(void)
{
    q49_tip_read("tt1", q49_tt1);
    probe_in_park();
    return 1;
}

static int q49_tip1_gone(void)
{
    q49_tip_state("tt1", q49_tt1);
    probe_phase("t1_end");
    if (q49_t1 != NULL) {
        DestroyWindow(q49_t1);
    }
    q49_t1 = NULL;
    q49_tt1 = NULL;
    return 1;
}

static int q49_tt_make(void)
{
    long rect_tool;
    long static_tool;

    probe_phase("ttmake");
    q49_name_all();
    q49_tt = CreateWindowExA(0, TOOLTIPS_CLASSA, NULL, WS_POPUP | TTS_ALWAYSTIP, CW_USEDEFAULT,
                             CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, q49_p, NULL,
                             q49_instance, NULL);
    if (q49_tt != NULL) {
        probe_name_window(q49_tt, "tt");
    }
    q49_st = CreateWindowExA(0, "Static", NULL, WS_CHILD | WS_VISIBLE | SS_BLACKRECT | SS_NOTIFY,
                             220, 250, 100, 40, q49_p, (HMENU) Q49_ST_ID, q49_instance, NULL);
    if (q49_st != NULL) {
        probe_name_window(q49_st, "st");
    }
    if (q49_tt == NULL || q49_st == NULL) {
        return 1;
    }
    probe_ask(q49_tt, TTM_SETDELAYTIME, TTDT_INITIAL, MAKELPARAM(Q49_TIP_DELAY, 0));
    q49_tool(TTF_SUBCLASS, q49_p, 1, "Rect tool");
    SetRect(&q49_info.rect, 40, 250, 160, 300);
    rect_tool = (long) probe_ask(q49_tt, TTM_ADDTOOLA, 0, (LPARAM) &q49_info);
    q49_tool(TTF_IDISHWND | TTF_SUBCLASS, q49_p, (UINT) q49_st, LPSTR_TEXTCALLBACKA);
    static_tool = (long) probe_ask(q49_tt, TTM_ADDTOOLA, 0, (LPARAM) &q49_info);
    probe_start("tadd");
    probe_s32("rect", rect_tool);
    probe_s32("st", static_tool);
    probe_end();
    q49_tools_read();
    return 1;
}

static int q49_tt_rect(void)
{
    probe_phase("tt_rect");
    if (q49_tt != NULL) {
        q49_move_client(100, 275);
    }
    return 1;
}

static int q49_tt_rect_read(void)
{
    q49_tip_read("ttr", q49_tt);
    return 1;
}

static int q49_tt_static(void)
{
    RECT rect;

    probe_phase("tt_st");
    if (q49_tt == NULL || q49_st == NULL) {
        return 1;
    }
    GetWindowRect(q49_st, &rect);
    probe_in_move((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    return 1;
}

/*
 * TTM_POP is sent, not asked: its TTN_POP to p belongs in the trace. The
 * pointer leaves first, so the mouse move a hidden window brings lands on no
 * tool, and the tip cannot come back.
 */
static int q49_tt_static_read(void)
{
    q49_tip_read("tts", q49_tt);
    probe_in_park();
    if (q49_tt != NULL) {
        SendMessageA(q49_tt, TTM_POP, 0, 0);
    }
    return 1;
}

static int q49_tt_off(void)
{
    probe_phase("tt_off");
    if (q49_tt == NULL) {
        return 1;
    }
    SendMessageA(q49_tt, TTM_ACTIVATE, FALSE, 0);
    q49_move_client(100, 275);
    return 1;
}

static int q49_tt_off_read(void)
{
    q49_tip_state("tt", q49_tt);
    probe_in_park();
    if (q49_tt != NULL) {
        SendMessageA(q49_tt, TTM_ACTIVATE, TRUE, 0);
    }
    return 1;
}

/* Without TTF_SUBCLASS anywhere, only p's own TTM_RELAYEVENT can show a tip. */
static int q49_tt_relay(void)
{
    long rect_gone;
    long static_gone;
    long added;
    long count;

    probe_phase("tt_relay");
    if (q49_tt == NULL || q49_st == NULL) {
        return 1;
    }
    q49_tool(0, q49_p, 1, NULL);
    rect_gone = (long) probe_ask(q49_tt, TTM_DELTOOLA, 0, (LPARAM) &q49_info);
    q49_tool(TTF_IDISHWND, q49_p, (UINT) q49_st, NULL);
    static_gone = (long) probe_ask(q49_tt, TTM_DELTOOLA, 0, (LPARAM) &q49_info);
    q49_own_procedure("deltool", 0);
    q49_tool(0, q49_p, 3, "Relay tool");
    SetRect(&q49_info.rect, 40, 320, 160, 360);
    added = (long) probe_ask(q49_tt, TTM_ADDTOOLA, 0, (LPARAM) &q49_info);
    count = (long) probe_ask(q49_tt, TTM_GETTOOLCOUNT, 0, 0);
    probe_start("trl");
    probe_s32("del1", rect_gone);
    probe_s32("del2", static_gone);
    probe_s32("add", added);
    probe_s32("n", count);
    probe_end();
    q49_relay = 1;
    q49_move_client(100, 340);
    return 1;
}

static int q49_tt_relay_read(void)
{
    q49_tip_read("ttl", q49_tt);
    probe_in_park();
    if (q49_tt != NULL) {
        SendMessageA(q49_tt, TTM_POP, 0, 0);
    }
    return 1;
}

static int q49_tt_done(void)
{
    probe_phase("tt_done");
    q49_relay = 0;
    if (q49_tt != NULL) {
        DestroyWindow(q49_tt);
    }
    q49_tt = NULL;
    if (q49_st != NULL) {
        DestroyWindow(q49_st);
    }
    q49_st = NULL;
    q49_own_procedure("done", 1);
    return 1;
}

static int q49_end(void)
{
    probe_phase("end_p");
    probe_in_park();
    KillTimer(q49_p, Q49_TIMER);
    probe_env("end");
    DestroyWindow(q49_p);
    return 1;
}

typedef int (*Q49Step)(void);

static const Q49Step q49_steps[] = {
    q49_bind,          q49_il_kinds,       q49_il_ops,      q49_il_draw,       q49_il_draw_ex,
    q49_il_more,       q49_drag_enter,     q49_drag_show,   q49_drag_leave,    q49_tb_make,
    q49_tb_read,       q49_ts_make,        q49_ts_read,     q49_ts_flat,       q49_ts_flat_read,
    q49_new_press,     q49_new_up,         q49_cut_press,   q49_cut_up,        q49_copy_press,
    q49_copy_up,       q49_copy_again,     q49_copy_again_up, q49_find_press,  q49_find_up,
    q49_open_press,    q49_open_off,       q49_open_up,     q49_hover_before,  q49_hover_in,
    q49_hover_during,  q49_wait,           q49_hover_after, q49_resize,        q49_resize_read,
    q49_tip1,          q49_wait,           q49_tip1_read,   q49_tip1_gone,     q49_tt_make,
    q49_tt_rect,       q49_tt_rect_read,   q49_tt_static,   q49_tt_static_read, q49_tt_off,
    q49_tt_off_read,   q49_tt_relay,       q49_tt_relay_read, q49_tt_done,     q49_end,
};

#define Q49_STEPS (sizeof(q49_steps) / sizeof(q49_steps[0]))

static void q49_tick(void)
{
    /* Without COMCTL32 there is nothing to call before the last step. */
    if (!q49_bound && q49_step > 0 && q49_step + 1 < Q49_STEPS) {
        q49_step = Q49_STEPS - 1;
    }
    if (q49_step < Q49_STEPS && q49_steps[q49_step]()) {
        q49_step++;
    }
}

/* ---- notifications and the procedure -------------------------------------------- */

static void q49_clear_leftovers(NMHDR *header)
{
    if (header->code == TTN_NEEDTEXTA) {
        ((TOOLTIPTEXTA *) header)->hinst = NULL;
    } else if (header->code == NM_CUSTOMDRAW && q49_class_is(header->hwndFrom, TOOLTIPS_CLASSA)) {
        NMCUSTOMDRAW *draw = (NMCUSTOMDRAW *) header;

        draw->dwItemSpec = 0;
        draw->uItemState = 0;
        draw->lItemlParam = 0;
    } else if (header->code == TBN_BEGINDRAG || header->code == TBN_ENDDRAG) {
        NMTOOLBARA *toolbar = (NMTOOLBARA *) header;

        probe_zero(&toolbar->tbButton, sizeof(toolbar->tbButton));
        toolbar->cchText = 0;
        toolbar->pszText = NULL;
    }
}

static void q49_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NOTIFY && lparam != 0) {
        const NMHDR *header = (const NMHDR *) lparam;

        /* An idFrom that is a window, as TTF_IDISHWND tools have, is named. */
        if (q49_known((HWND) header->idFrom)) {
            probe_trace(kind, window, message, wparam, 1);
            probe_start("nm");
            probe_window("from", header->hwndFrom);
            probe_window("id", (HWND) header->idFrom);
            probe_s32("code", (long) header->code);
            probe_end();
        } else {
            probe_trace_x(kind, window, message, wparam, lparam);
        }
        probe_cc_notify(lparam);
        if (header->code == NM_CUSTOMDRAW && q49_class_is(header->hwndFrom, TOOLTIPS_CLASSA)) {
            probe_start("ttcd");
            probe_hex("dt", ((const Q49TipDraw *) lparam)->uDrawFlags);
            probe_end();
        }
        return;
    }
    if (message == WM_NOTIFYFORMAT) {
        probe_trace(kind, window, message, q49_known((HWND) wparam) ? wparam : 0, lparam);
        return;
    }
    probe_trace_x(kind, window, message, wparam, lparam);
}

/* "tip <id>" with no CRT; a window's id is its control id, never its handle. */
static void q49_tip_text(TOOLTIPTEXTA *text)
{
    DWORD id = (DWORD) text->hdr.idFrom;
    char digits[10];
    DWORD count = 0;
    DWORD length = 4;

    if ((text->uFlags & TTF_IDISHWND) != 0 || q49_known((HWND) text->hdr.idFrom)) {
        id = (DWORD) GetDlgCtrlID((HWND) text->hdr.idFrom);
    }
    do {
        digits[count] = (char) ('0' + id % 10);
        id /= 10;
        count++;
    } while (id != 0 && count < 10);
    text->szText[0] = 't';
    text->szText[1] = 'i';
    text->szText[2] = 'p';
    text->szText[3] = ' ';
    while (count > 0) {
        count--;
        text->szText[length] = digits[count];
        length++;
    }
    text->szText[length] = '\0';
    text->lpszText = text->szText;
}

static void q49_relay_event(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    MSG relay;
    DWORD position = GetMessagePos();

    relay.hwnd = window;
    relay.message = message;
    relay.wParam = wparam;
    relay.lParam = lparam;
    relay.time = (DWORD) GetMessageTime();
    relay.pt.x = (short) LOWORD(position);
    relay.pt.y = (short) HIWORD(position);
    SendMessageA(q49_tt, TTM_RELAYEVENT, 0, (LPARAM) &relay);
}

static LRESULT CALLBACK q49_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    /* Inside a tooltip's timer only its WM_NCHITTEST polling stays out. */
    int traced = probe_quiet - q49_tip_quiet == 0 && message != WM_TIMER &&
                 message != Q49_WM_SYSTIMER && !(q49_tip_quiet != 0 && message == WM_NCHITTEST);
    LRESULT result;

    if (message == WM_NCCREATE && q49_p == NULL) {
        probe_name_window(window, "p");
    }
    if (message == WM_NOTIFYFORMAT) {
        q49_adopt((HWND) wparam);
    } else if (message == WM_PARENTNOTIFY && LOWORD(wparam) == WM_CREATE) {
        q49_adopt((HWND) lparam);
    } else if (message == WM_NOTIFY && lparam != 0) {
        q49_clear_leftovers((NMHDR *) lparam);
    }
    if (traced) {
        q49_trace(kind, window, message, wparam, lparam);
    }
    if (message == WM_TIMER && wparam == Q49_TIMER) {
        q49_tick();
        result = 0;
    } else if (message == WM_NOTIFY && lparam != 0 &&
               ((const NMHDR *) lparam)->code == TTN_NEEDTEXTA) {
        q49_tip_text((TOOLTIPTEXTA *) lparam);
        result = 0;
    } else if (message == WM_DESTROY && window == q49_p) {
        PostQuitMessage(0);
        result = 0;
    } else {
        /* A toolbar follows its parent's width only when told, as programs do. */
        if (message == WM_SIZE && q49_t1 != NULL) {
            SendMessageA(q49_t1, TB_AUTOSIZE, 0, 0);
        }
        if (q49_relay && q49_tt != NULL && message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) {
            q49_relay_event(window, message, wparam, lparam);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/* A timer that is not the probe's: COMCTL32's own polling. */
static int q49_foreign_timer(const MSG *message)
{
    if (message->message != WM_TIMER && message->message != Q49_WM_SYSTIMER) {
        return 0;
    }
    return !(message->hwnd == q49_p && message->wParam == Q49_TIMER);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;

    probe_no_fault_box();
    probe_begin(Q49_ID);
    probe_in_init(Q49_ID);
    q49_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);
    probe_in_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q49_proc;
    wc.hInstance = q49_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_Q49";
    RegisterClassA(&wc);

    probe_phase("create");
    q49_p = CreateWindowExA(0, "W95T_Q49", "Q49", WS_OVERLAPPEDWINDOW, 10, 10, 600, 420, NULL, NULL,
                            q49_instance, NULL);
    if (q49_p == NULL) {
        probe_check(0, "window");
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q49_p, SW_SHOW);
    UpdateWindow(q49_p);
    SetForegroundWindow(q49_p);
    probe_phase("settle");
    SetTimer(q49_p, Q49_TIMER, Q49_TICK_MS, NULL);

    while (GetMessageA(&message, NULL, 0, 0)) {
        if (q49_foreign_timer(&message)) {
            int tip = message.hwnd != NULL && (message.hwnd == q49_tt1 || message.hwnd == q49_tt);

            probe_quiet++;
            q49_tip_quiet += tip;
            probe_ms_dispatch(&message);
            q49_tip_quiet -= tip;
            probe_quiet--;
            continue;
        }
        if (probe_quiet == 0 && message.message != WM_TIMER) {
            probe_trace_x('G', message.hwnd, message.message, message.wParam, message.lParam);
        }
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_start("watch");
    probe_u32("n", probe_in_watch_fired());
    probe_end();
    probe_check(!IsWindow(q49_p), "closed");
    probe_check(q49_bound, "bound");
    /* A COMCTL32 loop may hold the step timer up while a button is down: counted, not failed. */
    probe_start("fired");
    probe_u32("n", probe_in_fired());
    probe_end();
    probe_finish();
}
