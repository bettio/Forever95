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
 * What a parent hears from its children, and what the children look like.
 * The parent creates, in its WM_CREATE, the three children the U fixtures
 * make: a STATIC as U05CHILD does, a push button as U06BUTN does, and one of
 * the probe's own class, then sets its own title as U07BCMD does. Everything
 * the parent and its own child receive is traced through creation, show,
 * the first paints, SetWindowTextA on a shown window and on both controls,
 * and destruction. The controls themselves run the system's code and are
 * not traced; what they send their parent is.
 *
 * Then the screen is read: the children's rectangles, and runs of pixels
 * across the static and the button, so that their borders, face colours and
 * where their text lands can be drawn the same way.
 */

#include "PROBE.H"

#define Q10_STATIC_X 10
#define Q10_STATIC_Y 10
#define Q10_STATIC_W 120
#define Q10_STATIC_H 30
#define Q10_BUTTON_X 20
#define Q10_BUTTON_Y 50
#define Q10_BUTTON_W 140
#define Q10_BUTTON_H 32
#define Q10_BUTTON_ID 100
#define Q10_KID_ID 200
#define Q10_SETTLE_MS 300

static HWND q10_parent;
static HWND q10_static;
static HWND q10_button;
static HWND q10_kid;
static int q10_depth;
static int q10_pumping;
static const char *q10_pending_name;

/* A child is named when its parent hears of it, before that line is traced,
 * so that the notification itself names it. */
static void q10_name_child(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != WM_PARENTNOTIFY || LOWORD(wparam) != WM_CREATE) {
        return;
    }
    if (HIWORD(wparam) == Q10_BUTTON_ID) {
        probe_name_window((HWND) lparam, "button");
    } else if (HIWORD(wparam) == Q10_KID_ID) {
        probe_name_window((HWND) lparam, "kid");
    } else {
        probe_name_window((HWND) lparam, "static");
    }
}

static void q10_create_children(HWND parent)
{
    HINSTANCE instance = GetModuleHandleA(NULL);

    q10_static = CreateWindowExA(0, "STATIC", "child", WS_CHILD | WS_VISIBLE, Q10_STATIC_X,
                                 Q10_STATIC_Y, Q10_STATIC_W, Q10_STATIC_H, parent, NULL, instance,
                                 NULL);
    probe_start("created");
    probe_window("static", q10_static);
    probe_end();
    q10_button = CreateWindowExA(0, "BUTTON", "Click me", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 Q10_BUTTON_X, Q10_BUTTON_Y, Q10_BUTTON_W, Q10_BUTTON_H, parent,
                                 (HMENU) Q10_BUTTON_ID, instance, NULL);
    probe_start("created");
    probe_window("button", q10_button);
    probe_end();
    q10_pending_name = "kid";
    q10_kid = CreateWindowExA(0, "W95T_Q10K", "kid", WS_CHILD | WS_VISIBLE, 180, 10, 100, 60,
                              parent, (HMENU) Q10_KID_ID, instance, NULL);
    probe_start("created");
    probe_window("kid", q10_kid);
    probe_end();
    probe_check(q10_static != NULL && q10_button != NULL && q10_kid != NULL, "children");
    SetWindowTextA(parent, "Clicks: 0");
}

static LRESULT CALLBACK q10_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_NCCREATE && q10_pending_name != NULL) {
        probe_name_window(window, q10_pending_name);
        if (q10_parent == NULL) {
            q10_parent = window;
        }
        q10_pending_name = NULL;
    }
    q10_name_child(message, wparam, lparam);
    q10_depth++;
    probe_trace(q10_pumping && q10_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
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
    } else {
        if (message == WM_CREATE && window == q10_parent) {
            q10_create_children(window);
        }
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    q10_depth--;
    return result;
}

/* Every message is traced as it is taken, including those for the
 * controls, whose paints are the reason they send anything. */
static void q10_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        probe_trace('P', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q10_pumping = 1;
        DispatchMessageA(&message);
        q10_pumping = 0;
    }
}

static void q10_rect(const char *name, HWND window)
{
    RECT outer;
    RECT client;

    GetWindowRect(window, &outer);
    GetClientRect(window, &client);
    probe_start("rect");
    probe_str("window", name);
    probe_rect("outer", &outer);
    probe_rect("client", &client);
    probe_u32("id", (DWORD) GetDlgCtrlID(window));
    probe_end();
}

/* One line per run of equal pixels, so a border reads as its widths. */
static void q10_runs(HDC screen, const char *what, long x0, long y0, long dx, long dy, int count)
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

/* The box of the pixels inside @p inner that differ from its first pixel. */
static void q10_ink(HDC screen, const char *what, const RECT *inner)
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
    probe_str("scan", what);
    probe_hex("face", face);
    probe_u32("inked", inked);
    probe_point("first", left, top);
    probe_point("last", right, bottom);
    probe_end();
}

static void q10_scan(const char *name, HWND window)
{
    HDC screen = GetDC(NULL);
    RECT outer;
    RECT inner;
    long middle_x;
    long middle_y;
    char what[16];
    DWORD length = 0;

    GetWindowRect(window, &outer);
    middle_x = (outer.left + outer.right) / 2;
    middle_y = (outer.top + outer.bottom) / 2;
    while (name[length] != '\0' && length < 10) {
        what[length] = name[length];
        length++;
    }
    what[length] = '_';
    what[length + 2] = '\0';
    what[length + 1] = 'r';
    q10_runs(screen, what, outer.left - 2, middle_y, 1, 0,
             (int) (outer.right - outer.left + 4));
    what[length + 1] = 'c';
    q10_runs(screen, what, middle_x, outer.top - 2, 0, 1, (int) (outer.bottom - outer.top + 4));
    what[length + 1] = 'e';
    q10_runs(screen, what, outer.left + 4, outer.top - 2, 0, 1,
             (int) (outer.bottom - outer.top + 4));
    inner.left = outer.left + 4;
    inner.top = outer.top + 4;
    inner.right = outer.right - 4;
    inner.bottom = outer.bottom - 4;
    what[length + 1] = 'i';
    q10_ink(screen, what, &inner);
    ReleaseDC(NULL, screen);
}

static void q10_settle(void)
{
    q10_pump();
    Sleep(Q10_SETTLE_MS);
    q10_pump();
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);

    probe_begin("Q10CHILD");
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q10_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q10";
    RegisterClassA(&window_class);
    window_class.style = 0;
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszClassName = "W95T_Q10K";
    RegisterClassA(&window_class);

    probe_phase("create");
    q10_pending_name = "parent";
    q10_parent = CreateWindowExA(0, "W95T_Q10", "Q10CHILD", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                                 NULL, NULL, instance, NULL);
    probe_check(q10_parent != NULL, "created");
    if (q10_parent == NULL) {
        probe_finish();
    }

    probe_phase("show");
    ShowWindow(q10_parent, SW_SHOW);
    probe_phase("update");
    UpdateWindow(q10_parent);
    probe_phase("pump");
    q10_settle();

    probe_phase("measure");
    q10_rect("parent", q10_parent);
    q10_rect("static", q10_static);
    q10_rect("button", q10_button);
    q10_rect("kid", q10_kid);
    probe_start("focus");
    probe_window("focus", GetFocus());
    probe_window("active", GetActiveWindow());
    probe_window("capture", GetCapture());
    probe_end();
    q10_scan("static", q10_static);
    q10_scan("button", q10_button);

    probe_phase("title_shown");
    SetWindowTextA(q10_parent, "Clicks: 1");
    q10_settle();

    probe_phase("text_static");
    SetWindowTextA(q10_static, "changed");
    q10_settle();

    probe_phase("text_button");
    SetWindowTextA(q10_button, "Pushed");
    q10_settle();

    probe_phase("destroy");
    DestroyWindow(q10_parent);
    q10_settle();
    probe_finish();
}
