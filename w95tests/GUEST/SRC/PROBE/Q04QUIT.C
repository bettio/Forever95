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
 * The order GetMessageA hands out what is pending, and what WM_QUIT is.
 *
 * Round 1 leaves a posted window message, a paint, a quit, a second posted
 * window message and a thread message (PostMessageA with no window) pending
 * at once. Round 2 posts two quits and a message after the first quit has been
 * retrieved. Round 3 ends with the quit WM_DESTROY posts. Every retrieval is
 * traced with GetMessageA's result, so the trace shows the priority order,
 * WM_QUIT's MSG fields, whether a quit is retrieved once or keeps coming, and
 * which of two quit codes wins.
 */

#include "PROBE.H"

#define Q04_LIMIT 60

static HWND q04_window;
static int q04_depth;
static int q04_dispatching;
static int q04_painted;

static LRESULT CALLBACK q04_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (q04_window == NULL) {
        q04_window = window;
        probe_name_window(window, "self");
    }
    q04_depth++;
    probe_trace(q04_dispatching && q04_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        probe_start("paint");
        probe_rect("rc", &paint.rcPaint);
        probe_end();
        EndPaint(window, &paint);
        if (!q04_painted) {
            q04_painted = 1;
            PostMessageA(window, PROBE_STEP, 1, 0);
        }
        result = 0;
    } else if (message == PROBE_STEP && wparam == 1) {
        BOOL posted;

        probe_phase("round1");
        posted = PostMessageA(window, PROBE_MARK, 1, 0);
        probe_start("post");
        probe_u32("mark", 1);
        probe_u32("ret", (DWORD) posted);
        probe_end();
        InvalidateRect(window, NULL, FALSE);
        PostQuitMessage(7);
        PostMessageA(window, PROBE_MARK, 2, 0);
        posted = PostMessageA(NULL, PROBE_MARK, 3, 0);
        probe_start("post");
        probe_u32("mark", 3);
        probe_str("window", "null");
        probe_u32("ret", (DWORD) posted);
        probe_end();
        result = 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(10);
        result = 0;
    } else if (message == PROBE_MARK || message == PROBE_STEP) {
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    q04_depth--;
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND window;
    MSG message;
    int quits = 0;
    int count;

    probe_begin("Q04QUIT");
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q04_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q04";
    RegisterClassA(&window_class);

    probe_phase("setup");
    window = CreateWindowExA(0, "W95T_Q04", "Q04QUIT", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                             NULL, instance, NULL);
    probe_check(window != NULL, "created");
    if (window == NULL) {
        probe_finish();
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    probe_phase("first");

    for (count = 0; count < Q04_LIMIT && quits < 3; count++) {
        BOOL got = GetMessageA(&message, NULL, 0, 0);

        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        probe_start("got");
        probe_s32("ret", (long) got);
        probe_end();
        if (got < 0) {
            break;
        }
        if (got == 0) {
            quits++;
            if (quits == 1) {
                probe_phase("round2");
                PostQuitMessage(8);
                PostQuitMessage(9);
                PostMessageA(window, PROBE_MARK, 5, 0);
            } else if (quits == 2) {
                probe_phase("round3");
                DestroyWindow(window);
            }
            continue;
        }
        TranslateMessage(&message);
        q04_dispatching = 1;
        DispatchMessageA(&message);
        q04_dispatching = 0;
    }
    probe_check(quits == 3, "three_quits");
    probe_finish();
}
