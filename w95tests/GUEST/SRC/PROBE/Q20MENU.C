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
 * What the menu bar and a popup menu do, as the Calculator meets them. Window a is a WS_OVERLAPPEDWINDOW at 40,40 360x240 with the
 * menu Q20MENU (Q20MENU.RC).
 *
 * Every modal loop is driven from inside itself: the loop sends its owner
 * WM_ENTERIDLE whenever its queue runs dry, and the probe's answer to that
 * reads what is on the screen (the popup's rectangle and pixels) and queues the next piece of the gesture with mouse_event or
 * keybd_event. An idle the script has nothing more for gets Esc, so no loop
 * can wait forever. The timer that starts each phase is stopped while a loop
 * runs and started again after it.
 *
 * Phases:
 *   - bar: the menu bar's pixels, closed;
 *   - menu_mouse: a click on Edit, then on its first item;
 *   - menu_keys: a click on Edit, Right, Down, Enter;
 *   - menu_escape: a click on Edit, Esc, Esc;
 *   - menu_outside: a click on Edit, then on the client area;
 *   - menu_grayed: a click on Edit, Down, Down, Enter on the grayed item;
 *   - menu_toggle: a click on Edit, then on Edit again;
 *   - menu_drag: a press on Edit, a move onto the first item, a release;
 *   - track_*: TrackPopupMenuEx with TPM_RETURNCMD, cancelled, picked by
 *     keys and by a click, and without TPM_RETURNCMD.
 * Message boxes are Q21MBOX's: their loop sends no WM_ENTERIDLE.
 * Pixels are one character each, with Q15NCWIN's letters:
 *   K 000000  N 000080  G 808080  S C0C0C0  W FFFFFF  T 008080
 *   m 800000  e 008000  o 808000  p 800080  r FF0000  l 00FF00
 *   y FFFF00  b 0000FF  f FF00FF  c 00FFFF  . outside
 * and '?' for anything else, whose value follows on a line of its own.
 * Text is drawn in the reference machine's font, so rows through it only
 * describe that machine; the frames, highlights and separators do not.
 */

#include "PROBE.H"

#define Q20_SCREEN_W 640
#define Q20_SCREEN_H 480
#define Q20_TICK_MS 600
#define Q20_TIMER 1
#define Q20_IDLE_MAX 8
#define Q20_TRACK_X 200
#define Q20_TRACK_Y 200

/* Newer than the VC++ 2.0 headers; USER32.LIB has the function. */
#define Q20_TPM_RIGHTBUTTON 0x0002
#define Q20_TPM_RETURNCMD 0x0100

__declspec(dllimport) BOOL WINAPI TrackPopupMenuEx(HMENU menu, UINT flags, int x, int y,
                                                   HWND owner, void *params);

#define Q20_SCAN_ESCAPE 0x01
#define Q20_SCAN_RETURN 0x1C
#define Q20_SCAN_DOWN 0x50
#define Q20_SCAN_RIGHT 0x4D

static HWND q20_a;
static HMENU q20_popup_menu;
static int q20_depth;
static int q20_dispatching;
static int q20_step;
static int q20_idle;
static int q20_script;
static int q20_timer_on;
static int q20_in_tick;

static DWORD q20_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q20_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q20_absolute(x, Q20_SCREEN_W),
                q20_absolute(y, Q20_SCREEN_H), 0, 0);
}

static void q20_down(void)
{
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
}

static void q20_up(void)
{
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q20_click(long x, long y)
{
    q20_move(x, y);
    q20_down();
    q20_up();
}

static void q20_key(BYTE vk, BYTE scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void q20_escape(void)
{
    q20_key(VK_ESCAPE, Q20_SCAN_ESCAPE);
}

static void q20_enter(void)
{
    q20_key(VK_RETURN, Q20_SCAN_RETURN);
}

/*
 * A loop that ends inside a tick (TrackPopupMenuEx) must not start the timer:
 * the next loop in the same tick would dispatch its WM_TIMER.
 */
static void q20_arm(void)
{
    if (!q20_timer_on && !q20_in_tick) {
        SetTimer(q20_a, Q20_TIMER, Q20_TICK_MS, NULL);
        q20_timer_on = 1;
    }
}

static void q20_disarm(void)
{
    if (q20_timer_on) {
        KillTimer(q20_a, Q20_TIMER);
        q20_timer_on = 0;
    }
}

typedef struct Q20Colour
{
    COLORREF colour;
    char code;
} Q20Colour;

static const Q20Colour q20_colours[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

static char q20_colour_char(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(q20_colours) / sizeof(q20_colours[0]); index++) {
        if (q20_colours[index].colour == colour) {
            return q20_colours[index].code;
        }
    }
    return '?';
}

/* At most 24 characters survive in a value; three values make a line. */
#define Q20_FIELD 24
#define Q20_CHUNK 72

/*
 * Rows top..bottom-1 of columns left..left+count-1 of @p dc. A row wider than
 * a line is written as several, each with the column it starts at.
 */
static void q20_pixels(HDC dc, const char *name, long left, long count, long top, long bottom)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[Q20_FIELD + 1];
    long y;
    long chunk;
    long start;
    long index;

    for (y = top; y < bottom; y++) {
        for (chunk = 0; chunk < count; chunk += Q20_CHUNK) {
            long width = count - chunk < Q20_CHUNK ? count - chunk : Q20_CHUNK;
            COLORREF unknown = 0;
            int has_unknown = 0;

            probe_start("px");
            probe_str("f", name);
            probe_s32("y", y - top);
            probe_s32("x", chunk);
            for (start = 0; start < width; start += Q20_FIELD) {
                for (index = 0; index < Q20_FIELD && start + index < width; index++) {
                    COLORREF colour = GetPixel(dc, left + chunk + start + index, y);

                    field[index] = q20_colour_char(colour);
                    if (field[index] == '?' && !has_unknown) {
                        unknown = colour;
                        has_unknown = 1;
                    }
                }
                field[index] = '\0';
                probe_str(keys[start / Q20_FIELD], field);
            }
            probe_end();
            if (has_unknown) {
                probe_start("pxq");
                probe_str("f", name);
                probe_s32("y", y - top);
                probe_s32("x", chunk);
                probe_hex("c", (DWORD) unknown);
                probe_end();
            }
        }
    }
}

/* The menu bar's rows: from the caption's line to the client's first row. */
static void q20_bar_pixels(const char *name)
{
    HDC dc = GetWindowDC(q20_a);

    q20_pixels(dc, name, 0, 144, 20, 43);
    ReleaseDC(q20_a, dc);
}

/* A popup's rectangle, and its pixels too when @p full. */
static void q20_popup(const char *name, HWND popup, int full)
{
    RECT rect;
    HDC dc;

    GetWindowRect(popup, &rect);
    probe_start("popup");
    probe_str("f", name);
    probe_window("w", popup);
    probe_rect("rc", &rect);
    probe_end();
    if (!full) {
        return;
    }
    dc = GetDC(NULL);
    q20_pixels(dc, name, rect.left, rect.right - rect.left, rect.top, rect.bottom);
    ReleaseDC(NULL, dc);
}

/* Where the first item of the bar and of an open popup are aimed at. */
static long q20_bar_y(void)
{
    RECT rect;

    GetWindowRect(q20_a, &rect);
    return rect.top + 31;
}

static long q20_edit_x(void)
{
    RECT rect;

    GetWindowRect(q20_a, &rect);
    return rect.left + 16;
}

static void q20_click_first_item(HWND popup)
{
    RECT rect;

    GetWindowRect(popup, &rect);
    q20_click(rect.left + 20, rect.top + 8);
}

/*
 * TrackPopupMenuEx's loop names no window in WM_ENTERIDLE (its lParam is
 * NULL), so its popup is read where it was asked to go, top left at the
 * point given.
 */
static void q20_track_pixels(void)
{
    HDC dc = GetDC(NULL);

    q20_pixels(dc, "track", Q20_TRACK_X - 1, 124, Q20_TRACK_Y - 1, Q20_TRACK_Y + 52);
    ReleaseDC(NULL, dc);
}

/* One idle of a menu loop: what the phase's script does at this point. */
static void q20_menu_idle(HWND popup)
{
    switch (q20_script * 16 + q20_idle) {
        case 1 * 16 + 1:
            q20_popup("edit", popup, 1);
            q20_bar_pixels("bar_open");
            q20_click_first_item(popup);
            return;

        case 2 * 16 + 1:
            q20_popup("edit", popup, 0);
            q20_key(VK_RIGHT, Q20_SCAN_RIGHT);
            return;
        case 2 * 16 + 2:
            q20_popup("view", popup, 1);
            q20_key(VK_DOWN, Q20_SCAN_DOWN);
            return;
        case 2 * 16 + 3:
            q20_popup("view_down", popup, 1);
            q20_enter();
            return;

        case 3 * 16 + 1:
        case 3 * 16 + 2:
            q20_popup("edit", popup, 0);
            q20_escape();
            return;

        case 4 * 16 + 1:
            q20_popup("edit", popup, 0);
            q20_click(q20_edit_x() + 200, q20_bar_y() + 120);
            return;

        case 5 * 16 + 1:
            q20_key(VK_DOWN, Q20_SCAN_DOWN);
            return;
        case 5 * 16 + 2:
            q20_popup("edit_down", popup, 1);
            q20_key(VK_DOWN, Q20_SCAN_DOWN);
            return;
        case 5 * 16 + 3:
            q20_popup("edit_grayed", popup, 1);
            q20_enter();
            return;

        case 6 * 16 + 1:
            q20_click(q20_edit_x(), q20_bar_y());
            return;

        case 7 * 16 + 1: {
            RECT rect;

            GetWindowRect(popup, &rect);
            q20_move(rect.left + 20, rect.top + 8);
            return;
        }
        case 7 * 16 + 2:
            q20_up();
            return;

        case 8 * 16 + 1:
            q20_track_pixels();
            q20_escape();
            return;

        case 9 * 16 + 1:
        case 10 * 16 + 1:
            q20_key(VK_DOWN, Q20_SCAN_DOWN);
            return;
        case 9 * 16 + 2:
        case 10 * 16 + 2:
            q20_enter();
            return;

        case 11 * 16 + 1:
            q20_click(Q20_TRACK_X + 20, Q20_TRACK_Y + 8);
            return;

        default:
            q20_escape();
            return;
    }
}

static void q20_idle_of(WPARAM kind, HWND window)
{
    q20_idle++;
    probe_start("idle");
    probe_u32("n", (DWORD) q20_idle);
    probe_u32("kind", (DWORD) kind);
    probe_end();
    if (q20_idle > Q20_IDLE_MAX) {
        q20_escape();
        return;
    }
    if (kind == MSGF_MENU) {
        q20_menu_idle(window);
    } else {
        q20_escape();
    }
}

/* Start a phase whose loop the probe drives from WM_ENTERIDLE. */
static void q20_begin(const char *name, int script)
{
    probe_phase(name);
    q20_script = script;
    q20_idle = 0;
}

static void q20_track(const char *name, int script, UINT flags)
{
    BOOL result;

    q20_begin(name, script);
    result = TrackPopupMenuEx(GetSubMenu(q20_popup_menu, 0), flags, Q20_TRACK_X, Q20_TRACK_Y,
                              q20_a, NULL);
    probe_start("track");
    probe_hex("flags", flags);
    probe_u32("r", (DWORD) result);
    probe_end();
}

static void q20_tick(void)
{
    q20_disarm();
    q20_step++;
    switch (q20_step) {
        case 1:
            probe_phase("bar");
            q20_bar_pixels("bar");
            q20_begin("menu_mouse", 1);
            q20_click(q20_edit_x(), q20_bar_y());
            return;
        case 2:
            q20_begin("menu_keys", 2);
            q20_click(q20_edit_x(), q20_bar_y());
            return;
        case 3:
            q20_begin("menu_escape", 3);
            q20_click(q20_edit_x(), q20_bar_y());
            return;
        case 4:
            q20_begin("menu_outside", 4);
            q20_click(q20_edit_x(), q20_bar_y());
            return;
        case 5:
            q20_begin("menu_grayed", 5);
            q20_click(q20_edit_x(), q20_bar_y());
            return;
        case 6:
            q20_begin("menu_toggle", 6);
            q20_click(q20_edit_x(), q20_bar_y());
            return;
        case 7:
            q20_begin("menu_drag", 7);
            q20_move(q20_edit_x(), q20_bar_y());
            q20_down();
            return;
        case 8:
            q20_track("track_esc", 8, Q20_TPM_RIGHTBUTTON | Q20_TPM_RETURNCMD);
            q20_track("track_keys", 9, Q20_TPM_RIGHTBUTTON | Q20_TPM_RETURNCMD);
            q20_track("track_post", 10, 0);
            break;
        case 9:
            q20_track("track_click", 11, Q20_TPM_RETURNCMD);
            break;
        default:
            probe_phase("close");
            q20_move(Q20_SCREEN_W - 1, Q20_SCREEN_H - 1);
            DestroyWindow(q20_a);
            return;
    }
    q20_begin("settle", 0);
}

static LRESULT CALLBACK q20_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q20_a == NULL) {
        probe_name_window(window, "a");
    }
    q20_depth++;
    probe_trace(q20_dispatching && q20_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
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
    } else if (message == WM_TIMER && wparam == Q20_TIMER) {
        q20_in_tick = 1;
        q20_tick();
        q20_in_tick = 0;
        if (q20_script == 0) {
            q20_arm();
        }
        result = 0;
    } else if (message == WM_ENTERIDLE) {
        q20_idle_of(wparam, (HWND) lparam);
        result = 0;
    } else {
        if (message == WM_EXITMENULOOP) {
            q20_arm();
        }
        if (message == WM_DESTROY && window == q20_a) {
            PostQuitMessage(0);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q20_depth--;
    return result;
}

static void q20_register(void)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = q20_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_BACKGROUND + 1);
    window_class.lpszMenuName = "Q20MENU";
    window_class.lpszClassName = "W95T_Q20";
    RegisterClassA(&window_class);
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;

    probe_begin("Q20MENU");
    probe_trace_mouse(1);
    q20_register();
    q20_popup_menu = LoadMenuA(GetModuleHandleA(NULL), MAKEINTRESOURCE(4));

    /* Out of the way of every window and every pixel the probe reads. */
    q20_move(Q20_SCREEN_W - 1, Q20_SCREEN_H - 1);

    probe_phase("create_a");
    q20_a = CreateWindowExA(0, "W95T_Q20", "Q20A", WS_OVERLAPPEDWINDOW, 40, 40, 360, 240, NULL,
                            NULL, GetModuleHandleA(NULL), NULL);
    probe_check(q20_a != NULL && q20_popup_menu != NULL, "created");
    if (q20_a == NULL || q20_popup_menu == NULL) {
        probe_finish();
    }
    probe_phase("show_a");
    ShowWindow(q20_a, SW_SHOW);
    UpdateWindow(q20_a);
    q20_begin("settle", 0);
    q20_arm();

    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q20_dispatching = 1;
        DispatchMessageA(&message);
        q20_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    DestroyMenu(q20_popup_menu);
    probe_check(!IsWindow(q20_a), "closed");
    probe_finish();
}
