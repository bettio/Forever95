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
 * What a click does, traced from the windows it lands on. Window a holds a
 * push button and a child of the probe's own class; window b overlaps a's
 * lower right corner and is shown last, so it starts active. Each tick of a
 * timer moves the pointer or presses the left button with mouse_event, in
 * absolute coordinates so that no pointer acceleration applies:
 *   - a move over a while it is inactive, then a click on it;
 *   - a move over its own child, then a click on the child;
 *   - a click on b, then a click on a's button while a is inactive;
 *   - a press on the button released away from it;
 *   - input left pending beside a posted message and a paint, and then
 *     beside WM_QUIT, to see which GetMessageA returns first.
 * Every message a, b and the child receive is traced, with the mouse ones.
 * The button runs the system's code and is not traced; what it tells its
 * parent is.
 *
 * Presses on the button are 40 pixels apart, farther than a double click
 * reaches, because BUTTON's class asks for double clicks.
 *
 * It calls nothing beyond U02PAINT's set, PostMessageA, InvalidateRect and
 * mouse_event, so the same bytes can run elsewhere and be compared with this
 * trace line for line. Positions therefore come from what Q06METR measured
 * (a window at 40,40 has its client at 44,63), not from ClientToScreen.
 */

#include "PROBE.H"

#define Q11_SCREEN_W 640
#define Q11_SCREEN_H 480
#define Q11_TICK_MS 600
#define Q11_TIMER 1
#define Q11_BUTTON_ID 100
#define Q11_KID_ID 200

/* Client origins on the screen: window frame 4, caption 19. */
#define Q11_A_X 44
#define Q11_A_Y 63
#define Q11_B_X 244
#define Q11_B_Y 223

/* The button at 20,20 140x32 and the child at 20,100 140x60 in a's client. */
#define Q11_BUTTON_X 20
#define Q11_BUTTON_Y 20
#define Q11_KID_X 20
#define Q11_KID_Y 100

static HWND q11_a;
static HWND q11_b;
static int q11_depth;
static int q11_dispatching;
static int q11_step;
static const char *q11_pending_name;
static HWND *q11_pending_slot;

/*
 * mouse_event's absolute range is 0..65535 across the screen, and a
 * coordinate becomes the pixel (value * extent) >> 16. Aiming at the middle
 * of the pixel keeps it the same whichever way that product rounds.
 */
static DWORD q11_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q11_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q11_absolute(x, Q11_SCREEN_W),
                q11_absolute(y, Q11_SCREEN_H), 0, 0);
}

static void q11_down(void)
{
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
}

static void q11_up(void)
{
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q11_click(long x, long y)
{
    q11_move(x, y);
    q11_down();
    q11_up();
}

static void q11_name_child(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != WM_PARENTNOTIFY || LOWORD(wparam) != WM_CREATE) {
        return;
    }
    if (HIWORD(wparam) == Q11_BUTTON_ID) {
        probe_name_window((HWND) lparam, "button");
    } else if (HIWORD(wparam) == Q11_KID_ID) {
        probe_name_window((HWND) lparam, "kid");
    }
}

static void q11_create_children(HWND parent)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND button;
    HWND kid;

    button = CreateWindowExA(0, "BUTTON", "OK", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                             Q11_BUTTON_X, Q11_BUTTON_Y, 140, 32, parent, (HMENU) Q11_BUTTON_ID,
                             instance, NULL);
    q11_pending_name = "kid";
    kid = CreateWindowExA(0, "W95T_Q11K", "kid", WS_CHILD | WS_VISIBLE, Q11_KID_X, Q11_KID_Y, 140,
                          60, parent, (HMENU) Q11_KID_ID, instance, NULL);
    probe_check(button != NULL && kid != NULL, "children");
}

static void q11_tick(void)
{
    q11_step++;
    switch (q11_step) {
        case 1:
            probe_phase("move_a");
            q11_move(Q11_A_X + 250, Q11_A_Y + 30);
            break;

        case 2:
            probe_phase("click_a");
            q11_click(Q11_A_X + 250, Q11_A_Y + 30);
            break;

        case 3:
            probe_phase("move_kid");
            q11_move(Q11_A_X + Q11_KID_X + 70, Q11_A_Y + Q11_KID_Y + 30);
            break;

        case 4:
            probe_phase("click_kid");
            q11_click(Q11_A_X + Q11_KID_X + 70, Q11_A_Y + Q11_KID_Y + 30);
            break;

        case 5:
            probe_phase("click_b");
            q11_click(Q11_B_X + 150, Q11_B_Y + 100);
            break;

        case 6:
            probe_phase("click_button");
            q11_click(Q11_A_X + Q11_BUTTON_X + 70, Q11_A_Y + Q11_BUTTON_Y + 16);
            break;

        case 7:
            probe_phase("press_out");
            q11_move(Q11_A_X + Q11_BUTTON_X + 30, Q11_A_Y + Q11_BUTTON_Y + 16);
            q11_down();
            q11_move(Q11_A_X + 250, Q11_A_Y + 120);
            q11_up();
            break;

        case 8:
            probe_phase("input_posted_paint");
            InvalidateRect(q11_a, NULL, TRUE);
            PostMessageA(q11_a, PROBE_MARK, 8, 0);
            q11_move(Q11_A_X + 250, Q11_A_Y + 30);
            break;

        default:
            probe_phase("input_quit");
            KillTimer(q11_a, Q11_TIMER);
            q11_move(Q11_A_X + Q11_KID_X + 70, Q11_A_Y + Q11_KID_Y + 30);
            PostQuitMessage(0);
            break;
    }
}

static LRESULT CALLBACK q11_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q11_pending_name != NULL) {
        probe_name_window(window, q11_pending_name);
        q11_pending_name = NULL;
        if (q11_pending_slot != NULL) {
            *q11_pending_slot = window;
            q11_pending_slot = NULL;
        }
    }
    q11_name_child(message, wparam, lparam);
    q11_depth++;
    probe_trace(q11_dispatching && q11_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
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
    } else if (message == WM_TIMER && wparam == Q11_TIMER) {
        q11_tick();
        result = 0;
    } else if (message == PROBE_MARK) {
        result = 0;
    } else {
        if (message == WM_CREATE && window == q11_a) {
            q11_create_children(window);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q11_depth--;
    return result;
}

static HWND q11_create(const char *class_name, const char *title, int x, int y)
{
    return CreateWindowExA(0, class_name, title, WS_OVERLAPPEDWINDOW, x, y, 320, 240, NULL, NULL,
                           GetModuleHandleA(NULL), NULL);
}

static void q11_register(const char *class_name, UINT style, int background)
{
    WNDCLASSA window_class;

    window_class.style = style;
    window_class.lpfnWndProc = q11_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (background + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = class_name;
    RegisterClassA(&window_class);
}

void w95t_entry(void)
{
    MSG message;
    BOOL got;

    probe_begin("Q11CLICK");
    probe_trace_mouse(1);
    q11_register("W95T_Q11", CS_HREDRAW | CS_VREDRAW, COLOR_WINDOW);
    q11_register("W95T_Q11K", 0, COLOR_BTNFACE);

    /* Out of the way of every window the probe makes. */
    q11_move(620, 10);

    probe_phase("create_a");
    q11_pending_name = "a";
    q11_pending_slot = &q11_a;
    q11_a = q11_create("W95T_Q11", "Q11A", 40, 40);
    probe_phase("create_b");
    q11_pending_name = "b";
    q11_b = q11_create("W95T_Q11", "Q11B", 240, 200);
    probe_check(q11_a != NULL && q11_b != NULL, "created");
    if (q11_a == NULL || q11_b == NULL) {
        probe_finish();
    }
    probe_phase("show_a");
    ShowWindow(q11_a, SW_SHOW);
    UpdateWindow(q11_a);
    probe_phase("show_b");
    ShowWindow(q11_b, SW_SHOW);
    UpdateWindow(q11_b);
    SetTimer(q11_a, Q11_TIMER, Q11_TICK_MS, NULL);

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
        q11_dispatching = 1;
        DispatchMessageA(&message);
        q11_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);

    probe_phase("destroy");
    DestroyWindow(q11_b);
    DestroyWindow(q11_a);
    probe_finish();
}
