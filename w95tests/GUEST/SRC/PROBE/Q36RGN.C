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
 * Regions, clipping and a DC's saved state.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 40,40 300x200) has two overlapping
 * children c1 and c2; window o (a captionless popup of 120x80) is laid over
 * m's corners and taken away again. Nothing here needs input; the phases run
 * one after another, and m's messages are traced only in the update and
 * ncpaint phases (S as sent, P as this probe's PeekMessageA loop removed
 * them, R the answer).
 *
 *   - region: every region a program makes, CombineRgn in each mode on four
 *     layouts, the rectangles GetRegionData lists, and the tests;
 *   - clip: a memory DC's clip region set, intersected, excluded and moved,
 *     and what a window DC with o over it reports;
 *   - savedc: what RestoreDC brings back, by level and relative;
 *   - origin: window and viewport origins: where drawing lands, the clip box
 *     in logical units, DPtoLP and LPtoDP;
 *   - update: a window's update region built from rectangles and regions,
 *     validated in part, then painted: rcPaint and the paint DC's clip;
 *   - dcex: GetDCEx's flags on m and c1, each one's clip box and region;
 *   - ncpaint: the region WM_NCPAINT carries when o uncovers part of m's frame;
 *   - winrgn: SetWindowRgn on o (by GetProcAddress: VC2's library lacks it),
 *     hit testing and painting outside the region.
 * Regions print as "rgn" (type, box, rectangle count) and "rects" lines,
 * four rectangles a line; pixels are PROBEPX's letters.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"

#define Q36_ID "Q36RGN"
#define Q36_DC 32
#define Q36_DATA 4096

typedef int(WINAPI *Q36SetWindowRgn)(HWND window, HRGN region, BOOL redraw);
typedef int(WINAPI *Q36GetWindowRgn)(HWND window, HRGN region);

typedef struct Q36Layout
{
    const char *name;
    RECT a;
    RECT b;
} Q36Layout;

static const Q36Layout q36_layouts[] = {
    {"ov", {0, 0, 10, 10}, {5, 5, 15, 15}},
    {"dj", {0, 0, 10, 10}, {20, 0, 30, 10}},
    {"in", {0, 0, 10, 10}, {2, 2, 4, 4}},
    {"eq", {0, 0, 10, 10}, {0, 0, 10, 10}},
};

static const char *const q36_modes[] = {"", "and", "or", "xor", "diff", "copy"};

static HINSTANCE q36_instance;
static HWND q36_m;
static HWND q36_c1;
static HWND q36_c2;
static HWND q36_o;
static HDC q36_screen;
static HDC q36_dc;
static HBITMAP q36_bitmap;
static HGDIOBJ q36_old_bitmap;
static int q36_tracing;
static BYTE q36_data[Q36_DATA];

/* ---- helpers --------------------------------------------------------------- */

static void q36_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void q36_region_lines(const char *name, HRGN region)
{
    static const char *const keys[4] = {"r0", "r1", "r2", "r3"};
    RGNDATA *data = (RGNDATA *) q36_data;
    RECT box;
    int type = -1;
    DWORD size = 0;
    DWORD count = 0;
    DWORD index;

    q36_rect(&box, 0, 0, 0, 0);
    if (region != NULL) {
        type = GetRgnBox(region, &box);
        size = GetRegionData(region, 0, NULL);
        if (size != 0 && size <= Q36_DATA && GetRegionData(region, size, data) != 0) {
            count = data->rdh.nCount;
        }
    }
    probe_start("rgn");
    probe_str("f", name);
    probe_s32("type", type);
    probe_rect("box", &box);
    probe_u32("size", size);
    probe_u32("n", count);
    probe_end();
    for (index = 0; index < count; index += 4) {
        const RECT *rects = (const RECT *) data->Buffer;
        DWORD column;

        probe_start("rects");
        probe_str("f", name);
        probe_u32("at", index);
        for (column = 0; column < 4 && index + column < count; column++) {
            probe_rect(keys[column], &rects[index + column]);
        }
        probe_end();
    }
}

/* The clip region a DC has, if any, as region lines. */
static void q36_clip_lines(const char *name, HDC dc)
{
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    RECT box;
    int type;
    int has;

    q36_rect(&box, 0, 0, 0, 0);
    type = GetClipBox(dc, &box);
    has = GetClipRgn(dc, region);
    probe_start("clip");
    probe_str("f", name);
    probe_s32("type", type);
    probe_rect("box", &box);
    probe_s32("has", has);
    probe_end();
    if (has == 1) {
        q36_region_lines(name, region);
    }
    DeleteObject(region);
}

/* Fill the whole memory DC red through its clip, on white, and show it. */
static void q36_paint_through(const char *name)
{
    RECT all;
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    HRGN saved = CreateRectRgn(0, 0, 0, 0);
    int had = GetClipRgn(q36_dc, saved);

    q36_rect(&all, 0, 0, Q36_DC, Q36_DC);
    SelectClipRgn(q36_dc, NULL);
    FillRect(q36_dc, &all, (HBRUSH) GetStockObject(WHITE_BRUSH));
    SelectClipRgn(q36_dc, had == 1 ? saved : NULL);
    FillRect(q36_dc, &all, red);
    DeleteObject(red);
    DeleteObject(saved);
    probe_px_ink(name, q36_dc, &all, RGB(255, 255, 255));
}

static void q36_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        if (q36_tracing && message.message != WM_TIMER && message.message != 0x0118) {
            probe_trace_x('P', message.hwnd, message.message, message.wParam, message.lParam);
        }
        probe_ms_dispatch(&message);
    }
}

/* ---- region ---------------------------------------------------------------- */

static void q36_region(void)
{
    static const POINT points[6] = {{0, 0}, {9, 9}, {10, 5}, {5, 10}, {-1, 0}, {5, 5}};
    HRGN a;
    HRGN b;
    HRGN result;
    HRGN copy;
    RECT probe;
    DWORD layout;
    int mode;
    DWORD index;
    char name[12];

    probe_phase("region");
    a = CreateRectRgn(0, 0, 10, 10);
    q36_region_lines("rect", a);
    DeleteObject(a);
    a = CreateRectRgn(10, 10, 0, 0);
    q36_region_lines("inverted", a);
    DeleteObject(a);
    a = CreateRectRgn(0, 0, 0, 0);
    q36_region_lines("empty", a);
    DeleteObject(a);
    a = CreateRectRgn(5, 5, 5, 20);
    q36_region_lines("thin", a);
    DeleteObject(a);
    q36_rect(&probe, 3, 4, 13, 9);
    a = CreateRectRgnIndirect(&probe);
    q36_region_lines("indirect", a);
    DeleteObject(a);
    a = CreateEllipticRgn(0, 0, 9, 7);
    q36_region_lines("ellipse", a);
    DeleteObject(a);

    result = CreateRectRgn(0, 0, 0, 0);
    for (layout = 0; layout < sizeof(q36_layouts) / sizeof(q36_layouts[0]); layout++) {
        for (mode = RGN_AND; mode <= RGN_COPY; mode++) {
            int answer;

            a = CreateRectRgnIndirect(&q36_layouts[layout].a);
            b = CreateRectRgnIndirect(&q36_layouts[layout].b);
            answer = CombineRgn(result, a, b, mode);
            name[0] = '\0';
            lstrcpyA(name, q36_layouts[layout].name);
            lstrcatA(name, "_");
            lstrcatA(name, q36_modes[mode]);
            probe_start("combine");
            probe_str("f", name);
            probe_s32("r", answer);
            probe_end();
            q36_region_lines(name, result);
            DeleteObject(a);
            DeleteObject(b);
        }
    }

    /* A region combined into one of its own sources. */
    a = CreateRectRgn(0, 0, 10, 10);
    b = CreateRectRgn(5, 0, 15, 10);
    probe_start("combine");
    probe_str("f", "self");
    probe_s32("r", CombineRgn(a, a, b, RGN_OR));
    probe_s32("bad", CombineRgn(result, a, NULL, RGN_AND));
    probe_end();
    q36_region_lines("self", a);

    probe_start("tests");
    for (index = 0; index < 6; index++) {
        char key[3];

        key[0] = 'p';
        key[1] = (char) ('0' + index);
        key[2] = '\0';
        probe_u32(key, (DWORD) PtInRegion(b, points[index].x, points[index].y));
    }
    q36_rect(&probe, 14, 2, 20, 4);
    probe_u32("ri", (DWORD) RectInRegion(b, &probe));
    q36_rect(&probe, 15, 2, 20, 4);
    probe_u32("ro", (DWORD) RectInRegion(b, &probe));
    copy = CreateRectRgn(5, 0, 15, 10);
    probe_u32("eq", (DWORD) EqualRgn(b, copy));
    probe_u32("ne", (DWORD) EqualRgn(a, copy));
    probe_end();
    probe_start("move");
    probe_s32("off", OffsetRgn(copy, 3, -2));
    probe_s32("set", SetRectRgn(b, 1, 2, 3, 4) ? 1 : 0);
    probe_end();
    q36_region_lines("offset", copy);
    q36_region_lines("setrect", b);
    DeleteObject(a);
    DeleteObject(b);
    DeleteObject(copy);
    DeleteObject(result);
}

/* ---- clip ------------------------------------------------------------------ */

static void q36_clip(void)
{
    static const POINT points[4] = {{4, 4}, {19, 19}, {20, 20}, {12, 8}};
    HRGN region;
    RECT probe;
    DWORD index;
    HDC window;
    int answer;

    probe_phase("clip");
    q36_clip_lines("none", q36_dc);
    region = CreateRectRgn(4, 4, 20, 20);
    answer = SelectClipRgn(q36_dc, region);
    DeleteObject(region);
    probe_start("select");
    probe_s32("r", answer);
    probe_end();
    q36_clip_lines("select", q36_dc);
    q36_paint_through("select");
    answer = IntersectClipRect(q36_dc, 8, 0, 32, 12);
    probe_start("intersect");
    probe_s32("r", answer);
    probe_end();
    q36_clip_lines("intersect", q36_dc);
    answer = ExcludeClipRect(q36_dc, 10, 6, 14, 10);
    probe_start("exclude");
    probe_s32("r", answer);
    probe_end();
    q36_clip_lines("exclude", q36_dc);
    q36_paint_through("exclude");
    probe_start("visible");
    for (index = 0; index < 4; index++) {
        char key[3];

        key[0] = 'p';
        key[1] = (char) ('0' + index);
        key[2] = '\0';
        probe_u32(key, (DWORD) PtVisible(q36_dc, points[index].x, points[index].y));
    }
    q36_rect(&probe, 10, 6, 14, 10);
    probe_u32("rhole", (DWORD) RectVisible(q36_dc, &probe));
    q36_rect(&probe, 9, 6, 14, 10);
    probe_u32("redge", (DWORD) RectVisible(q36_dc, &probe));
    q36_rect(&probe, 21, 21, 30, 30);
    probe_u32("rout", (DWORD) RectVisible(q36_dc, &probe));
    probe_end();
    answer = OffsetClipRgn(q36_dc, 2, 2);
    probe_start("offset");
    probe_s32("r", answer);
    probe_end();
    q36_clip_lines("offset", q36_dc);
    answer = SelectClipRgn(q36_dc, NULL);
    probe_start("reset");
    probe_s32("r", answer);
    probe_end();
    q36_clip_lines("reset", q36_dc);

    /* A window DC with o over m's top-right corner. */
    SetWindowPos(q36_o, HWND_TOP, 280, 30, 120, 80, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    q36_pump();
    window = GetDC(q36_m);
    q36_clip_lines("wdc", window);
    q36_rect(&probe, 250, 0, 280, 20);
    probe_start("wvisible");
    probe_u32("under", (DWORD) RectVisible(window, &probe));
    q36_rect(&probe, 0, 100, 20, 120);
    probe_u32("clear", (DWORD) RectVisible(window, &probe));
    probe_end();
    ReleaseDC(q36_m, window);
}

/* ---- savedc ---------------------------------------------------------------- */

static void q36_state(const char *name, HBRUSH brush)
{
    RECT box;
    POINT origin;
    POINT position;

    q36_rect(&box, 0, 0, 0, 0);
    GetClipBox(q36_dc, &box);
    origin.x = origin.y = 0;
    position.x = position.y = 0;
    GetWindowOrgEx(q36_dc, &origin);
    GetCurrentPositionEx(q36_dc, &position);
    probe_start("state");
    probe_str("f", name);
    probe_rect("clip", &box);
    probe_hex("text", (DWORD) GetTextColor(q36_dc));
    probe_s32("bk", GetBkMode(q36_dc));
    probe_s32("rop2", GetROP2(q36_dc));
    probe_u32("ta", GetTextAlign(q36_dc));
    probe_point("org", origin.x, origin.y);
    probe_point("cp", position.x, position.y);
    probe_str("br", GetCurrentObject(q36_dc, OBJ_BRUSH) == brush ? "ours" : "other");
    probe_end();
}

static void q36_savedc(void)
{
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    HGDIOBJ original = GetCurrentObject(q36_dc, OBJ_BRUSH);
    int level1;
    int level2;
    BOOL back;
    BOOL bad;
    BOOL zero;

    probe_phase("savedc");
    q36_state("start", red);
    level1 = SaveDC(q36_dc);
    IntersectClipRect(q36_dc, 2, 2, 20, 20);
    SetTextColor(q36_dc, RGB(1, 2, 3));
    SetBkMode(q36_dc, TRANSPARENT);
    SetROP2(q36_dc, R2_XORPEN);
    SetTextAlign(q36_dc, TA_RIGHT | TA_BOTTOM);
    SetWindowOrgEx(q36_dc, 3, 4, NULL);
    MoveToEx(q36_dc, 7, 8, NULL);
    SelectObject(q36_dc, red);
    q36_state("set1", red);
    level2 = SaveDC(q36_dc);
    IntersectClipRect(q36_dc, 5, 5, 10, 10);
    SetTextColor(q36_dc, RGB(4, 5, 6));
    SetROP2(q36_dc, R2_NOT);
    SelectObject(q36_dc, blue);
    q36_state("set2", red);
    back = RestoreDC(q36_dc, -1);
    q36_state("back1", red);
    bad = RestoreDC(q36_dc, 5);
    zero = RestoreDC(q36_dc, 0);
    q36_state("bad", red);
    back = RestoreDC(q36_dc, level1) && back;
    q36_state("back0", red);
    probe_start("levels");
    probe_s32("l1", level1);
    probe_s32("l2", level2);
    probe_u32("back", (DWORD) back);
    probe_u32("bad", (DWORD) bad);
    probe_u32("zero", (DWORD) zero);
    probe_u32("again", (DWORD) RestoreDC(q36_dc, -1));
    probe_end();
    SelectObject(q36_dc, original);
    SetWindowOrgEx(q36_dc, 0, 0, NULL);
    DeleteObject(red);
    DeleteObject(blue);
}

/* ---- origin ---------------------------------------------------------------- */

static void q36_square(const char *name)
{
    RECT all;
    RECT square;
    POINT points[2];
    HRGN saved = CreateRectRgn(0, 0, 0, 0);

    q36_rect(&all, 0, 0, Q36_DC, Q36_DC);
    q36_rect(&square, 0, 0, 4, 4);
    /* The background is filled in device units, whatever the origins. */
    SaveDC(q36_dc);
    SetWindowOrgEx(q36_dc, 0, 0, NULL);
    SetViewportOrgEx(q36_dc, 0, 0, NULL);
    FillRect(q36_dc, &all, (HBRUSH) GetStockObject(WHITE_BRUSH));
    RestoreDC(q36_dc, -1);
    FillRect(q36_dc, &square, (HBRUSH) GetStockObject(BLACK_BRUSH));
    points[0].x = 0;
    points[0].y = 0;
    points[1].x = 10;
    points[1].y = 10;
    LPtoDP(q36_dc, points, 2);
    q36_rect(&square, 0, 0, 0, 0);
    GetClipBox(q36_dc, &square);
    SaveDC(q36_dc);
    SetWindowOrgEx(q36_dc, 0, 0, NULL);
    SetViewportOrgEx(q36_dc, 0, 0, NULL);
    probe_px_ink(name, q36_dc, &all, RGB(255, 255, 255));
    RestoreDC(q36_dc, -1);
    probe_start("origin");
    probe_str("f", name);
    probe_point("lp0", points[0].x, points[0].y);
    probe_point("lp10", points[1].x, points[1].y);
    probe_rect("clip", &square);
    probe_end();
    DeleteObject(saved);
}

static void q36_origin(void)
{
    POINT old;
    POINT device;

    probe_phase("origin");
    q36_square("plain");
    SetWindowOrgEx(q36_dc, 5, 3, &old);
    q36_square("win53");
    OffsetWindowOrgEx(q36_dc, 2, 2, &old);
    probe_start("offwin");
    probe_point("old", old.x, old.y);
    probe_end();
    q36_square("win75");
    SetWindowOrgEx(q36_dc, 0, 0, NULL);
    SetViewportOrgEx(q36_dc, 10, 6, &old);
    q36_square("vp106");
    SetWindowOrgEx(q36_dc, 4, 4, NULL);
    q36_square("both");
    device.x = 10;
    device.y = 6;
    DPtoLP(q36_dc, &device, 1);
    probe_start("dptolp");
    probe_point("p", device.x, device.y);
    probe_end();
    SetWindowOrgEx(q36_dc, 0, 0, NULL);
    SetViewportOrgEx(q36_dc, 0, 0, NULL);
}

/* ---- update ---------------------------------------------------------------- */

static void q36_update_lines(const char *name)
{
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    RECT box;
    int answer;
    BOOL has;

    answer = GetUpdateRgn(q36_m, region, FALSE);
    q36_rect(&box, 0, 0, 0, 0);
    has = GetUpdateRect(q36_m, &box, FALSE);
    probe_start("upd");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("has", (DWORD) has);
    probe_rect("rect", &box);
    probe_end();
    q36_region_lines(name, region);
    DeleteObject(region);
}

static void q36_update(void)
{
    RECT first;
    RECT second;
    HRGN part;
    HRGN ellipse;

    probe_phase("update");
    UpdateWindow(q36_m);
    q36_pump();
    q36_rect(&first, 10, 10, 40, 40);
    q36_rect(&second, 60, 20, 90, 50);
    InvalidateRect(q36_m, &first, TRUE);
    InvalidateRect(q36_m, &second, FALSE);
    q36_update_lines("two");
    part = CreateRectRgn(20, 0, 70, 30);
    ValidateRgn(q36_m, part);
    DeleteObject(part);
    q36_update_lines("valid");
    ellipse = CreateEllipticRgn(100, 60, 130, 80);
    InvalidateRgn(q36_m, ellipse, TRUE);
    DeleteObject(ellipse);
    q36_update_lines("ellipse");
    q36_tracing = 1;
    UpdateWindow(q36_m);
    q36_pump();
    q36_tracing = 0;
    q36_update_lines("after");
}

/* ---- dcex ------------------------------------------------------------------ */

static void q36_dcex_one(const char *name, HWND window, HRGN region, DWORD flags)
{
    HDC dc = GetDCEx(window, region, flags);
    int released;

    probe_start("dcex");
    probe_str("f", name);
    probe_hex("flags", flags);
    probe_set("dc", dc);
    probe_end();
    if (dc == NULL) {
        return;
    }
    q36_clip_lines(name, dc);
    released = ReleaseDC(window, dc);
    probe_start("released");
    probe_str("f", name);
    probe_s32("r", released);
    probe_end();
}

static void q36_dcex(void)
{
    HRGN region;
    RECT pending;

    probe_phase("dcex");
    SetWindowPos(q36_o, NULL, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                              SWP_NOACTIVATE);
    q36_pump();
    q36_dcex_one("plain", q36_m, NULL, 0);
    q36_dcex_one("window", q36_m, NULL, DCX_WINDOW);
    q36_dcex_one("cache", q36_m, NULL, DCX_CACHE);
    q36_dcex_one("children", q36_m, NULL, DCX_CACHE | DCX_CLIPCHILDREN);
    q36_dcex_one("siblings", q36_c1, NULL, DCX_CACHE | DCX_CLIPSIBLINGS);
    q36_dcex_one("c1plain", q36_c1, NULL, DCX_CACHE);
    q36_dcex_one("parent", q36_c1, NULL, DCX_CACHE | DCX_PARENTCLIP);
    region = CreateRectRgn(50, 50, 150, 100);
    q36_dcex_one("exclrgn", q36_m, region, DCX_CACHE | DCX_EXCLUDERGN);
    region = CreateRectRgn(50, 50, 150, 100);
    q36_dcex_one("intrgn", q36_m, region, DCX_CACHE | DCX_INTERSECTRGN);
    q36_rect(&pending, 10, 10, 60, 40);
    InvalidateRect(q36_m, &pending, FALSE);
    q36_dcex_one("exclupd", q36_m, NULL, DCX_CACHE | DCX_EXCLUDEUPDATE);
    q36_dcex_one("intupd", q36_m, NULL, DCX_CACHE | DCX_INTERSECTUPDATE);
    ValidateRect(q36_m, NULL);
}

/* ---- ncpaint --------------------------------------------------------------- */

static void q36_ncpaint(void)
{
    probe_phase("ncpaint");
    SetWindowPos(q36_o, HWND_TOP, 280, 30, 120, 80, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    q36_pump();
    q36_tracing = 1;
    SetWindowPos(q36_o, NULL, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                              SWP_NOACTIVATE);
    q36_pump();
    q36_tracing = 0;
    probe_phase("ncpaint2");
    SetWindowPos(q36_o, HWND_TOP, 100, 100, 100, 60, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    q36_pump();
    q36_tracing = 1;
    SetWindowPos(q36_o, NULL, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                              SWP_NOACTIVATE);
    q36_pump();
    q36_tracing = 0;
    probe_phase("ncpaint3");
    SetWindowPos(q36_o, HWND_TOP, 20, 20, 120, 40, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    q36_pump();
    q36_tracing = 1;
    SetWindowPos(q36_o, NULL, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                              SWP_NOACTIVATE);
    q36_pump();
    q36_tracing = 0;
}

/* ---- winrgn ---------------------------------------------------------------- */

static void q36_winrgn(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    Q36SetWindowRgn set = (Q36SetWindowRgn) GetProcAddress(user, "SetWindowRgn");
    Q36GetWindowRgn get = (Q36GetWindowRgn) GetProcAddress(user, "GetWindowRgn");
    HRGN shape;
    HRGN back;
    POINT corner;
    POINT middle;
    int answer = -1;
    int kind = -1;

    probe_phase("winrgn");
    probe_start("fn");
    probe_u32("set", set != NULL);
    probe_u32("get", get != NULL);
    probe_end();
    if (set == NULL) {
        return;
    }
    SetWindowPos(q36_o, HWND_TOP, 330, 260, 120, 80, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    q36_pump();
    shape = CreateEllipticRgn(0, 0, 120, 80);
    answer = set(q36_o, shape, TRUE);
    q36_pump();
    back = CreateRectRgn(0, 0, 0, 0);
    if (get != NULL) {
        kind = get(q36_o, back);
    }
    probe_start("setrgn");
    probe_s32("r", answer);
    probe_s32("get", kind);
    probe_end();
    q36_region_lines("winrgn", back);
    DeleteObject(back);
    corner.x = 331;
    corner.y = 261;
    middle.x = 390;
    middle.y = 300;
    probe_quiet++;
    probe_start("hit");
    probe_window("corner", WindowFromPoint(corner));
    probe_window("middle", WindowFromPoint(middle));
    probe_end();
    probe_quiet--;
    probe_px_screen("winrgn", 330, 260, 24, 12);
    set(q36_o, NULL, TRUE);
    SetWindowPos(q36_o, NULL, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                              SWP_NOACTIVATE);
    q36_pump();
}

/* ---- the program ----------------------------------------------------------- */

static void q36_paint_lines(HWND window)
{
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(window, &paint);

    probe_start("ps");
    probe_window("w", window);
    probe_u32("erase", (DWORD) paint.fErase);
    probe_rect("rc", &paint.rcPaint);
    probe_end();
    q36_clip_lines("paint", dc);
    EndPaint(window, &paint);
}

static LRESULT CALLBACK q36_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q36_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
        if (message == WM_NCPAINT && wparam > 1) {
            q36_region_lines("ncrgn", (HRGN) wparam);
        }
    }
    if (message == WM_PAINT && traced) {
        q36_paint_lines(window);
        result = 0;
    } else if (message == WM_DESTROY && window == q36_m) {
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

static void q36_register(const char *name, HBRUSH background)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q36_proc;
    wc.hInstance = q36_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = background;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    MSG message;

    probe_begin(Q36_ID);
    probe_in_init(Q36_ID);
    q36_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(0);

    q36_register("W95T_Q36", (HBRUSH) (COLOR_WINDOW + 1));
    q36_register("W95T_Q36C", (HBRUSH) GetStockObject(LTGRAY_BRUSH));
    q36_register("W95T_Q36O", (HBRUSH) GetStockObject(GRAY_BRUSH));
    q36_m = CreateWindowExA(0, "W95T_Q36", "Q36", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, NULL,
                            NULL, q36_instance, NULL);
    probe_name_window(q36_m, "m");
    q36_c1 = CreateWindowExA(0, "W95T_Q36C", "", WS_CHILD | WS_VISIBLE, 150, 10, 80, 60, q36_m,
                             (HMENU) 1, q36_instance, NULL);
    q36_c2 = CreateWindowExA(0, "W95T_Q36C", "", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 190, 40,
                             80, 60, q36_m, (HMENU) 2, q36_instance, NULL);
    probe_name_window(q36_c1, "c1");
    probe_name_window(q36_c2, "c2");
    q36_o = CreateWindowExA(0, "W95T_Q36O", "", WS_POPUP | WS_BORDER, 280, 30, 120, 80, NULL, NULL,
                            q36_instance, NULL);
    probe_name_window(q36_o, "o");
    ShowWindow(q36_m, SW_SHOW);
    UpdateWindow(q36_m);
    SetForegroundWindow(q36_m);
    probe_in_park();
    q36_pump();

    q36_screen = GetDC(NULL);
    q36_dc = CreateCompatibleDC(q36_screen);
    q36_bitmap = CreateCompatibleBitmap(q36_screen, Q36_DC, Q36_DC);
    q36_old_bitmap = SelectObject(q36_dc, q36_bitmap);

    q36_region();
    q36_clip();
    q36_savedc();
    q36_origin();
    q36_update();
    q36_dcex();
    q36_ncpaint();
    q36_winrgn();

    SelectObject(q36_dc, q36_old_bitmap);
    DeleteObject(q36_bitmap);
    DeleteDC(q36_dc);
    ReleaseDC(NULL, q36_screen);
    probe_env("end");
    DestroyWindow(q36_o);
    DestroyWindow(q36_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        probe_ms_dispatch(&message);
    }
    probe_check(!IsWindow(q36_m), "closed");
    probe_finish();
}
