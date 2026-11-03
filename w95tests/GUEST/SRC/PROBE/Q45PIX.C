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
 * Drawing rules this kernel guesses at, read on Windows 95: buttons' glyphs
 * and group boxes, scroll arrows of every size, the scroll track's pattern,
 * ellipses and wide pens, pen styles, the caret, item text, frame controls
 * and diagonal edges.
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 620x440, COLOR_BTNFACE) holds the
 * controls; shapes are drawn in a 64x64 memory DC. No input. m is traced (S,
 * D, G, R), so the colour messages controls ask show. What would be Windows
 * 95's own glyph is measured in the probe and printed as numbers: an arrow's
 * box, a run of ink per row of an ellipse (first column and length in base
 * 36, two characters a row, top half only: they are symmetric), dash
 * patterns as '#' and '.'. Strips (PROBEPX's letters) only of frames, edges
 * and patterns.
 *
 * The caret's blink time is set long while it is read, and put back at once.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q45_ID "Q45PIX"
#define Q45_DC 64

/* Newer than the VC++ 2.0 headers. */
#define Q45_DFC_CAPTION 1
#define Q45_DFC_MENU 2
#define Q45_DFC_SCROLL 3
#define Q45_DFC_BUTTON 4
#define Q45_DFCS_SCROLLUP 0x0000
#define Q45_DFCS_SCROLLDOWN 0x0001
#define Q45_DFCS_SCROLLLEFT 0x0002
#define Q45_DFCS_SCROLLRIGHT 0x0003
#define Q45_DFCS_BUTTONRADIO 0x0004
#define Q45_DFCS_CHECKED 0x0400
#define Q45_DFCS_PUSHED 0x0200
#define Q45_DFCS_INACTIVE 0x0100
#define Q45_EDGE_RAISED 0x0005
#define Q45_BF_RECT 0x000F
#define Q45_BF_DIAGONAL_ENDTOPRIGHT 0x0016
#define Q45_BF_DIAGONAL_ENDBOTTOMLEFT 0x0019
#define Q45_BST_INDETERMINATE 2

static const char q45_digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";

static HINSTANCE q45_instance;
static HWND q45_m;
static HDC q45_screen;
static HDC q45_dc;
static HBITMAP q45_bitmap;
static HGDIOBJ q45_old_bitmap;

/* ---- helpers --------------------------------------------------------------- */

static void q45_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void q45_clear(COLORREF colour)
{
    RECT all;
    HBRUSH brush = CreateSolidBrush(colour);

    q45_rect(&all, 0, 0, Q45_DC, Q45_DC);
    FillRect(q45_dc, &all, brush);
    DeleteObject(brush);
}

static HWND q45_child(LPCSTR class_name, LPCSTR text, DWORD style, int x, int y, int width,
                      int height)
{
    return CreateWindowExA(0, class_name, text, WS_CHILD | WS_VISIBLE | style, x, y, width, height,
                           q45_m, NULL, q45_instance, NULL);
}

/* Screen pixels of a window's top-left corner, w by h. */
static void q45_corner(const char *name, HWND window, long width, long height)
{
    RECT rect;

    GetWindowRect(window, &rect);
    probe_px_screen(name, rect.left, rect.top, width, height);
}

/* The box of black pixels inside a rectangle of the memory DC. */
static void q45_black_box(const char *tag, const char *name, long left, long top, long right,
                          long bottom)
{
    RECT box;
    DWORD count = 0;
    long x;
    long y;

    q45_rect(&box, right, bottom, left, top);
    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++) {
            if (GetPixel(q45_dc, x, y) == RGB(0, 0, 0)) {
                count++;
                if (x < box.left) {
                    box.left = x;
                }
                if (y < box.top) {
                    box.top = y;
                }
                if (x + 1 > box.right) {
                    box.right = x + 1;
                }
                if (y + 1 > box.bottom) {
                    box.bottom = y + 1;
                }
            }
        }
    }
    if (count == 0) {
        q45_rect(&box, 0, 0, 0, 0);
    }
    probe_start(tag);
    probe_str("f", name);
    probe_rect("box", &box);
    probe_u32("n", count);
    probe_end();
}

/* ---- buttons ------------------------------------------------------------------ */

static void q45_buttons(void)
{
    HWND checked = q45_child("Button", "", BS_RADIOBUTTON, 10, 10, 20, 20);
    HWND unchecked = q45_child("Button", "", BS_RADIOBUTTON, 40, 10, 20, 20);
    HWND disabled = q45_child("Button", "", BS_RADIOBUTTON | WS_DISABLED, 70, 10, 20, 20);
    HWND pushed = q45_child("Button", "", BS_RADIOBUTTON, 100, 10, 20, 20);
    HWND three = q45_child("Button", "", BS_AUTO3STATE, 130, 10, 20, 20);
    HWND label = q45_child("Button", "|", BS_CHECKBOX, 160, 10, 60, 20);
    RECT rect;
    UINT cells[3];
    DWORD index;

    probe_phase("buttons");
    SendMessageA(checked, BM_SETCHECK, 1, 0);
    SendMessageA(disabled, BM_SETCHECK, 1, 0);
    SendMessageA(pushed, BM_SETCHECK, 1, 0);
    SendMessageA(pushed, BM_SETSTATE, TRUE, 0);
    SendMessageA(three, BM_SETCHECK, Q45_BST_INDETERMINATE, 0);
    UpdateWindow(q45_m);
    probe_in_park();
    q45_corner("radio_on", checked, 16, 20);
    q45_corner("radio_off", unchecked, 16, 20);
    q45_corner("radio_dis", disabled, 16, 20);
    q45_corner("radio_psh", pushed, 16, 20);
    q45_corner("check3", three, 16, 20);
    GetWindowRect(label, &rect);
    probe_px_ink("label", q45_screen, &rect, GetSysColor(COLOR_BTNFACE));
    cells[0] = 12;
    cells[1] = 13;
    cells[2] = 16;
    for (index = 0; index < 3; index++) {
        char name[10];

        q45_clear(GetSysColor(COLOR_BTNFACE));
        q45_rect(&rect, 0, 0, cells[index], cells[index]);
        DrawFrameControl(q45_dc, &rect, Q45_DFC_BUTTON, Q45_DFCS_BUTTONRADIO | Q45_DFCS_CHECKED);
        name[0] = 'd';
        name[1] = 'f';
        name[2] = 'c';
        name[3] = (char) ('0' + cells[index] / 10);
        name[4] = (char) ('0' + cells[index] % 10);
        name[5] = '\0';
        probe_px_dc(name, q45_dc, 0, 0, cells[index], cells[index]);
    }
    SendMessageA(pushed, BM_SETSTATE, FALSE, 0);
}

/* ---- group boxes ----------------------------------------------------------------- */

static void q45_groups(void)
{
    HWND labelled = q45_child("Button", "Direction", BS_GROUPBOX, 240, 10, 120, 60);
    HWND bare = q45_child("Button", "", BS_GROUPBOX, 370, 10, 120, 60);
    HWND wide = q45_child("Button", "A much longer label here", BS_GROUPBOX, 500, 10, 100, 60);
    RECT rect;

    probe_phase("groups");
    InvalidateRect(q45_m, NULL, TRUE);
    UpdateWindow(q45_m);
    probe_in_park();
    q45_corner("grp_tl", bare, 12, 12);
    GetWindowRect(bare, &rect);
    probe_px_screen("grp_br", rect.right - 12, rect.bottom - 12, 12, 12);
    GetWindowRect(labelled, &rect);
    probe_px_screen("grp_line", rect.left, rect.top + 6, rect.right - rect.left, 2);
    rect.bottom = rect.top + 14;
    probe_px_ink("grp_lbl", q45_screen, &rect, GetSysColor(COLOR_BTNFACE));
    GetWindowRect(wide, &rect);
    rect.bottom = rect.top + 14;
    probe_px_ink("grp_wide", q45_screen, &rect, GetSysColor(COLOR_BTNFACE));
}

/* ---- arrows, track, thumb ----------------------------------------------------- */

static void q45_arrows(void)
{
    static const UINT directions[4] = {Q45_DFCS_SCROLLUP, Q45_DFCS_SCROLLDOWN,
                                       Q45_DFCS_SCROLLLEFT, Q45_DFCS_SCROLLRIGHT};
    static const char *const names[4] = {"up", "down", "left", "right"};
    static const int sizes[] = {8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18,
                                19, 20, 21, 22, 23, 24, 26, 29, 33, 40};
    static const int odd[4][2] = {{16, 10}, {10, 16}, {24, 12}, {12, 24}};
    DWORD size;
    DWORD direction;
    RECT cell;
    char name[12];

    probe_phase("arrows");
    for (direction = 0; direction < 4; direction++) {
        for (size = 0; size < sizeof(sizes) / sizeof(sizes[0]); size++) {
            int edge = sizes[size];

            q45_clear(GetSysColor(COLOR_BTNFACE));
            q45_rect(&cell, 0, 0, edge, edge);
            DrawFrameControl(q45_dc, &cell, Q45_DFC_SCROLL, directions[direction]);
            name[0] = names[direction][0];
            name[1] = (char) ('0' + edge / 10);
            name[2] = (char) ('0' + edge % 10);
            name[3] = '\0';
            /* The cell's edges are drawn too; the glyph is inside two pixels. */
            q45_black_box("arrow", name, 2, 2, edge - 2, edge - 2);
        }
        for (size = 0; size < 4; size++) {
            q45_clear(GetSysColor(COLOR_BTNFACE));
            q45_rect(&cell, 0, 0, odd[size][0], odd[size][1]);
            DrawFrameControl(q45_dc, &cell, Q45_DFC_SCROLL, directions[direction]);
            name[0] = names[direction][0];
            name[1] = 'x';
            name[2] = (char) ('0' + size);
            name[3] = '\0';
            q45_black_box("arrow", name, 2, 2, odd[size][0] - 2, odd[size][1] - 2);
        }
    }
    q45_clear(GetSysColor(COLOR_BTNFACE));
    q45_rect(&cell, 0, 0, 16, 16);
    DrawFrameControl(q45_dc, &cell, Q45_DFC_SCROLL, Q45_DFCS_SCROLLUP | Q45_DFCS_INACTIVE);
    probe_px_dc("up_off", q45_dc, 0, 0, 16, 16);
    q45_clear(GetSysColor(COLOR_BTNFACE));
    DrawFrameControl(q45_dc, &cell, Q45_DFC_SCROLL, Q45_DFCS_SCROLLUP | Q45_DFCS_PUSHED);
    probe_px_dc("up_psh", q45_dc, 0, 0, 16, 16);
}

static void q45_tracks(void)
{
    HWND even = q45_child("Static", "", WS_VSCROLL, 300, 100, 30, 120);
    HWND odd = q45_child("Static", "", WS_VSCROLL, 341, 100, 30, 120);
    HWND bar = q45_child("ScrollBar", "", SBS_VERT, 400, 100, 16, 200);
    HWND bar15 = q45_child("ScrollBar", "", SBS_VERT, 430, 100, 15, 120);
    HWND bar19 = q45_child("ScrollBar", "", SBS_VERT, 460, 100, 19, 120);
    HWND bar22 = q45_child("ScrollBar", "", SBS_VERT, 490, 100, 22, 120);
    RECT rect;
    long y;
    long top = -1;
    long bottom = -1;
    COLORREF track;

    probe_phase("tracks");
    SetScrollRange(even, SB_VERT, 0, 100, FALSE);
    SetScrollRange(odd, SB_VERT, 0, 100, FALSE);
    SetScrollRange(bar, SB_CTL, 0, 30000, FALSE);
    SetScrollPos(bar, SB_CTL, 15000, TRUE);
    UpdateWindow(q45_m);
    probe_in_park();
    GetWindowRect(even, &rect);
    probe_px_screen("track_x0", rect.right - 16, rect.top + 40, 4, 4);
    GetWindowRect(odd, &rect);
    probe_px_screen("track_x1", rect.right - 16, rect.top + 40, 4, 4);
    GetWindowRect(bar, &rect);
    track = GetPixel(q45_screen, rect.left + 8, rect.top + 30);
    for (y = rect.top + 17; y < rect.bottom - 17; y++) {
        COLORREF colour = GetPixel(q45_screen, rect.left + 8, y);
        int same = colour == track;

        if (!same && top < 0) {
            top = y - rect.top;
        }
        if (!same) {
            bottom = y - rect.top + 1;
        }
    }
    probe_start("thumb");
    probe_s32("top", top);
    probe_s32("bottom", bottom);
    probe_end();
    q45_corner("bar15", bar15, 15, 18);
    q45_corner("bar19", bar19, 19, 22);
    q45_corner("bar22", bar22, 22, 24);
}

/* ---- shapes ----------------------------------------------------------------------- */

/* For each row of the top half, the first black column and the run's length. */
static void q45_spans(const char *tag, long width, long height)
{
    char fields[3][25];
    DWORD used = 0;
    long y;
    DWORD total = 0;
    long x;

    probe_zero(fields, sizeof(fields));
    for (y = 0; y < Q45_DC; y++) {
        for (x = 0; x < Q45_DC; x++) {
            if (GetPixel(q45_dc, x, y) == RGB(0, 0, 0)) {
                total++;
            }
        }
    }
    for (y = 0; y < (height + 1) / 2 && used + 2 <= 72; y++) {
        long first = -1;
        long run = 0;

        for (x = 0; x < width + 2 && x < Q45_DC; x++) {
            if (GetPixel(q45_dc, x, y) == RGB(0, 0, 0)) {
                if (first < 0) {
                    first = x;
                }
                if (first >= 0 && x == first + run) {
                    run++;
                }
            }
        }
        fields[used / 24][used % 24] = first >= 0 && first < 36 ? q45_digits[first] : '.';
        used++;
        fields[used / 24][used % 24] = run < 36 ? q45_digits[run] : '+';
        used++;
    }
    probe_start("span");
    probe_str("f", tag);
    probe_point("size", width, height);
    probe_u32("n", total);
    probe_str("r0", fields[0][0] != '\0' ? fields[0] : "-");
    if (fields[1][0] != '\0') {
        probe_str("r1", fields[1]);
    }
    if (fields[2][0] != '\0') {
        probe_str("r2", fields[2]);
    }
    probe_end();
}

static void q45_ellipse(const char *name, long width, long height, int pen_width)
{
    HPEN pen = CreatePen(PS_SOLID, pen_width, RGB(0, 0, 0));
    HGDIOBJ old_pen;
    HGDIOBJ old_brush;
    char tag[12];

    q45_clear(RGB(255, 255, 255));
    old_pen = SelectObject(q45_dc, pen);
    old_brush = SelectObject(q45_dc, GetStockObject(NULL_BRUSH));
    Ellipse(q45_dc, 0, 0, width, height);
    SelectObject(q45_dc, old_brush);
    SelectObject(q45_dc, old_pen);
    DeleteObject(pen);
    lstrcpyA(tag, name);
    q45_spans(tag, width, height);
}

static void q45_shapes(void)
{
    static const int squares[] = {2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14,
                                  15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 32, 40, 48};
    static const int widths[5] = {3, 5, 8, 13, 20};
    static const int heights[5] = {2, 4, 7, 11, 18};
    static const int styles[4] = {PS_DASH, PS_DOT, PS_DASHDOT, PS_DASHDOTDOT};
    static const char *const style_names[4] = {"dash", "dot", "dashdot", "dashdd"};
    static const COLORREF colours[5] = {RGB(255, 255, 255), RGB(192, 192, 192),
                                        RGB(128, 128, 128), RGB(64, 64, 64), RGB(0, 0, 0)};
    static const int stocks[5] = {WHITE_BRUSH, LTGRAY_BRUSH, GRAY_BRUSH, DKGRAY_BRUSH,
                                  BLACK_BRUSH};
    DWORD index;
    DWORD inner;
    char name[12];

    probe_phase("shapes");
    for (index = 0; index < sizeof(squares) / sizeof(squares[0]); index++) {
        name[0] = 'e';
        name[1] = (char) ('0' + squares[index] / 10);
        name[2] = (char) ('0' + squares[index] % 10);
        name[3] = '\0';
        q45_ellipse(name, squares[index], squares[index], 1);
    }
    for (index = 0; index < 5; index++) {
        for (inner = 0; inner < 5; inner++) {
            name[0] = 'r';
            name[1] = (char) ('0' + widths[index] / 10);
            name[2] = (char) ('0' + widths[index] % 10);
            name[3] = 'x';
            name[4] = (char) ('0' + heights[inner] / 10);
            name[5] = (char) ('0' + heights[inner] % 10);
            name[6] = '\0';
            q45_ellipse(name, widths[index], heights[inner], 1);
        }
    }
    for (index = 2; index <= 5; index++) {
        name[0] = 'w';
        name[1] = (char) ('0' + index);
        name[2] = '\0';
        q45_ellipse(name, 30, 20, (int) index);
    }

    /* Wide pens on a rectangle and two slopes. */
    for (index = 2; index <= 5; index++) {
        HPEN pen = CreatePen(PS_SOLID, (int) index, RGB(0, 0, 0));
        HBRUSH gray = CreateSolidBrush(RGB(128, 128, 128));
        HGDIOBJ old_pen;
        HGDIOBJ old_brush;

        q45_clear(RGB(255, 255, 255));
        old_pen = SelectObject(q45_dc, pen);
        old_brush = SelectObject(q45_dc, gray);
        Rectangle(q45_dc, 4, 4, 30, 20);
        SelectObject(q45_dc, old_brush);
        DeleteObject(gray);
        name[0] = 'p';
        name[1] = (char) ('0' + index);
        name[2] = '\0';
        probe_px_dc(name, q45_dc, 0, 0, 10, 10);
        q45_clear(RGB(255, 255, 255));
        MoveToEx(q45_dc, 2, 2, NULL);
        LineTo(q45_dc, 22, 22);
        name[0] = 'd';
        q45_spans(name, 26, 26);
        q45_clear(RGB(255, 255, 255));
        MoveToEx(q45_dc, 2, 2, NULL);
        LineTo(q45_dc, 32, 17);
        name[0] = 'h';
        q45_spans(name, 36, 20);
        SelectObject(q45_dc, old_pen);
        DeleteObject(pen);
    }

    /* Pen styles along a line, '#' for ink. */
    for (index = 0; index < 4; index++) {
        HPEN pen = CreatePen(styles[index], 1, RGB(0, 0, 0));
        HGDIOBJ old_pen;
        char pattern[3][25];
        long x;

        q45_clear(RGB(255, 255, 255));
        SetBkMode(q45_dc, TRANSPARENT);
        old_pen = SelectObject(q45_dc, pen);
        MoveToEx(q45_dc, 0, 5, NULL);
        LineTo(q45_dc, 64, 5);
        SelectObject(q45_dc, old_pen);
        DeleteObject(pen);
        SetBkMode(q45_dc, OPAQUE);
        for (x = 0; x < 72; x++) {
            pattern[x / 24][x % 24] = x < 64 && GetPixel(q45_dc, x, 5) == RGB(0, 0, 0) ? '#' : '.';
        }
        pattern[0][24] = pattern[1][24] = pattern[2][24] = '\0';
        probe_start("pen");
        probe_str("f", style_names[index]);
        probe_str("r0", pattern[0]);
        probe_str("r1", pattern[1]);
        probe_str("r2", pattern[2]);
        probe_end();
    }

    /* Which solid colours come back as the stock brush. */
    probe_start("solid");
    for (index = 0; index < 5; index++) {
        HBRUSH brush = CreateSolidBrush(colours[index]);
        char key[3];

        key[0] = 'b';
        key[1] = (char) ('0' + index);
        key[2] = '\0';
        probe_str(key, brush == (HBRUSH) GetStockObject(stocks[index]) ? "stock" : "own");
        DeleteObject(brush);
    }
    probe_end();
}

/* ---- caret, items --------------------------------------------------------------- */

static void q45_caret(void)
{
    HWND edit = q45_child("Edit", "ab", WS_BORDER, 10, 300, 100, 24);
    HWND list = q45_child("ListBox", "", WS_BORDER, 130, 300, 100, 60);
    HWND combo = q45_child("ComboBox", "", CBS_DROPDOWNLIST, 250, 300, 100, 100);
    UINT blink = GetCaretBlinkTime();
    POINT caret;
    RECT rect;
    long x;
    long y;
    long left = -1;
    long right = -1;
    long top = -1;
    long bottom = -1;

    probe_phase("caret");
    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "|");
    SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) "|");
    SendMessageA(combo, CB_SETCURSEL, 0, 0);
    SetCaretBlinkTime(10000);
    SetFocus(edit);
    SendMessageA(edit, EM_SETSEL, 1, 1);
    UpdateWindow(q45_m);
    probe_in_park();
    Sleep(100);
    caret.x = caret.y = -1;
    GetCaretPos(&caret);
    GetWindowRect(edit, &rect);
    for (y = rect.top; y < rect.bottom; y++) {
        for (x = rect.left; x < rect.right; x++) {
            COLORREF colour = GetPixel(q45_screen, x, y);

            /* The caret inverts the white field: black where no text is. */
            if (colour == RGB(0, 0, 0) && x > rect.left + 2 && y > rect.top + 2 &&
                x < rect.right - 2 && y < rect.bottom - 2) {
                if (left < 0 || x < left) {
                    left = x;
                }
                if (x + 1 > right) {
                    right = x + 1;
                }
                if (top < 0 || y < top) {
                    top = y;
                }
                if (y + 1 > bottom) {
                    bottom = y + 1;
                }
            }
        }
    }
    SetCaretBlinkTime(blink);
    probe_start("caret");
    probe_point("pos", caret.x, caret.y);
    probe_s32("left", left >= 0 ? left - rect.left : -1);
    probe_s32("right", right >= 0 ? right - rect.left : -1);
    probe_s32("top", top >= 0 ? top - rect.top : -1);
    probe_s32("bottom", bottom >= 0 ? bottom - rect.top : -1);
    probe_end();
    GetWindowRect(list, &rect);
    rect.bottom = rect.top + 18;
    probe_px_ink("list_item", q45_screen, &rect, GetSysColor(COLOR_WINDOW));
    GetWindowRect(combo, &rect);
    rect.right -= 18;
    probe_px_ink("combo_fld", q45_screen, &rect, GetSysColor(COLOR_WINDOW));
}

/* ---- frame controls, edges ----------------------------------------------------- */

static void q45_frames(void)
{
    static const UINT captions[5] = {0x0000, 0x0001, 0x0002, 0x0003, 0x0004};
    static const char *const caption_names[5] = {"close", "min", "max", "restore", "help"};
    static const UINT menus[3] = {0x0000, 0x0001, 0x0002};
    static const char *const menu_names[3] = {"arrow", "check", "bullet"};
    DWORD index;
    RECT cell;

    probe_phase("frames");
    for (index = 0; index < 5; index++) {
        q45_clear(GetSysColor(COLOR_BTNFACE));
        q45_rect(&cell, 0, 0, 16, 14);
        DrawFrameControl(q45_dc, &cell, Q45_DFC_CAPTION, captions[index]);
        q45_black_box("capglyph", caption_names[index], 2, 2, 14, 12);
    }
    for (index = 0; index < 3; index++) {
        q45_clear(RGB(255, 255, 255));
        q45_rect(&cell, 0, 0, 16, 16);
        DrawFrameControl(q45_dc, &cell, Q45_DFC_MENU, menus[index]);
        q45_black_box("menuglyph", menu_names[index], 0, 0, 16, 16);
    }
    q45_clear(GetSysColor(COLOR_BTNFACE));
    q45_rect(&cell, 0, 0, 16, 16);
    DrawEdge(q45_dc, &cell, Q45_EDGE_RAISED, Q45_BF_DIAGONAL_ENDTOPRIGHT);
    probe_px_dc("diag_tr", q45_dc, 0, 0, 16, 16);
    q45_clear(GetSysColor(COLOR_BTNFACE));
    DrawEdge(q45_dc, &cell, Q45_EDGE_RAISED, Q45_BF_DIAGONAL_ENDBOTTOMLEFT);
    probe_px_dc("diag_bl", q45_dc, 0, 0, 16, 16);
}

/* ---- the program ----------------------------------------------------------- */

static LRESULT CALLBACK q45_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118 &&
                 message != WM_SETCURSOR && message != WM_NCHITTEST && message != WM_MOUSEMOVE;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_DESTROY) {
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

    probe_begin(Q45_ID);
    probe_in_init(Q45_ID);
    q45_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_in_park();
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q45_proc;
    wc.hInstance = q45_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    wc.lpszClassName = "W95T_Q45";
    RegisterClassA(&wc);
    q45_m = CreateWindowExA(0, "W95T_Q45", "Q45", WS_OVERLAPPEDWINDOW, 10, 10, 620, 440, NULL,
                            NULL, q45_instance, NULL);
    probe_name_window(q45_m, "m");
    ShowWindow(q45_m, SW_SHOW);
    UpdateWindow(q45_m);
    SetForegroundWindow(q45_m);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        probe_ms_dispatch(&message);
    }

    q45_screen = GetDC(NULL);
    q45_dc = CreateCompatibleDC(q45_screen);
    q45_bitmap = CreateCompatibleBitmap(q45_screen, Q45_DC, Q45_DC);
    q45_old_bitmap = SelectObject(q45_dc, q45_bitmap);

    q45_buttons();
    q45_groups();
    q45_arrows();
    q45_tracks();
    q45_shapes();
    q45_caret();
    q45_frames();

    SelectObject(q45_dc, q45_old_bitmap);
    DeleteObject(q45_bitmap);
    DeleteDC(q45_dc);
    ReleaseDC(NULL, q45_screen);
    probe_env("end");
    DestroyWindow(q45_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        probe_ms_dispatch(&message);
    }
    probe_check(!IsWindow(q45_m), "closed");
    probe_finish();
}
