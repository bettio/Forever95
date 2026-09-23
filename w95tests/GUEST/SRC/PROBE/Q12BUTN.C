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
 * What a push button does inside, and how it looks while it does it. The
 * button is a superclass of BUTTON whose procedure traces every message and
 * hands it to BUTTON's own, so creation, paint, focus, capture and the
 * notification to the parent are all seen from the button's side. Each tick
 * of a timer takes one step with mouse_event: the pointer onto the button,
 * press, release, then a press dragged off the button and released outside.
 * Between the steps the probe reads the focus, the capture, BM_GETSTATE and
 * runs of the screen's pixels across the button, pressed and released.
 */

#include "PROBE.H"

#define Q12_SCREEN_W 640
#define Q12_SCREEN_H 480
#define Q12_TICK_MS 600
#define Q12_TIMER 1
#define Q12_BUTTON_ID 100

/* The parent at 40,40 has its client at 44,63 (Q06METR); the button is at
 * 20,20 140x32 in it, as in U06BUTN. */
#define Q12_CLIENT_X 44
#define Q12_CLIENT_Y 63
#define Q12_BUTTON_X 20
#define Q12_BUTTON_Y 20

static HWND q12_parent;
static HWND q12_button;
static WNDPROC q12_button_base;
static int q12_depth;
static int q12_dispatching;
static int q12_step;

static DWORD q12_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q12_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q12_absolute(x, Q12_SCREEN_W),
                q12_absolute(y, Q12_SCREEN_H), 0, 0);
}

static void q12_runs(HDC screen, const char *what, long x0, long y0, long dx, long dy, int count)
{
    int index = 0;

    while (index < count) {
        COLORREF colour = GetPixel(screen, (int) (x0 + dx * index), (int) (y0 + dy * index));
        int start = index;

        while (index < count &&
               GetPixel(screen, (int) (x0 + dx * index), (int) (y0 + dy * index)) == colour) {
            index++;
        }
        probe_start("run");
        probe_str("scan", what);
        probe_point("at", x0 + dx * start, y0 + dy * start);
        probe_u32("n", (DWORD) (index - start));
        probe_hex("c", colour);
        probe_end();
    }
}

static void q12_ink(HDC screen, const RECT *inner)
{
    COLORREF face = GetPixel(screen, inner->left, inner->top);
    long left = inner->right;
    long top = inner->bottom;
    long right = -1;
    long bottom = -1;
    DWORD inked = 0;
    long x;
    long y;

    for (y = inner->top; y < inner->bottom; y++) {
        for (x = inner->left; x < inner->right; x++) {
            if (GetPixel(screen, (int) x, (int) y) != face) {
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
    probe_start("ink");
    probe_hex("face", face);
    probe_u32("inked", inked);
    probe_point("first", left, top);
    probe_point("last", right, bottom);
    probe_end();
}

/* Rows and columns through the button: its middle, and 4 pixels in from its
 * left edge, which misses the text and crosses the focus rectangle. */
static void q12_look(void)
{
    HDC screen = GetDC(NULL);
    RECT outer;
    RECT inner;

    GetWindowRect(q12_button, &outer);
    q12_runs(screen, "row", outer.left - 2, (outer.top + outer.bottom) / 2, 1, 0,
             (int) (outer.right - outer.left + 4));
    q12_runs(screen, "row_top4", outer.left - 2, outer.top + 4, 1, 0,
             (int) (outer.right - outer.left + 4));
    q12_runs(screen, "col", (outer.left + outer.right) / 2, outer.top - 2, 0, 1,
             (int) (outer.bottom - outer.top + 4));
    q12_runs(screen, "col_left4", outer.left + 4, outer.top - 2, 0, 1,
             (int) (outer.bottom - outer.top + 4));
    inner.left = outer.left + 5;
    inner.top = outer.top + 5;
    inner.right = outer.right - 5;
    inner.bottom = outer.bottom - 5;
    q12_ink(screen, &inner);
    ReleaseDC(NULL, screen);
}

static void q12_state(void)
{
    LRESULT state = SendMessageA(q12_button, BM_GETSTATE, 0, 0);

    probe_start("state");
    probe_window("focus", GetFocus());
    probe_window("capture", GetCapture());
    probe_window("active", GetActiveWindow());
    probe_hex("bm", (DWORD) state);
    probe_end();
}

static void q12_tick(void)
{
    long on_x = Q12_CLIENT_X + Q12_BUTTON_X + 70;
    long on_y = Q12_CLIENT_Y + Q12_BUTTON_Y + 16;

    q12_step++;
    switch (q12_step) {
        case 1:
            probe_phase("rest");
            q12_state();
            q12_look();
            probe_phase("move");
            q12_move(on_x, on_y);
            break;

        case 2:
            probe_phase("down");
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
            break;

        case 3:
            probe_phase("held");
            q12_state();
            q12_look();
            probe_phase("up");
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
            break;

        case 4:
            probe_phase("released");
            q12_state();
            q12_look();
            probe_phase("down_again");
            q12_move(on_x - 40, on_y);
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
            break;

        case 5:
            probe_phase("drag_out");
            q12_move(Q12_CLIENT_X + 250, Q12_CLIENT_Y + 120);
            break;

        case 6:
            probe_phase("dragged");
            q12_state();
            q12_look();
            probe_phase("up_out");
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
            break;

        case 7:
            probe_phase("after");
            q12_state();
            probe_phase("destroy");
            KillTimer(q12_parent, Q12_TIMER);
            DestroyWindow(q12_parent);
            break;

        default:
            break;
    }
}

static LRESULT CALLBACK q12_button_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (q12_button == NULL) {
        q12_button = window;
        probe_name_window(window, "button");
    }
    q12_depth++;
    probe_trace(q12_dispatching && q12_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    /* Without STRICT these headers take the procedure as a FARPROC. */
    result = CallWindowProcA((FARPROC) q12_button_base, window, message, wparam, lparam);
    probe_result(message, result);
    q12_depth--;
    return result;
}

static LRESULT CALLBACK q12_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (q12_parent == NULL) {
        q12_parent = window;
        probe_name_window(window, "parent");
    }
    q12_depth++;
    probe_trace(q12_dispatching && q12_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_CREATE) {
        HWND button = CreateWindowExA(0, "W95T_Q12B", "Click me",
                                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, Q12_BUTTON_X,
                                      Q12_BUTTON_Y, 140, 32, window, (HMENU) Q12_BUTTON_ID,
                                      GetModuleHandleA(NULL), NULL);

        probe_check(button != NULL, "button");
        result = 0;
    } else if (message == WM_TIMER && wparam == Q12_TIMER) {
        q12_tick();
        result = 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q12_depth--;
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    MSG message;

    probe_begin("Q12BUTN");
    probe_trace_mouse(1);
    q12_move(620, 10);

    probe_zero(&window_class, sizeof(window_class));
    probe_check(GetClassInfoA(NULL, "BUTTON", &window_class), "button_class");
    probe_start("class");
    probe_hex("style", window_class.style);
    probe_u32("cls_extra", (DWORD) window_class.cbClsExtra);
    probe_u32("wnd_extra", (DWORD) window_class.cbWndExtra);
    probe_set("cursor", window_class.hCursor);
    probe_set("brush", window_class.hbrBackground);
    probe_end();
    q12_button_base = window_class.lpfnWndProc;
    window_class.lpfnWndProc = q12_button_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "W95T_Q12B";
    probe_check(RegisterClassA(&window_class) != 0, "superclass");

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q12_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q12";
    RegisterClassA(&window_class);

    probe_phase("create");
    CreateWindowExA(0, "W95T_Q12", "Q12BUTN", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL, NULL,
                    instance, NULL);
    probe_check(q12_parent != NULL && q12_button != NULL, "created");
    if (q12_parent == NULL || q12_button == NULL) {
        probe_finish();
    }
    probe_phase("show");
    ShowWindow(q12_parent, SW_SHOW);
    UpdateWindow(q12_parent);
    SetTimer(q12_parent, Q12_TIMER, Q12_TICK_MS, NULL);

    probe_phase("settle");
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q12_dispatching = 1;
        DispatchMessageA(&message);
        q12_dispatching = 0;
    }
    probe_finish();
}
