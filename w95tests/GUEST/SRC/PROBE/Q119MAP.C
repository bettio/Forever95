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
 * Mapping modes:
 *
 *   - Q119MAP (/map): what each mode sets, how extents are taken, kept and
 *     scaled, and how points are rounded both ways.
 *   - Q119MDR (/draw): shapes, fills, points and copies drawn through a mapping,
 *     upright and upside down, as pixels of a memory bitmap.
 *   - Q119MTX (/text): fonts, their sizes and where text goes, pens' widths,
 *     clipping and regions through the same mappings.
 *   - Q119MEX (/extra): Chord, Pie and FrameRgn through them, the three taken
 *     with GetProcAddress, so that the rest starts where they are not there.
 */

#include "PROBEPX.H"
#include "W95X.H"

/* Names younger than these headers. */
#ifndef EDGE_RAISED
#define EDGE_RAISED 0x0005
#define BF_RECT 0x000F
#endif
#ifndef DFC_BUTTON
#define DFC_BUTTON 4
#define DFCS_BUTTONPUSH 0x0010
#endif

#define Q119_MARK 0x5A5A5A5AUL
#define Q119_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

#define Q119_WIDTH 48
#define Q119_HEIGHT 32

static void q119_arm(void)
{
    SetLastError(Q119_MARK);
}

static void q119_error(void)
{
    DWORD error = GetLastError();

    if (error == Q119_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

/* The mode, both extents and both origins of a DC. */
static void q119_state(const char *name, HDC dc)
{
    SIZE window = {-1, -1};
    SIZE viewport = {-1, -1};
    POINT window_origin = {-1, -1};
    POINT viewport_origin = {-1, -1};
    int mode = GetMapMode(dc);

    GetWindowExtEx(dc, &window);
    GetViewportExtEx(dc, &viewport);
    GetWindowOrgEx(dc, &window_origin);
    GetViewportOrgEx(dc, &viewport_origin);
    probe_start("state");
    probe_str("f", name);
    probe_s32("m", mode);
    probe_point("we", window.cx, window.cy);
    probe_point("ve", viewport.cx, viewport.cy);
    probe_point("wo", window_origin.x, window_origin.y);
    probe_point("vo", viewport_origin.x, viewport_origin.y);
    probe_end();
}

static void q119_mode(const char *name, HDC dc, int mode)
{
    int old;

    q119_arm();
    old = SetMapMode(dc, mode);
    probe_start("mode");
    probe_str("f", name);
    probe_s32("to", mode);
    probe_s32("r", old);
    q119_error();
    probe_end();
    q119_state(name, dc);
}

typedef BOOL(WINAPI *Q119Extent)(HDC, int, int, SIZE *);

static void q119_extent(const char *name, Q119Extent call, HDC dc, int x, int y)
{
    SIZE old = {-77, -77};
    BOOL answer;

    q119_arm();
    answer = call(dc, x, y, &old);
    probe_start("ext");
    probe_str("f", name);
    probe_point("to", x, y);
    probe_s32("r", answer);
    probe_point("old", old.cx, old.cy);
    q119_error();
    probe_end();
    q119_state(name, dc);
}

typedef BOOL(WINAPI *Q119Scale)(HDC, int, int, int, int, SIZE *);

static void q119_scale(const char *name, Q119Scale call, HDC dc, int xn, int xd, int yn, int yd)
{
    SIZE old = {-77, -77};
    BOOL answer;

    q119_arm();
    answer = call(dc, xn, xd, yn, yd, &old);
    probe_start("scale");
    probe_str("f", name);
    probe_point("x", xn, xd);
    probe_point("y", yn, yd);
    probe_s32("r", answer);
    probe_point("old", old.cx, old.cy);
    q119_error();
    probe_end();
    q119_state(name, dc);
}

static void q119_point(const char *name, HDC dc, long x, long y)
{
    POINT device;
    POINT logical;
    BOOL to_device;
    BOOL to_logical;

    device.x = x;
    device.y = y;
    logical = device;
    q119_arm();
    to_device = LPtoDP(dc, &device, 1);
    to_logical = DPtoLP(dc, &logical, 1);
    probe_start("pt");
    probe_str("f", name);
    probe_point("p", x, y);
    probe_s32("r", to_device);
    probe_point("dp", device.x, device.y);
    probe_s32("r2", to_logical);
    probe_point("lp", logical.x, logical.y);
    q119_error();
    probe_end();
}

/* Every x of a run through LPtoDP and DPtoLP, eight to a line. */
static void q119_run(const char *name, HDC dc, long first, long count)
{
    static const char *const keys[8] = {"a", "b", "c", "d", "e", "f", "g", "h"};
    long index;
    int way;

    for (way = 0; way < 2; way++) {
        for (index = 0; index < count; index++) {
            POINT point;

            point.x = first + index;
            point.y = first + index;
            if (way == 0) {
                LPtoDP(dc, &point, 1);
            } else {
                DPtoLP(dc, &point, 1);
            }
            if (index % 8 == 0) {
                probe_start(way == 0 ? "l2d" : "d2l");
                probe_str("n", name);
                probe_s32("i", first + index);
            }
            probe_point(keys[index % 8], point.x, point.y);
            if (index % 8 == 7 || index == count - 1) {
                probe_end();
            }
        }
    }
}

static void q119_modes(HDC dc)
{
    static const char *const names[] = {"zero", "text",   "lometric",  "himetric",    "loenglish",
                                        "hieng", "twips", "isotropic", "anisotropic", "nine"};
    static const long points[] = {1, 2, 10, 100, 254, 1000, -7, -1000, 32767, 32768, 100000};
    int mode;
    DWORD index;

    probe_phase("modes");
    q119_state("new", dc);
    for (mode = 0; mode < (int) Q119_COUNT_OF(names); mode++) {
        q119_mode(names[mode], dc, mode);
        if (mode >= 1 && mode <= 8) {
            for (index = 0; index < Q119_COUNT_OF(points); index++) {
                q119_point(names[mode], dc, points[index], -points[index]);
            }
        }
        q119_mode("back", dc, MM_TEXT);
    }
    /* What anisotropic keeps of the mode before it. */
    probe_phase("kept");
    for (mode = 1; mode <= 7; mode++) {
        SetMapMode(dc, mode);
        q119_mode(names[mode], dc, MM_ANISOTROPIC);
        SetMapMode(dc, MM_TEXT);
    }
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, 300, 200, NULL);
    SetViewportExtEx(dc, 30, -40, NULL);
    q119_mode("same again", dc, MM_ANISOTROPIC);
    q119_mode("to isotropic", dc, MM_ISOTROPIC);
    q119_mode("to twips", dc, MM_TWIPS);
    q119_mode("and back", dc, MM_ANISOTROPIC);
    q119_mode("text", dc, MM_TEXT);
}

static void q119_extents(HDC dc)
{
    static const int modes[] = {MM_TEXT, MM_LOMETRIC, MM_ISOTROPIC, MM_ANISOTROPIC};
    static const char *const names[] = {"text", "lometric", "isotropic", "aniso"};
    DWORD index;

    for (index = 0; index < Q119_COUNT_OF(modes); index++) {
        probe_phase(names[index]);
        SetMapMode(dc, modes[index]);
        q119_extent("window", SetWindowExtEx, dc, 1000, 1000);
        q119_extent("view", SetViewportExtEx, dc, 100, 50);
        q119_extent("view", SetViewportExtEx, dc, 50, 100);
        q119_extent("view", SetViewportExtEx, dc, 60, -60);
        q119_extent("window", SetWindowExtEx, dc, 1000, 500);
        q119_extent("window", SetWindowExtEx, dc, 500, -1000);
        q119_extent("window", SetWindowExtEx, dc, 0, 100);
        q119_extent("window", SetWindowExtEx, dc, 100, 0);
        q119_extent("view", SetViewportExtEx, dc, 0, 0);
        q119_extent("view", SetViewportExtEx, dc, 40000, 40000);
        q119_extent("window", SetWindowExtEx, dc, 65536, 65537);
        SetMapMode(dc, MM_TEXT);
        SetMapMode(dc, modes[index]);
        SetWindowExtEx(dc, 100, 100, NULL);
        SetViewportExtEx(dc, 30, 20, NULL);
        q119_scale("window", ScaleWindowExtEx, dc, 3, 2, 1, 3);
        q119_scale("view", ScaleViewportExtEx, dc, 2, 1, -3, 2);
        q119_scale("window", ScaleWindowExtEx, dc, 1, 1000, 1, 1);
        q119_scale("view", ScaleViewportExtEx, dc, 1, 0, 1, 1);
        SetMapMode(dc, MM_TEXT);
    }
}

typedef struct Q119Mapping
{
    const char *name;
    int window_x;
    int window_y;
    int viewport_x;
    int viewport_y;
    int window_origin_x;
    int window_origin_y;
    int viewport_origin_x;
    int viewport_origin_y;
} Q119Mapping;

static void q119_map(HDC dc, const Q119Mapping *mapping)
{
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, mapping->window_x, mapping->window_y, NULL);
    SetViewportExtEx(dc, mapping->viewport_x, mapping->viewport_y, NULL);
    SetWindowOrgEx(dc, mapping->window_origin_x, mapping->window_origin_y, NULL);
    SetViewportOrgEx(dc, mapping->viewport_origin_x, mapping->viewport_origin_y, NULL);
}

static void q119_unmap(HDC dc)
{
    SetMapMode(dc, MM_TEXT);
    SetWindowOrgEx(dc, 0, 0, NULL);
    SetViewportOrgEx(dc, 0, 0, NULL);
}

static void q119_rounding(HDC dc)
{
    static const Q119Mapping mappings[] = {
        {"third", 3, 3, 1, -1, 0, 0, 0, 0},     {"half", 2, 2, 1, -1, 0, 0, 0, 0},
        {"more", 2, 2, 3, -3, 0, 0, 0, 0},      {"flip", -4, 4, 3, 3, 0, 0, 0, 0},
        {"moved", 4, 4, 3, -3, 1, 1, 0, 0},     {"placed", 4, 4, 3, -3, 0, 0, 5, 5},
        {"icon", 1270, 1270, 48, -48, 0, 0, 0, 48},
        {"same", 7, 7, 7, 7, 0, 0, 0, 0},
    };
    static const long large[] = {1269, 1270, 16935, 32766, -32768, -32769, 65535, 65536, 70000,
                                 0x7FFFFFFFL};
    DWORD index;
    DWORD at;

    probe_phase("rounding");
    for (index = 0; index < Q119_COUNT_OF(mappings); index++) {
        q119_map(dc, &mappings[index]);
        q119_run(mappings[index].name, dc, -8, 24);
        for (at = 0; at < Q119_COUNT_OF(large); at++) {
            q119_point(mappings[index].name, dc, large[at], large[at]);
        }
    }
    /* Products past 32 bits, and answers past 16. */
    probe_phase("large");
    {
        static const Q119Mapping big = {"big", 30000, 30000, 29999, -29999, 0, 0, 0, 0};
        static const Q119Mapping grow = {"grow", 1, 1, 1000, -1000, 0, 0, 0, 0};
        static const Q119Mapping far1 = {"far", 1, 1, 1, 1, -30000, 30000, 30000, -30000};

        q119_map(dc, &big);
        q119_point("big", dc, 30000, -30000);
        q119_point("big", dc, 32767, -32768L);
        q119_map(dc, &grow);
        q119_point("grow", dc, 32, -32);
        q119_point("grow", dc, 33, -33);
        q119_point("grow", dc, 100, 3000);
        q119_map(dc, &far1);
        q119_point("far", dc, 1, 1);
        q119_point("far", dc, 30000, -30000);
    }
    q119_unmap(dc);
}

static void q119_moves(HDC dc)
{
    static const Q119Mapping mapping = {"m", 10, 10, 15, -15, 1, 2, 3, 28};
    POINT old = {-77, -77};
    int saved;

    probe_phase("moves");
    q119_map(dc, &mapping);
    q119_state("set", dc);
    OffsetWindowOrgEx(dc, 4, 5, &old);
    q119_state("window by 4 5", dc);
    OffsetViewportOrgEx(dc, 6, -7, &old);
    q119_state("view by 6 -7", dc);
    q119_run("moved", dc, 0, 8);
    saved = SaveDC(dc);
    SetMapMode(dc, MM_TEXT);
    q119_state("text", dc);
    SetWindowOrgEx(dc, 0, 0, NULL);
    RestoreDC(dc, saved);
    q119_state("restored", dc);
    q119_unmap(dc);
}

static void q119_map_entry(void)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);

    probe_env("start");
    q119_modes(dc);
    q119_extents(dc);
    q119_rounding(dc);
    q119_moves(dc);
    probe_phase("screen");
    q119_state("new", screen);
    q119_mode("lometric", screen, MM_LOMETRIC);
    q119_point("lometric", screen, 1000, -1000);
    q119_mode("back", screen, MM_TEXT);
    probe_phase("bad");
    q119_mode("none", NULL, MM_LOMETRIC);
    q119_extent("none", SetWindowExtEx, NULL, 10, 10);
    q119_point("none", NULL, 10, 10);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
}

/* Upright, upside down, and each at a scale of its own on each axis. */
static const Q119Mapping q119_drawn[] = {
    {"plain", 1, 1, 1, 1, 0, 0, 0, 0},
    {"up", 10, 10, 15, 15, 0, 0, 1, 1},
    {"down", 10, 10, 15, -15, 0, 0, 1, 30},
    {"small", 100, 100, 9, -7, 0, 0, 2, 29},
    {"left", 10, 10, -15, 15, 0, 0, 46, 1},
};

/* A mapping's own units for a length of about n sixteenths of the bitmap. */
static int q119_x(const Q119Mapping *mapping, int sixteenths)
{
    int device = sixteenths * Q119_WIDTH / 16;
    int scale = mapping->viewport_x < 0 ? -mapping->viewport_x : mapping->viewport_x;

    return device * mapping->window_x / scale;
}

static int q119_y(const Q119Mapping *mapping, int sixteenths)
{
    int device = sixteenths * Q119_HEIGHT / 16;
    int scale = mapping->viewport_y < 0 ? -mapping->viewport_y : mapping->viewport_y;

    return device * mapping->window_y / scale;
}

typedef struct Q119Board
{
    HDC dc;
    HDC picture;
    HBRUSH brush;
    HPEN pen;
    HICON icon;
} Q119Board;

typedef void (*Q119Draw)(const Q119Board *board, const Q119Mapping *m);

static void q119_rectangle(const Q119Board *board, const Q119Mapping *m)
{
    Rectangle(board->dc, q119_x(m, 2), q119_y(m, 2), q119_x(m, 12), q119_y(m, 11));
}

static void q119_borderless(const Q119Board *board, const Q119Mapping *m)
{
    HGDIOBJ old = SelectObject(board->dc, GetStockObject(NULL_PEN));

    Rectangle(board->dc, q119_x(m, 2), q119_y(m, 2), q119_x(m, 12), q119_y(m, 11));
    SelectObject(board->dc, old);
}

static void q119_ellipse(const Q119Board *board, const Q119Mapping *m)
{
    Ellipse(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 14), q119_y(m, 13));
}

static void q119_round(const Q119Board *board, const Q119Mapping *m)
{
    RoundRect(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 14), q119_y(m, 13), q119_x(m, 5),
              q119_y(m, 6));
}

static void q119_arc(const Q119Board *board, const Q119Mapping *m)
{
    Arc(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 14), q119_y(m, 13), q119_x(m, 14),
        q119_y(m, 5), q119_x(m, 2), q119_y(m, 1));
}

typedef BOOL(WINAPI *Q119Slice)(HDC, int, int, int, int, int, int, int, int);
typedef BOOL(WINAPI *Q119Frame)(HDC, HRGN, HBRUSH, int, int);

static FARPROC q119_find(const char *name)
{
    FARPROC call = GetProcAddress(GetModuleHandle("GDI32.DLL"), name);

    if (call == NULL) {
        probe_start("absent");
        probe_str("f", name);
        probe_end();
    }
    return call;
}

static void q119_slice(const char *name, const Q119Board *board, const Q119Mapping *m)
{
    Q119Slice slice = (Q119Slice) q119_find(name);

    if (slice == NULL) {
        return;
    }
    slice(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 14), q119_y(m, 13), q119_x(m, 14),
          q119_y(m, 5), q119_x(m, 2), q119_y(m, 1));
}

static void q119_chord(const Q119Board *board, const Q119Mapping *m)
{
    q119_slice("Chord", board, m);
}

static void q119_pie(const Q119Board *board, const Q119Mapping *m)
{
    q119_slice("Pie", board, m);
}

static void q119_framed(const Q119Board *board, const Q119Mapping *m)
{
    Q119Frame frame = (Q119Frame) q119_find("FrameRgn");
    HRGN region = CreateRectRgn(q119_x(m, 1), q119_y(m, 1), q119_x(m, 12), q119_y(m, 12));

    if (frame != NULL) {
        frame(board->dc, region, (HBRUSH) GetStockObject(BLACK_BRUSH), q119_x(m, 1), q119_y(m, 1));
    }
    DeleteObject(region);
}

static void q119_lines(const Q119Board *board, const Q119Mapping *m)
{
    POINT where = {-77, -77};

    MoveToEx(board->dc, q119_x(m, 1), q119_y(m, 1), NULL);
    LineTo(board->dc, q119_x(m, 13), q119_y(m, 5));
    LineTo(board->dc, q119_x(m, 13), q119_y(m, 12));
    LineTo(board->dc, q119_x(m, 1), q119_y(m, 12));
    GetCurrentPositionEx(board->dc, &where);
    probe_start("at");
    probe_point("p", where.x, where.y);
    probe_end();
}

static void q119_polygon(const Q119Board *board, const Q119Mapping *m)
{
    POINT points[4];

    points[0].x = q119_x(m, 7);
    points[0].y = q119_y(m, 1);
    points[1].x = q119_x(m, 14);
    points[1].y = q119_y(m, 8);
    points[2].x = q119_x(m, 5);
    points[2].y = q119_y(m, 13);
    points[3].x = q119_x(m, 1);
    points[3].y = q119_y(m, 4);
    Polygon(board->dc, points, 4);
    PolyBezier(board->dc, points, 4);
}

static void q119_points(const Q119Board *board, const Q119Mapping *m)
{
    int index;

    for (index = 1; index < 14; index++) {
        COLORREF answer = SetPixel(board->dc, q119_x(m, index), q119_y(m, index), RGB(255, 0, 0));

        if (index == 3) {
            probe_start("set");
            probe_hex("r", answer);
            probe_hex("get", GetPixel(board->dc, q119_x(m, index), q119_y(m, index)));
            probe_hex("off", GetPixel(board->dc, q119_x(m, 40), q119_y(m, 40)));
            probe_end();
        }
    }
}

static void q119_patblt(const Q119Board *board, const Q119Mapping *m)
{
    HGDIOBJ old = SelectObject(board->dc, board->brush);

    PatBlt(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 4), q119_y(m, 5), PATCOPY);
    PatBlt(board->dc, q119_x(m, 11), q119_y(m, 13), -q119_x(m, 4), -q119_y(m, 5), PATCOPY);
    SelectObject(board->dc, old);
}

static void q119_fills(const Q119Board *board, const Q119Mapping *m)
{
    RECT rect;

    SetRect(&rect, q119_x(m, 1), q119_y(m, 1), q119_x(m, 5), q119_y(m, 6));
    FillRect(board->dc, &rect, board->brush);
    SetRect(&rect, q119_x(m, 6), q119_y(m, 1), q119_x(m, 10), q119_y(m, 6));
    FrameRect(board->dc, &rect, (HBRUSH) GetStockObject(BLACK_BRUSH));
    SetRect(&rect, q119_x(m, 1), q119_y(m, 8), q119_x(m, 5), q119_y(m, 13));
    InvertRect(board->dc, &rect);
    SetRect(&rect, q119_x(m, 6), q119_y(m, 8), q119_x(m, 10), q119_y(m, 13));
    DrawFocusRect(board->dc, &rect);
    SetRect(&rect, q119_x(m, 11), q119_y(m, 1), q119_x(m, 15), q119_y(m, 6));
    DrawEdge(board->dc, &rect, EDGE_RAISED, BF_RECT);
    SetRect(&rect, q119_x(m, 11), q119_y(m, 8), q119_x(m, 15), q119_y(m, 13));
    DrawFrameControl(board->dc, &rect, DFC_BUTTON, DFCS_BUTTONPUSH);
}

static void q119_opaque(const Q119Board *board, const Q119Mapping *m)
{
    RECT rect;

    SetRect(&rect, q119_x(m, 1), q119_y(m, 1), q119_x(m, 9), q119_y(m, 7));
    SetBkColor(board->dc, RGB(0, 128, 0));
    ExtTextOut(board->dc, 0, 0, ETO_OPAQUE, &rect, "", 0, NULL);
    SetBkColor(board->dc, RGB(255, 255, 255));
}

/* The picture is 12 by 8 pixels, each row and column told apart. */
static void q119_bitblt(const Q119Board *board, const Q119Mapping *m)
{
    BitBlt(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 4), q119_y(m, 4), board->picture, 0, 0,
           SRCCOPY);
    BitBlt(board->dc, q119_x(m, 6), q119_y(m, 1), 12, 8, board->picture, 0, 0, SRCCOPY);
}

static void q119_stretch(const Q119Board *board, const Q119Mapping *m)
{
    StretchBlt(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 12), q119_y(m, 12), board->picture,
               0, 0, 12, 8, SRCCOPY);
}

/* The other way: the board plain, the picture's own DC mapped. */
static void q119_from(const Q119Board *board, const Q119Mapping *m)
{
    int saved = SaveDC(board->dc);
    int left = 12 * m->window_x / (m->viewport_x < 0 ? -m->viewport_x : m->viewport_x);
    int top = 8 * m->window_y / (m->viewport_y < 0 ? -m->viewport_y : m->viewport_y);

    q119_unmap(board->dc);
    q119_map(board->picture, m);
    SetViewportOrgEx(board->picture, m->viewport_x < 0 ? 12 : 0, m->viewport_y < 0 ? 8 : 0, NULL);
    /* As pictures are drawn: from the last row, one short of the edge, upwards. */
    StretchBlt(board->dc, 2, 2, 12, 8, board->picture, 0, top - 1, left, -top, SRCCOPY);
    StretchBlt(board->dc, 18, 2, 24, 16, board->picture, 0, 0, left, top, SRCCOPY);
    BitBlt(board->dc, 2, 20, 12, 8, board->picture, 0, 0, SRCCOPY);
    q119_unmap(board->picture);
    RestoreDC(board->dc, saved);
}

static void q119_icon(const Q119Board *board, const Q119Mapping *m)
{
    DrawIconEx(board->dc, q119_x(m, 1), q119_y(m, 1), board->icon, 0, 0, 0, NULL, DI_NORMAL);
    DrawIconEx(board->dc, q119_x(m, 9), q119_y(m, 5), board->icon, q119_x(m, 5), q119_y(m, 7), 0,
               NULL, DI_NORMAL);
}

static void q119_dib(const Q119Board *board, const Q119Mapping *m)
{
    static BYTE bits[4 * 4 * 3];
    BITMAPINFO info;
    int index;

    for (index = 0; index < 48; index++) {
        bits[index] = (BYTE) (index * 5);
    }
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = 4;
    info.bmiHeader.biHeight = 4;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    StretchDIBits(board->dc, q119_x(m, 1), q119_y(m, 1), q119_x(m, 6), q119_y(m, 6), 0, 0, 4, 4,
                  bits, &info, DIB_RGB_COLORS, SRCCOPY);
    SetDIBitsToDevice(board->dc, q119_x(m, 9), q119_y(m, 8), 4, 4, 0, 0, 0, 4, bits, &info,
                      DIB_RGB_COLORS);
}

static HBITMAP q119_make_picture(HDC picture)
{
    HBITMAP bitmap = CreateBitmap(12, 8, GetDeviceCaps(picture, PLANES),
                                  GetDeviceCaps(picture, BITSPIXEL), NULL);
    int x;
    int y;

    SelectObject(picture, bitmap);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 12; x++) {
            SetPixel(picture, x, y, RGB(x * 20, y * 30, (x + y) % 2 ? 255 : 0));
        }
    }
    return bitmap;
}

static HICON q119_make_icon(void)
{
    static BYTE mask[16 * 2];
    static BYTE colour[16 * 2];
    int y;

    /* A square of 8 by 8 with its first quarter black: which way up it goes shows. */
    for (y = 0; y < 16; y++) {
        mask[y * 2] = (BYTE) (y < 8 ? 0x00 : 0xFF);
        mask[y * 2 + 1] = 0xFF;
        colour[y * 2] = (BYTE) (y < 4 ? 0x0F : y < 8 ? 0xFF : 0x00);
        colour[y * 2 + 1] = 0x00;
    }
    return CreateIcon(GetModuleHandle(NULL), 16, 16, 1, 1, mask, colour);
}

static void q119_clear(HDC dc)
{
    PatBlt(dc, 0, 0, Q119_WIDTH, Q119_HEIGHT, WHITENESS);
}

typedef struct Q119Drawing
{
    const char *name;
    Q119Draw draw;
} Q119Drawing;

static void q119_draw_all(const Q119Drawing *drawings, DWORD count)
{
    HDC screen = GetDC(NULL);
    Q119Board board;
    HBITMAP bitmap;
    HBITMAP picture;
    DWORD mapping;
    DWORD drawing;

    probe_env("start");
    board.dc = CreateCompatibleDC(screen);
    board.picture = CreateCompatibleDC(screen);
    bitmap = CreateCompatibleBitmap(screen, Q119_WIDTH, Q119_HEIGHT);
    SelectObject(board.dc, bitmap);
    picture = q119_make_picture(board.picture);
    board.brush = CreateSolidBrush(RGB(0, 0, 255));
    board.pen = CreatePen(PS_SOLID, 0, RGB(0, 0, 0));
    board.icon = q119_make_icon();
    SetStretchBltMode(board.dc, COLORONCOLOR);
    for (mapping = 0; mapping < Q119_COUNT_OF(q119_drawn); mapping++) {
        const Q119Mapping *m = &q119_drawn[mapping];

        probe_phase(m->name);
        for (drawing = 0; drawing < count; drawing++) {
            HGDIOBJ old_brush = SelectObject(board.dc, GetStockObject(LTGRAY_BRUSH));
            HGDIOBJ old_pen = SelectObject(board.dc, board.pen);

            q119_clear(board.dc);
            q119_map(board.dc, m);
            drawings[drawing].draw(&board, m);
            q119_unmap(board.dc);
            SelectObject(board.dc, old_pen);
            SelectObject(board.dc, old_brush);
            GdiFlush();
            probe_px_dc(drawings[drawing].name, board.dc, 0, 0, Q119_WIDTH, Q119_HEIGHT);
        }
    }
    DestroyIcon(board.icon);
    DeleteObject(board.pen);
    DeleteObject(board.brush);
    DeleteDC(board.picture);
    DeleteDC(board.dc);
    DeleteObject(picture);
    DeleteObject(bitmap);
    ReleaseDC(NULL, screen);
}

static void q119_draw_entry(void)
{
    static const Q119Drawing drawings[] = {
        {"rect", q119_rectangle}, {"nopen", q119_borderless}, {"ellipse", q119_ellipse},
        {"round", q119_round},    {"arc", q119_arc},          {"lines", q119_lines},
        {"polygon", q119_polygon}, {"points", q119_points},   {"patblt", q119_patblt},
        {"fills", q119_fills},    {"opaque", q119_opaque},    {"bitblt", q119_bitblt},
        {"stretch", q119_stretch}, {"from", q119_from},       {"icon", q119_icon},
        {"dib", q119_dib},
    };

    q119_draw_all(drawings, Q119_COUNT_OF(drawings));
}

static void q119_extra_entry(void)
{
    static const Q119Drawing drawings[] = {
        {"chord", q119_chord},
        {"pie", q119_pie},
        {"framergn", q119_framed},
    };

    q119_draw_all(drawings, Q119_COUNT_OF(drawings));
}

static void q119_metrics(const char *name, HDC dc)
{
    TEXTMETRIC metrics;
    SIZE extent = {-1, -1};
    int widths[2];
    BOOL answer;

    probe_zero(&metrics, sizeof(metrics));
    q119_arm();
    answer = GetTextMetrics(dc, &metrics);
    probe_start("tm");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_s32("h", metrics.tmHeight);
    probe_s32("asc", metrics.tmAscent);
    probe_s32("desc", metrics.tmDescent);
    probe_s32("il", metrics.tmInternalLeading);
    probe_s32("el", metrics.tmExternalLeading);
    probe_s32("ave", metrics.tmAveCharWidth);
    probe_s32("max", metrics.tmMaxCharWidth);
    probe_s32("over", metrics.tmOverhang);
    probe_s32("ax", metrics.tmDigitizedAspectX);
    probe_end();
    widths[0] = -1;
    widths[1] = -1;
    answer = GetTextExtentPoint32(dc, "Mapped i", 8, &extent);
    GetCharWidth(dc, 'M', 'N', widths);
    probe_start("te");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_point("n", extent.cx, extent.cy);
    probe_point("w", widths[0], widths[1]);
    q119_error();
    probe_end();
}

/* Text's ink and place, the current position taken along or not. */
static void q119_place(const char *name, HDC dc, const Q119Mapping *m, UINT align)
{
    RECT all;
    POINT where = {-77, -77};
    UINT old = SetTextAlign(dc, align);

    MoveToEx(dc, q119_x(m, 8), q119_y(m, 8), NULL);
    TextOut(dc, q119_x(m, 8), q119_y(m, 8), "Hi", 2);
    GetCurrentPositionEx(dc, &where);
    SetTextAlign(dc, old);
    q119_unmap(dc);
    SetRect(&all, 0, 0, Q119_WIDTH, Q119_HEIGHT);
    probe_px_ink(name, dc, &all, RGB(255, 255, 255));
    probe_start("pos");
    probe_hex("ta", align);
    probe_point("p", where.x, where.y);
    probe_end();
    q119_clear(dc);
    q119_map(dc, m);
}

static void q119_fonts(HDC dc, const Q119Mapping *m)
{
    static const int heights[] = {13, -11, 24, 0};
    static const char *const names[] = {"h13", "h-11", "h24", "h0"};
    static const UINT aligns[] = {TA_LEFT | TA_TOP, TA_BASELINE, TA_BOTTOM, TA_RIGHT, TA_CENTER,
                                  TA_UPDATECP};
    DWORD index;

    q119_clear(dc);
    q119_map(dc, m);
    q119_metrics("system", dc);
    for (index = 0; index < Q119_COUNT_OF(heights); index++) {
        HFONT font;
        HGDIOBJ old;

        /* About as many pixels in each mapping: a height in the mapping's own units. */
        font = CreateFont(q119_y(m, heights[index]) / 2, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET,
                          0, 0, 0, 0, "MS Sans Serif");
        old = SelectObject(dc, font);
        q119_metrics(names[index], dc);
        SelectObject(dc, old);
        DeleteObject(font);
    }
    SelectObject(dc, GetStockObject(ANSI_VAR_FONT));
    q119_metrics("ansivar", dc);
    for (index = 0; index < Q119_COUNT_OF(aligns); index++) {
        q119_place("text", dc, m, aligns[index]);
    }
    {
        RECT rect;
        RECT all;
        int answer;

        SetRect(&rect, q119_x(m, 1), q119_y(m, 1), q119_x(m, 15), q119_y(m, 15));
        answer = DrawText(dc, "Hi", 2, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        probe_start("dt");
        probe_s32("r", answer);
        probe_rect("rc", &rect);
        answer = DrawText(dc, "Hi", 2, &rect, DT_CALCRECT);
        probe_s32("r2", answer);
        probe_rect("calc", &rect);
        probe_end();
        q119_unmap(dc);
        SetRect(&all, 0, 0, Q119_WIDTH, Q119_HEIGHT);
        probe_px_ink("drawtext", dc, &all, RGB(255, 255, 255));
    }
    SelectObject(dc, GetStockObject(SYSTEM_FONT));
}

static void q119_pens(HDC dc, const Q119Mapping *m)
{
    static const int widths[] = {0, 1, 2, 3, 6, 20};
    static const char *const names[] = {"w0", "w1", "w2", "w3", "w6", "w20"};
    RECT all;
    DWORD index;

    SetRect(&all, 0, 0, Q119_WIDTH, Q119_HEIGHT);
    for (index = 0; index < Q119_COUNT_OF(widths); index++) {
        HPEN pen = CreatePen(PS_SOLID, widths[index], RGB(0, 0, 0));
        HGDIOBJ old = SelectObject(dc, pen);

        q119_clear(dc);
        q119_map(dc, m);
        MoveToEx(dc, q119_x(m, 3), q119_y(m, 5), NULL);
        LineTo(dc, q119_x(m, 11), q119_y(m, 5));
        q119_unmap(dc);
        probe_px_ink(names[index], dc, &all, RGB(255, 255, 255));
        q119_clear(dc);
        q119_map(dc, m);
        MoveToEx(dc, q119_x(m, 5), q119_y(m, 3), NULL);
        LineTo(dc, q119_x(m, 5), q119_y(m, 11));
        q119_unmap(dc);
        probe_px_ink(names[index], dc, &all, RGB(255, 255, 255));
        SelectObject(dc, old);
        DeleteObject(pen);
    }
}

static void q119_box(const char *name, HDC dc)
{
    RECT box = {-77, -77, -77, -77};
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    RECT device = {-77, -77, -77, -77};
    int kind = GetClipBox(dc, &box);
    int has = GetClipRgn(dc, region);

    GetRgnBox(region, &device);
    probe_start("clip");
    probe_str("f", name);
    probe_s32("r", kind);
    probe_rect("box", &box);
    probe_s32("has", has);
    probe_rect("dev", &device);
    probe_end();
    DeleteObject(region);
}

static void q119_clip(HDC dc, const Q119Mapping *m)
{
    HRGN region = CreateRectRgn(5, 6, 30, 20);
    RECT rect;
    RECT all;

    SetRect(&all, 0, 0, Q119_WIDTH, Q119_HEIGHT);
    q119_clear(dc);
    q119_map(dc, m);
    q119_box("whole", dc);
    SelectClipRgn(dc, region);
    q119_box("region", dc);
    probe_start("visible");
    probe_s32("in", PtVisible(dc, q119_x(m, 4), q119_y(m, 5)));
    probe_s32("out", PtVisible(dc, q119_x(m, 14), q119_y(m, 14)));
    SetRect(&rect, q119_x(m, 4), q119_y(m, 5), q119_x(m, 6), q119_y(m, 7));
    probe_s32("rin", RectVisible(dc, &rect));
    SetRect(&rect, q119_x(m, 13), q119_y(m, 13), q119_x(m, 15), q119_y(m, 15));
    probe_s32("rout", RectVisible(dc, &rect));
    probe_end();
    IntersectClipRect(dc, q119_x(m, 3), q119_y(m, 4), q119_x(m, 7), q119_y(m, 8));
    q119_box("cut", dc);
    ExcludeClipRect(dc, q119_x(m, 3), q119_y(m, 4), q119_x(m, 5), q119_y(m, 8));
    q119_box("less", dc);
    OffsetClipRgn(dc, q119_x(m, 2), q119_y(m, 1));
    q119_box("moved", dc);
    PatBlt(dc, q119_x(m, -20), q119_y(m, -20), q119_x(m, 60), q119_y(m, 60), BLACKNESS);
    SelectClipRgn(dc, NULL);
    q119_unmap(dc);
    probe_px_ink("clipped", dc, &all, RGB(255, 255, 255));
    q119_clear(dc);
    q119_map(dc, m);
    FillRgn(dc, region, (HBRUSH) GetStockObject(BLACK_BRUSH));
    q119_unmap(dc);
    probe_px_ink("fillrgn", dc, &all, RGB(255, 255, 255));
    q119_clear(dc);
    DeleteObject(region);
}

static void q119_text_entry(void)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, Q119_WIDTH, Q119_HEIGHT);
    DWORD index;

    probe_env("start");
    SelectObject(dc, bitmap);
    for (index = 0; index < Q119_COUNT_OF(q119_drawn); index++) {
        probe_phase(q119_drawn[index].name);
        q119_fonts(dc, &q119_drawn[index]);
        q119_pens(dc, &q119_drawn[index]);
        q119_clip(dc, &q119_drawn[index]);
    }
    DeleteDC(dc);
    DeleteObject(bitmap);
    ReleaseDC(NULL, screen);
}

typedef struct Q119Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q119Entry;

static const Q119Entry q119_entries[] = {
    {"/map", "Q119MAP", q119_map_entry},
    {"/draw", "Q119MDR", q119_draw_entry},
    {"/text", "Q119MTX", q119_text_entry},
    {"/extra", "Q119MEX", q119_extra_entry},
};

void w95t_entry(void)
{
    DWORD index;

    for (index = 0; index < Q119_COUNT_OF(q119_entries); index++) {
        if (probe_has_argument(q119_entries[index].argument)) {
            break;
        }
    }
    if (index == Q119_COUNT_OF(q119_entries)) {
        index = 0;
    }
    probe_begin(q119_entries[index].id);
    probe_no_fault_box();
    q119_entries[index].run();
    probe_finish();
}
