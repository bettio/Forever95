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
 * The life of one ordinary top-level window, message by message: what
 * CreateWindowExA, ShowWindow and UpdateWindow send, what the first
 * GetMessageA/DispatchMessageA loop delivers, and what DestroyWindow sends.
 *
 * It calls nothing beyond the window calls a plain VC++ 2.0 program makes
 * (the U fixtures' set plus PostMessageA), so the same bytes can be run
 * elsewhere and compared with this trace line for line.
 */

#include "PROBE.H"

static HWND q01_window;
static int q01_depth;
static int q01_dispatching;
static int q01_painted;
static int q01_params;

static LRESULT CALLBACK q01_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (q01_window == NULL) {
        q01_window = window;
        probe_name_window(window, "self");
    }
    q01_depth++;
    probe_trace(q01_dispatching && q01_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);

    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);

        probe_start("paint");
        probe_set("dc", dc);
        probe_u32("erase", (DWORD) paint.fErase);
        probe_rect("rc", &paint.rcPaint);
        probe_end();
        EndPaint(window, &paint);
        if (!q01_painted) {
            q01_painted = 1;
            PostMessageA(window, PROBE_STEP, 1, 0);
        }
        result = 0;
    } else if (message == PROBE_STEP) {
        BOOL destroyed;

        probe_phase("destroy");
        destroyed = DestroyWindow(window);
        probe_start("destroy");
        probe_u32("ret", (DWORD) destroyed);
        probe_end();
        probe_phase("drain");
        result = 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(5);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }

    if (message == WM_NCCALCSIZE && lparam != 0) {
        probe_start("nccalcsize");
        probe_rect("out", (const RECT *) lparam);
        probe_end();
    }
    if (message == WM_GETMINMAXINFO && lparam != 0) {
        const MINMAXINFO *info = (const MINMAXINFO *) lparam;

        probe_start("minmax");
        probe_point("max", info->ptMaxSize.x, info->ptMaxSize.y);
        probe_point("maxpos", info->ptMaxPosition.x, info->ptMaxPosition.y);
        probe_point("mintrack", info->ptMinTrackSize.x, info->ptMinTrackSize.y);
        probe_point("maxtrack", info->ptMaxTrackSize.x, info->ptMaxTrackSize.y);
        probe_end();
    }
    if ((message == WM_NCCREATE || message == WM_CREATE) && lparam != 0) {
        const CREATESTRUCTA *create = (const CREATESTRUCTA *) lparam;

        if (create->lpCreateParams == (LPVOID) &q01_params) {
            q01_params++;
        }
    }
    probe_result(message, result);
    q01_depth--;
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND window;
    MSG message;
    ATOM atom;
    BOOL shown;
    BOOL updated;
    BOOL got;

    probe_begin("Q01CREAT");
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q01_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q01";
    atom = RegisterClassA(&window_class);
    probe_start("register");
    probe_set("atom", (const void *) (DWORD) atom);
    probe_set("cursor", window_class.hCursor);
    probe_end();

    probe_phase("create");
    window = CreateWindowExA(0, "W95T_Q01", "Q01CREAT", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                             NULL, instance, &q01_params);
    probe_start("create");
    probe_window("ret", window);
    probe_u32("params", (DWORD) q01_params);
    probe_end();
    probe_check(window != NULL, "created");
    if (window == NULL) {
        probe_finish();
    }

    probe_phase("show");
    shown = ShowWindow(window, SW_SHOW);
    probe_start("show");
    probe_u32("ret", (DWORD) shown);
    probe_end();

    probe_phase("update");
    updated = UpdateWindow(window);
    probe_start("update");
    probe_u32("ret", (DWORD) updated);
    probe_end();

    probe_phase("loop");
    for (;;) {
        BOOL translated;

        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        translated = TranslateMessage(&message);
        if (translated) {
            probe_start("translated");
            probe_end();
        }
        q01_dispatching = 1;
        DispatchMessageA(&message);
        q01_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_start("quit");
    probe_s32("ret", (long) got);
    probe_window("window", message.hwnd);
    probe_u32("w", (DWORD) message.wParam);
    probe_hex("l", (DWORD) message.lParam);
    probe_end();
    probe_check(q01_painted, "painted");
    probe_finish();
}
