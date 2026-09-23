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
 * What a window's frame does under the mouse: where each part of it is, what
 * its caption buttons look like, and what moving, sizing, maximizing and
 * closing send. Window a is a WS_OVERLAPPEDWINDOW at 40,40 320x240, as every
 * U and G program makes it; window d has a caption and a system menu only,
 * so a dialog frame and a close box alone.
 *
 * The probe first asks DefWindowProcA(WM_NCHITTEST) about every point near
 * each edge and corner of both windows, and of a again once maximized, and
 * writes one character per point:
 *   E -2 error      T -1 transparent  0 nowhere      c client
 *   C caption       S sysmenu         g size box     m menu
 *   h hscroll       v vscroll         n minimize     x maximize
 *   l left          r right           t top          a top left
 *   b top right     u bottom          d bottom left  e bottom right
 *   B border        O object          X close        H help
 * It then reads the frame's corners back through a window DC and GetPixel,
 * one character per pixel:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside the screen
 * and '?' for anything else, whose first value follows on a line of its own.
 *
 * Every gesture is queued whole with mouse_event (and keybd_event) from one
 * tick of a timer, and the frame's modal loops then take it from the queue:
 *   - move: a caption dragged in three steps;
 *   - move_still: a caption pressed and let go where it was;
 *   - move_escape: a drag cancelled with Esc;
 *   - size_corner: the bottom right corner dragged past the smallest size;
 *   - size_left: the left edge dragged outwards;
 *   - close_out: the close box pressed, left and let go elsewhere;
 *   - maximize, drag_max and restore: the maximize button, a drag on the
 *     maximized caption, and the restore button;
 *   - close: d's close box clicked;
 *   - altf4: Alt+F4 on a, which ends the probe.
 * The drag outline cannot be read back: while a move or size loop runs, a
 * screen DC's GetPixel answers CLR_INVALID.
 *
 * Positions come from GetWindowRect and from what Q06METR measured: a
 * caption 18 pixels high from 4 pixels in, buttons 16x14 ending 2 pixels
 * before the right frame, the maximize button 2 pixels left of the close box
 * and the minimize button against it. The probe aims at their middles.
 */

#include "PROBE.H"

#define Q15_SCREEN_W 640
#define Q15_SCREEN_H 480
#define Q15_TICK_MS 600
#define Q15_TIMER 1
#define Q15_EDGE 32

/* Newer than the VC++ 2.0 headers. */
#define Q15_WM_ENTERSIZEMOVE 0x0231

#define Q15_VK_F4 0x73
#define Q15_SCAN_F4 0x3E
#define Q15_SCAN_ALT 0x38
#define Q15_SCAN_ESCAPE 0x01

static HWND q15_a;
static HWND q15_d;
static int q15_depth;
static int q15_dispatching;
static int q15_step;
static int q15_marked;
static const char *q15_pending_name;
static HWND *q15_pending_slot;

static DWORD q15_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q15_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q15_absolute(x, Q15_SCREEN_W),
                q15_absolute(y, Q15_SCREEN_H), 0, 0);
}

static void q15_down(void)
{
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
}

static void q15_up(void)
{
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q15_click(long x, long y)
{
    q15_move(x, y);
    q15_down();
    q15_up();
}

static void q15_key(BYTE vk, BYTE scan, int up)
{
    keybd_event(vk, scan, up ? KEYEVENTF_KEYUP : 0, 0);
}

static char q15_hit_char(LRESULT hit)
{
    static const char codes[] = "ET0cCSgmhvnxlrtabudeBOXH";
    long index = (long) hit + 2;

    if (index < 0 || index >= (long) (sizeof(codes) - 1)) {
        return '?';
    }
    return codes[index];
}

typedef struct Q15Colour
{
    COLORREF colour;
    char code;
} Q15Colour;

static const Q15Colour q15_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q15_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q15_colours) / sizeof(q15_colours[0]); index++) {
        if (q15_colours[index].colour == colour) {
            return q15_colours[index].code;
        }
    }
    return '?';
}

/*
 * One row of characters, written after the line's fields as r0, r1 and r2,
 * because the trace writer keeps at most 24 characters of a value.
 */
#define Q15_FIELD 24

static char q15_row[Q15_EDGE * 2 + 8];

static void q15_put_row(DWORD length)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q15_FIELD + 1];
    DWORD start;
    DWORD index;

    for (start = 0; start < length; start += Q15_FIELD) {
        for (index = 0; index < Q15_FIELD && start + index < length; index++) {
            field[index] = q15_row[start + index];
        }
        field[index] = '\0';
        probe_str(keys[start / Q15_FIELD], field);
    }
}

/*
 * The offsets a grid visits along one side of a window: the Q15_EDGE
 * pixels from just outside one edge inwards, the middle, and the Q15_EDGE
 * pixels up to just outside the other edge.
 */
static long q15_offset(long index, long size)
{
    if (index < Q15_EDGE) {
        return index - 1;
    }
    if (index == Q15_EDGE) {
        return size / 2;
    }
    return size - (Q15_EDGE * 2 + 1 - index) + 1;
}

static void q15_hit_grid(HWND window, const char *name)
{
    RECT rect;
    long width;
    long height;
    long row;
    long column;

    GetWindowRect(window, &rect);
    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    probe_start("grid");
    probe_str("w", name);
    probe_rect("rc", &rect);
    probe_end();
    for (row = 0; row <= Q15_EDGE * 2; row++) {
        long y = q15_offset(row, height);

        for (column = 0; column <= Q15_EDGE * 2; column++) {
            long x = q15_offset(column, width);
            LRESULT hit = DefWindowProcA(window, WM_NCHITTEST, 0,
                                         MAKELPARAM((WORD) (short) (rect.left + x),
                                                    (WORD) (short) (rect.top + y)));

            q15_row[column] = q15_hit_char(hit);
        }
        probe_start("ht");
        probe_str("w", name);
        probe_s32("y", y);
        q15_put_row(Q15_EDGE * 2 + 1);
        probe_end();
    }
}

/* Rows top..bottom-1 of columns left..left+count-1, in window coordinates. */
static void q15_pixels(HWND window, const char *name, long left, long count, long top, long bottom)
{
    HDC dc = GetWindowDC(window);
    long y;
    long x;

    for (y = top; y < bottom; y++) {
        COLORREF unknown = 0;
        int has_unknown = 0;

        for (x = 0; x < count; x++) {
            COLORREF colour = GetPixel(dc, left + x, y);

            q15_row[x] = q15_colour_char(colour);
            if (q15_row[x] == '?' && !has_unknown) {
                unknown = colour;
                has_unknown = 1;
            }
        }
        probe_start("px");
        probe_str("w", name);
        probe_s32("y", y);
        probe_s32("x", left);
        q15_put_row((DWORD) count);
        probe_end();
        if (has_unknown) {
            probe_start("pxq");
            probe_str("w", name);
            probe_s32("y", y);
            probe_hex("c", (DWORD) unknown);
            probe_end();
        }
    }
    ReleaseDC(window, dc);
}

/* The corners of a frame, its caption's ends and the middle of each edge. */
static void q15_frame_pixels(HWND window, const char *name)
{
    RECT rect;
    long width;
    long height;

    GetWindowRect(window, &rect);
    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    probe_start("pixels");
    probe_str("w", name);
    probe_rect("rc", &rect);
    probe_end();
    q15_pixels(window, name, 0, 40, 0, 26);
    q15_pixels(window, name, width - 64, 64, 0, 26);
    q15_pixels(window, name, 0, 8, height - 8, height);
    q15_pixels(window, name, width - 8, 8, height - 8, height);
    q15_pixels(window, name, width / 2 - 4, 8, height - 6, height);
    q15_pixels(window, name, width - 6, 6, height / 2, height / 2 + 2);
}

static void q15_rect_of(HWND window, RECT *rect)
{
    GetWindowRect(window, rect);
    probe_start("rect");
    probe_window("w", window);
    probe_rect("rc", rect);
    probe_end();
}

/* The middle of the caption, of the close box and of the maximize button. */
static long q15_caption_y(const RECT *rect)
{
    return rect->top + 13;
}

static long q15_close_x(const RECT *rect)
{
    return rect->right - 14;
}

static long q15_max_x(const RECT *rect)
{
    return rect->right - 32;
}

static void q15_tick(void)
{
    RECT rect;
    long x;
    long y;

    q15_step++;
    switch (q15_step) {
        case 1:
            probe_phase("pixels_a_inactive");
            q15_frame_pixels(q15_a, "a");
            q15_frame_pixels(q15_d, "d");
            probe_phase("activate_a");
            q15_rect_of(q15_a, &rect);
            q15_click(rect.left + 160, rect.top + 120);
            break;

        case 2:
            probe_phase("pixels_a_active");
            q15_frame_pixels(q15_a, "a");
            q15_frame_pixels(q15_d, "d");
            probe_phase("move");
            q15_rect_of(q15_a, &rect);
            x = rect.left + 100;
            y = q15_caption_y(&rect);
            q15_move(x, y);
            q15_down();
            q15_move(x + 10, y + 5);
            q15_move(x + 40, y + 20);
            q15_move(x + 60, y + 30);
            q15_up();
            break;

        case 3:
            probe_phase("move_still");
            q15_rect_of(q15_a, &rect);
            q15_click(rect.left + 100, q15_caption_y(&rect));
            break;

        case 4:
            probe_phase("move_escape");
            q15_rect_of(q15_a, &rect);
            x = rect.left + 100;
            y = q15_caption_y(&rect);
            q15_move(x, y);
            q15_down();
            q15_move(x + 30, y + 30);
            q15_key(VK_ESCAPE, Q15_SCAN_ESCAPE, 0);
            q15_key(VK_ESCAPE, Q15_SCAN_ESCAPE, 1);
            q15_up();
            break;

        case 5:
            probe_phase("size_corner");
            q15_rect_of(q15_a, &rect);
            x = rect.right - 2;
            y = rect.bottom - 2;
            q15_move(x, y);
            q15_down();
            q15_move(x - 100, y - 100);
            q15_move(x - 280, y - 230);
            q15_up();
            break;

        case 6:
            probe_phase("size_left");
            q15_rect_of(q15_a, &rect);
            x = rect.left + 1;
            y = rect.top + (rect.bottom - rect.top) / 2;
            q15_move(x, y);
            q15_down();
            q15_move(x - 20, y + 10);
            q15_up();
            break;

        case 7:
            probe_phase("reset");
            MoveWindow(q15_a, 40, 40, 320, 240, TRUE);
            q15_rect_of(q15_a, &rect);
            break;

        case 8:
            probe_phase("close_out");
            q15_rect_of(q15_a, &rect);
            q15_move(q15_close_x(&rect), q15_caption_y(&rect));
            q15_down();
            q15_move(rect.left + 100, rect.top + 100);
            q15_up();
            break;

        case 9:
            probe_phase("maximize");
            q15_rect_of(q15_a, &rect);
            q15_click(q15_max_x(&rect), q15_caption_y(&rect));
            break;

        case 10:
            probe_phase("pixels_max");
            q15_rect_of(q15_a, &rect);
            q15_pixels(q15_a, "max", rect.right - rect.left - 64, 64, 0, 26);
            q15_hit_grid(q15_a, "max");
            probe_phase("drag_max");
            x = rect.left + 300;
            y = q15_caption_y(&rect);
            q15_move(x, y);
            q15_down();
            q15_move(x + 20, y + 100);
            q15_up();
            break;

        case 11:
            probe_phase("restore");
            q15_rect_of(q15_a, &rect);
            q15_click(q15_max_x(&rect), q15_caption_y(&rect));
            break;

        case 12:
            probe_phase("close");
            q15_rect_of(q15_a, &rect);
            q15_rect_of(q15_d, &rect);
            q15_click(q15_close_x(&rect), q15_caption_y(&rect));
            break;

        default:
            probe_phase("altf4");
            KillTimer(q15_a, Q15_TIMER);
            q15_rect_of(q15_a, &rect);
            q15_move(Q15_SCREEN_W - 1, Q15_SCREEN_H - 1);
            q15_key(VK_MENU, Q15_SCAN_ALT, 0);
            q15_key(Q15_VK_F4, Q15_SCAN_F4, 0);
            q15_key(Q15_VK_F4, Q15_SCAN_F4, 1);
            q15_key(VK_MENU, Q15_SCAN_ALT, 1);
            break;
    }
}

static void q15_minmax(const MINMAXINFO *info)
{
    probe_start("mmi");
    probe_point("max", info->ptMaxSize.x, info->ptMaxSize.y);
    probe_point("maxpos", info->ptMaxPosition.x, info->ptMaxPosition.y);
    probe_point("mintrack", info->ptMinTrackSize.x, info->ptMinTrackSize.y);
    probe_point("maxtrack", info->ptMaxTrackSize.x, info->ptMaxTrackSize.y);
    probe_end();
}

static LRESULT CALLBACK q15_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q15_pending_name != NULL) {
        probe_name_window(window, q15_pending_name);
        q15_pending_name = NULL;
        if (q15_pending_slot != NULL) {
            *q15_pending_slot = window;
            q15_pending_slot = NULL;
        }
    }
    q15_depth++;
    probe_trace(q15_dispatching && q15_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_GETMINMAXINFO && lparam != 0) {
        q15_minmax((const MINMAXINFO *) lparam);
    }
    /* Does the loop hand out what is posted while it runs? */
    if (message == Q15_WM_ENTERSIZEMOVE && !q15_marked) {
        q15_marked = 1;
        PostMessageA(window, PROBE_MARK, 15, 0);
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        probe_start("paint");
        probe_window("window", window);
        probe_u32("erase", (DWORD) paint.fErase);
        probe_rect("rc", &paint.rcPaint);
        probe_end();
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q15_TIMER) {
        q15_tick();
        result = 0;
    } else if (message == PROBE_MARK) {
        result = 0;
    } else {
        if (message == WM_DESTROY && window == q15_a) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q15_depth--;
    return result;
}

static void q15_register(void)
{
    WNDCLASSA window_class;

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q15_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q15";
    RegisterClassA(&window_class);
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;

    probe_begin("Q15NCWIN");
    probe_trace_mouse(1);
    q15_register();

    /* Out of the way of every window and every pixel the probe reads. */
    q15_move(Q15_SCREEN_W - 1, Q15_SCREEN_H - 1);

    probe_phase("create_a");
    q15_pending_name = "a";
    q15_pending_slot = &q15_a;
    q15_a = CreateWindowExA(0, "W95T_Q15", "Q15A", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                            NULL, GetModuleHandleA(NULL), NULL);
    probe_phase("create_d");
    q15_pending_name = "d";
    q15_pending_slot = &q15_d;
    q15_d = CreateWindowExA(0, "W95T_Q15", "Q15D", WS_CAPTION | WS_SYSMENU, 380, 40, 220, 150,
                            NULL, NULL, GetModuleHandleA(NULL), NULL);
    probe_check(q15_a != NULL && q15_d != NULL, "created");
    if (q15_a == NULL || q15_d == NULL) {
        probe_finish();
    }
    probe_phase("show_a");
    ShowWindow(q15_a, SW_SHOW);
    UpdateWindow(q15_a);
    probe_phase("show_d");
    ShowWindow(q15_d, SW_SHOW);
    UpdateWindow(q15_d);

    probe_phase("hittest");
    q15_hit_grid(q15_a, "a");
    q15_hit_grid(q15_d, "d");
    SetTimer(q15_a, Q15_TIMER, Q15_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        if (message.message >= WM_MOUSEFIRST && message.message <= WM_MOUSELAST) {
            probe_start("msgpt");
            probe_point("pt", message.pt.x, message.pt.y);
            probe_end();
        }
        TranslateMessage(&message);
        q15_dispatching = 1;
        DispatchMessageA(&message);
        q15_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_check(!IsWindow(q15_a) && !IsWindow(q15_d), "closed");
    probe_finish();
}
