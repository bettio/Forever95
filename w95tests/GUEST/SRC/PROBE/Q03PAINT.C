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
 * How invalidation turns into WM_PAINT: whether overlapping InvalidateRect
 * calls merge into one paint and with what rcPaint and fErase, what happens to
 * a WM_PAINT the program never validates, when UpdateWindow sends one, how a
 * rectangle outside the client is clipped, and whether a posted message
 * overtakes a pending paint.
 *
 * Each step runs from a posted PROBE_STEP and the paint that ends it posts the
 * next one. A watchdog timer moves on if a step's paint never comes, which is
 * itself a result. It calls only InvalidateRect beyond the plain window calls.
 */

#include "PROBE.H"

#define Q03_LAST_STEP 10
#define Q03_SKIPS 3
#define Q03_WATCHDOG 99
#define Q03_WATCHDOG_MS 1000

static HWND q03_window;
static int q03_depth;
static int q03_dispatching;
static int q03_step;
static int q03_skipped;
static int q03_default_paint;
static int q03_advanced;

static void q03_invalidate(const RECT *rect, BOOL erase)
{
    BOOL result = InvalidateRect(q03_window, rect, erase);

    probe_start("invalidate");
    if (rect != NULL) {
        probe_rect("rc", rect);
    } else {
        probe_str("rc", "null");
    }
    probe_u32("erase", (DWORD) erase);
    probe_u32("ret", (DWORD) result);
    probe_end();
}

static void q03_advance(void)
{
    if (!q03_advanced) {
        q03_advanced = 1;
        PostMessageA(q03_window, PROBE_STEP, (WPARAM) (q03_step + 1), 0);
    }
}

static void q03_run_step(int step)
{
    RECT first;
    RECT second;
    RECT outside;
    RECT client;
    BOOL result;

    first.left = 10;
    first.top = 10;
    first.right = 60;
    first.bottom = 40;
    second.left = 40;
    second.top = 20;
    second.right = 100;
    second.bottom = 70;
    outside.left = -20;
    outside.top = -20;
    outside.right = 30;
    outside.bottom = 30;

    q03_step = step;
    q03_advanced = 0;
    if (step != Q03_LAST_STEP) {
        SetTimer(q03_window, Q03_WATCHDOG, Q03_WATCHDOG_MS, NULL);
    }
    switch (step) {
        case 1:
            probe_phase("merge");
            q03_invalidate(&first, FALSE);
            q03_invalidate(&second, FALSE);
            break;

        case 2:
            probe_phase("erase_mix");
            q03_invalidate(&first, TRUE);
            q03_invalidate(&second, FALSE);
            break;

        case 3:
            probe_phase("whole");
            q03_invalidate(NULL, FALSE);
            break;

        case 4:
            probe_phase("unvalidated");
            q03_skipped = 0;
            q03_invalidate(&first, FALSE);
            break;

        case 5:
            probe_phase("update_clean");
            result = UpdateWindow(q03_window);
            probe_start("update");
            probe_u32("ret", (DWORD) result);
            probe_end();
            q03_advance();
            break;

        case 6:
            probe_phase("update_dirty");
            q03_invalidate(&first, FALSE);
            result = UpdateWindow(q03_window);
            probe_start("update");
            probe_u32("ret", (DWORD) result);
            probe_end();
            break;

        case 7:
            probe_phase("clipped");
            q03_invalidate(&outside, FALSE);
            break;

        case 8:
            probe_phase("post_vs_paint");
            q03_invalidate(&first, FALSE);
            PostMessageA(q03_window, PROBE_MARK, 8, 0);
            break;

        case 9:
            probe_phase("default_paint");
            q03_default_paint = 1;
            q03_invalidate(&first, TRUE);
            break;

        case Q03_LAST_STEP:
            probe_phase("client");
            result = GetClientRect(q03_window, &client);
            probe_start("client");
            probe_u32("ret", (DWORD) result);
            probe_rect("rc", &client);
            probe_end();
            probe_phase("destroy");
            KillTimer(q03_window, Q03_WATCHDOG);
            DestroyWindow(q03_window);
            break;

        default:
            break;
    }
}

static LRESULT q03_paint(HWND window)
{
    PAINTSTRUCT paint;
    HDC dc;

    if (q03_step == 4 && q03_skipped < Q03_SKIPS) {
        q03_skipped++;
        probe_start("skip");
        probe_u32("n", (DWORD) q03_skipped);
        probe_end();
        return 0;
    }
    if (q03_default_paint) {
        LRESULT result = DefWindowProcA(window, WM_PAINT, 0, 0);

        q03_default_paint = 0;
        probe_start("default");
        probe_hex("r", (DWORD) result);
        probe_end();
        q03_advance();
        return result;
    }
    dc = BeginPaint(window, &paint);
    probe_start("paint");
    probe_set("dc", dc);
    probe_u32("erase", (DWORD) paint.fErase);
    probe_rect("rc", &paint.rcPaint);
    probe_end();
    EndPaint(window, &paint);
    q03_advance();
    return 0;
}

static LRESULT CALLBACK q03_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (q03_window == NULL) {
        q03_window = window;
        probe_name_window(window, "self");
    }
    q03_depth++;
    probe_trace(q03_dispatching && q03_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        result = q03_paint(window);
    } else if (message == PROBE_STEP) {
        q03_run_step((int) wparam);
        result = 0;
    } else if (message == PROBE_MARK) {
        result = 0;
    } else if (message == WM_TIMER && wparam == Q03_WATCHDOG) {
        probe_start("watchdog");
        probe_u32("step", (DWORD) q03_step);
        probe_end();
        q03_advance();
        result = 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    q03_depth--;
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND window;
    MSG message;

    probe_begin("Q03PAINT");
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q03_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q03";
    RegisterClassA(&window_class);

    probe_phase("setup");
    window = CreateWindowExA(0, "W95T_Q03", "Q03PAINT", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                             NULL, instance, NULL);
    probe_check(window != NULL, "created");
    if (window == NULL) {
        probe_finish();
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    probe_phase("first");
    q03_step = 0;
    q03_advanced = 0;

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q03_dispatching = 1;
        DispatchMessageA(&message);
        q03_dispatching = 0;
    }
    probe_check(q03_step == Q03_LAST_STEP, "all_steps");
    probe_finish();
}
