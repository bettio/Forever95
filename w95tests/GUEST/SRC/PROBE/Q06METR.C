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
 * The numbers a first window frame is built from: every system metric and
 * system colour, the window and client rectangles of the U fixtures' window
 * and of a few other styles, where CW_USEDEFAULT puts two windows, the
 * defaults of a paint DC and where TextOutA's pixels land, and the screen's
 * pixels across the frame, caption and client edges.
 */

#include "PROBE.H"

#define Q06_METRICS 80
#define Q06_COLORS 25
#define Q06_PER_LINE 6
#define Q06_PIXELS_PER_LINE 4
#define Q06_TEXT "U02 PAINT OK"
#define Q06_TEXT_LENGTH 12
#define Q06_SCAN_WIDTH 120
#define Q06_SCAN_HEIGHT 40

static HWND q06_window;
static int q06_painted;

static void q06_numbers(void)
{
    int index;

    for (index = 0; index < Q06_METRICS; index += Q06_PER_LINE) {
        int column;

        probe_start("metrics");
        probe_u32("first", (DWORD) index);
        for (column = 0; column < Q06_PER_LINE && index + column < Q06_METRICS; column++) {
            char key[4];

            key[0] = 'm';
            key[1] = (char) ('0' + column);
            key[2] = '\0';
            probe_s32(key, (long) GetSystemMetrics(index + column));
        }
        probe_end();
    }
    for (index = 0; index < Q06_COLORS; index += 5) {
        int column;

        probe_start("colors");
        probe_u32("first", (DWORD) index);
        for (column = 0; column < 5 && index + column < Q06_COLORS; column++) {
            char key[4];

            key[0] = 'c';
            key[1] = (char) ('0' + column);
            key[2] = '\0';
            probe_hex(key, GetSysColor(index + column));
        }
        probe_end();
    }
}

static void q06_dc_defaults(HDC dc)
{
    TEXTMETRICA metrics;
    SIZE extent;
    COLORREF background;
    int x;
    int y;
    long left = Q06_SCAN_WIDTH;
    long top = Q06_SCAN_HEIGHT;
    long right = -1;
    long bottom = -1;
    DWORD inked = 0;

    probe_start("dc");
    probe_hex("text", GetTextColor(dc));
    probe_hex("bk", GetBkColor(dc));
    probe_u32("bkmode", (DWORD) GetBkMode(dc));
    probe_hex("align", GetTextAlign(dc));
    probe_u32("mapmode", (DWORD) GetMapMode(dc));
    probe_end();
    GetTextMetricsA(dc, &metrics);
    probe_start("textmetric");
    probe_s32("height", metrics.tmHeight);
    probe_s32("ascent", metrics.tmAscent);
    probe_s32("descent", metrics.tmDescent);
    probe_s32("internal", metrics.tmInternalLeading);
    probe_s32("external", metrics.tmExternalLeading);
    probe_s32("ave", metrics.tmAveCharWidth);
    probe_s32("max", metrics.tmMaxCharWidth);
    probe_end();
    GetTextExtentPointA(dc, Q06_TEXT, Q06_TEXT_LENGTH, &extent);
    probe_start("extent");
    probe_point("size", extent.cx, extent.cy);
    probe_end();

    background = GetPixel(dc, Q06_SCAN_WIDTH - 1, Q06_SCAN_HEIGHT - 1);
    TextOutA(dc, 10, 10, Q06_TEXT, Q06_TEXT_LENGTH);
    for (y = 0; y < Q06_SCAN_HEIGHT; y++) {
        for (x = 0; x < Q06_SCAN_WIDTH; x++) {
            COLORREF pixel = GetPixel(dc, x, y);

            if (pixel != background) {
                inked++;
                if (x < left) {
                    left = x;
                }
                if (y < top) {
                    top = y;
                }
                if (x > right) {
                    right = x;
                }
                if (y > bottom) {
                    bottom = y;
                }
            }
        }
    }
    probe_start("textout");
    probe_hex("background", background);
    probe_u32("inked", inked);
    probe_point("first", left, top);
    probe_point("last", right, bottom);
    probe_end();
}

static LRESULT CALLBACK q06_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);

        if (window == q06_window && !q06_painted) {
            q06_painted = 1;
            q06_dc_defaults(dc);
        }
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q06_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

static void q06_geometry(HWND window, const char *name)
{
    RECT outer;
    RECT client;
    POINT origin;

    GetWindowRect(window, &outer);
    GetClientRect(window, &client);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(window, &origin);
    probe_start("geometry");
    probe_str("style", name);
    probe_rect("window", &outer);
    probe_end();
    probe_start("client");
    probe_str("style", name);
    probe_rect("client", &client);
    probe_point("origin", origin.x, origin.y);
    probe_end();
}

static void q06_style(DWORD style, const char *name)
{
    HWND window = CreateWindowExA(0, "W95T_Q06", name, style, 40, 40, 320, 240, NULL, NULL,
                                  GetModuleHandleA(NULL), NULL);
    RECT adjusted;

    if (window == NULL) {
        probe_start("geometry");
        probe_str("style", name);
        probe_str("create", "failed");
        probe_end();
        return;
    }
    q06_geometry(window, name);
    adjusted.left = 0;
    adjusted.top = 0;
    adjusted.right = 320;
    adjusted.bottom = 240;
    AdjustWindowRect(&adjusted, style, FALSE);
    probe_start("adjust");
    probe_str("style", name);
    probe_rect("rc", &adjusted);
    probe_end();
    DestroyWindow(window);
    q06_pump();
}

static void q06_default_placement(void)
{
    HWND first = CreateWindowExA(0, "W95T_Q06", "Q06FIRST", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0,
                                 CW_USEDEFAULT, 0, NULL, NULL, GetModuleHandleA(NULL), NULL);
    HWND second;

    q06_geometry(first, "default_hidden_1");
    ShowWindow(first, SW_SHOW);
    q06_pump();
    q06_geometry(first, "default_shown_1");
    second = CreateWindowExA(0, "W95T_Q06", "Q06SECOND", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0,
                             CW_USEDEFAULT, 0, NULL, NULL, GetModuleHandleA(NULL), NULL);
    ShowWindow(second, SW_SHOW);
    q06_pump();
    q06_geometry(second, "default_shown_2");
    DestroyWindow(second);
    DestroyWindow(first);
    q06_pump();
}

static void q06_scan(HDC screen, const char *what, long x0, long y0, long dx, long dy, int count)
{
    int index = 0;

    while (index < count) {
        int column;

        probe_start("pixels");
        probe_str("scan", what);
        probe_point("at", x0 + dx * index, y0 + dy * index);
        for (column = 0; column < Q06_PIXELS_PER_LINE && index < count; column++) {
            char key[4];

            key[0] = 'p';
            key[1] = (char) ('0' + column);
            key[2] = '\0';
            probe_hex(key, GetPixel(screen, (int) (x0 + dx * index), (int) (y0 + dy * index)));
            index++;
        }
        probe_end();
    }
}

static void q06_screen(void)
{
    HDC screen = GetDC(NULL);
    RECT outer;
    POINT origin;
    long rows;
    long columns;

    probe_start("screen");
    probe_s32("width", GetDeviceCaps(screen, HORZRES));
    probe_s32("height", GetDeviceCaps(screen, VERTRES));
    probe_s32("bits", GetDeviceCaps(screen, BITSPIXEL));
    probe_s32("planes", GetDeviceCaps(screen, PLANES));
    probe_s32("dpi", GetDeviceCaps(screen, LOGPIXELSY));
    probe_end();

    GetWindowRect(q06_window, &outer);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(q06_window, &origin);
    rows = origin.y - outer.top + 4;
    columns = origin.x - outer.left + 4;
    q06_scan(screen, "down_left", outer.left + 30, outer.top - 2, 0, 1, (int) (rows + 2));
    q06_scan(screen, "across_left", outer.left - 2, origin.y + 20, 1, 0, (int) (columns + 2));
    q06_scan(screen, "caption_right", outer.right - 64, outer.top + 12, 1, 0, 68);
    q06_scan(screen, "down_right", outer.right - 30, outer.top - 2, 0, 1, (int) (rows + 2));
    ReleaseDC(NULL, screen);
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);

    probe_begin("Q06METR");
    q06_numbers();

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q06_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q06";
    RegisterClassA(&window_class);

    q06_window = CreateWindowExA(0, "W95T_Q06", "Q06METR", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                                 NULL, NULL, instance, NULL);
    probe_check(q06_window != NULL, "created");
    if (q06_window == NULL) {
        probe_finish();
    }
    q06_geometry(q06_window, "overlapped_hidden");
    ShowWindow(q06_window, SW_SHOW);
    UpdateWindow(q06_window);
    q06_pump();
    probe_check(q06_painted, "painted");
    q06_geometry(q06_window, "overlapped");
    Sleep(300);
    q06_pump();
    q06_screen();

    q06_style(WS_OVERLAPPEDWINDOW, "overlappedwindow");
    q06_style(WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, "caption_sysmenu");
    q06_style(WS_OVERLAPPED | WS_CAPTION | WS_THICKFRAME, "caption_thick");
    q06_style(WS_POPUP | WS_BORDER, "popup_border");
    q06_style(WS_POPUP, "popup");
    q06_default_placement();

    DestroyWindow(q06_window);
    q06_pump();
    probe_finish();
}
