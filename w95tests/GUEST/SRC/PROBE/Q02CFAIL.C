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
 * What a WndProc can do to CreateWindowExA from inside it: refuse
 * WM_NCCREATE, fail WM_CREATE with -1, or destroy the window during
 * WM_CREATE. Each case traces the messages the window gets, CreateWindowExA's
 * result and GetLastError, and whether the handle is still a window after.
 */

#include "PROBE.H"

#define Q02_REFUSE_NCCREATE 1
#define Q02_FAIL_CREATE 2
#define Q02_DESTROY_IN_CREATE 3
#define Q02_NORMAL 4

static int q02_mode;
static HWND q02_window;

static LRESULT CALLBACK q02_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (q02_window == NULL) {
        q02_window = window;
        probe_name_window(window, "self");
    }
    probe_trace('S', window, message, wparam, lparam);
    if (message == WM_NCCREATE && q02_mode == Q02_REFUSE_NCCREATE) {
        result = FALSE;
    } else if (message == WM_CREATE && q02_mode == Q02_FAIL_CREATE) {
        result = -1;
    } else if (message == WM_CREATE && q02_mode == Q02_DESTROY_IN_CREATE) {
        BOOL destroyed = DestroyWindow(window);

        probe_start("destroy_in_create");
        probe_u32("ret", (DWORD) destroyed);
        probe_end();
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_result(message, result);
    return result;
}

static void q02_run(int mode, const char *phase)
{
    HWND window;
    HWND named;
    DWORD error;

    q02_mode = mode;
    q02_window = NULL;
    probe_phase(phase);
    SetLastError(0);
    window = CreateWindowExA(0, "W95T_Q02", "Q02CFAIL", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                             NULL, NULL, GetModuleHandleA(NULL), NULL);
    error = GetLastError();
    named = q02_window;
    probe_start("create");
    probe_window("ret", window);
    probe_window("seen", named);
    probe_u32("error", error);
    if (named != NULL) {
        probe_u32("is_window", (DWORD) IsWindow(named));
    }
    probe_end();
    if (window != NULL && IsWindow(window)) {
        DestroyWindow(window);
    }
}

void w95t_entry(void)
{
    WNDCLASSA window_class;

    probe_begin("Q02CFAIL");
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q02_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q02";
    probe_check(RegisterClassA(&window_class) != 0, "registered");

    q02_run(Q02_REFUSE_NCCREATE, "refuse_nccreate");
    q02_run(Q02_FAIL_CREATE, "fail_create");
    q02_run(Q02_DESTROY_IN_CREATE, "destroy_in_create");
    q02_run(Q02_NORMAL, "normal");
    probe_finish();
}
