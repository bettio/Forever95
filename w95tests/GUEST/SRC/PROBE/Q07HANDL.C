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
 * What the handles look like and how the window calls fail. It prints raw
 * handle values (atoms, HWNDs, DCs, cursors, stock objects, module handles),
 * whether a destroyed HWND comes back, what a stale or unknown handle does to
 * the common calls and which error it leaves, how class names compare, and
 * what DefWindowProcA returns for a table of messages. The raw values are
 * this machine's; only their shape is meant to be read.
 */

#include "PROBE.H"

#define Q07_WINDOWS 3

static LRESULT CALLBACK q07_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY) {
        probe_start("destroyed");
        probe_window("window", window);
        probe_end();
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static ATOM q07_register(const char *name)
{
    WNDCLASSA window_class;

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q07_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = name;
    return RegisterClassA(&window_class);
}

static HWND q07_create(const char *class_name)
{
    return CreateWindowExA(0, class_name, "Q07HANDL", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                           NULL, GetModuleHandleA(NULL), NULL);
}

static void q07_result(const char *what, DWORD value)
{
    probe_start(what);
    probe_hex("ret", value);
    probe_u32("error", GetLastError());
    probe_end();
}

static void q07_classes(void)
{
    ATOM first;

    SetLastError(0);
    first = q07_register("W95T_Q07A");
    q07_result("register_a", first);
    SetLastError(0);
    q07_result("register_a_again", q07_register("W95T_Q07A"));
    SetLastError(0);
    q07_result("register_a_lower", q07_register("w95t_q07a"));
    SetLastError(0);
    q07_result("register_b", q07_register("W95T_Q07B"));
}

static void q07_default(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result = DefWindowProcA(window, message, wparam, lparam);
    const char *name = probe_message_name(message);

    probe_start("default");
    if (name != NULL) {
        probe_str("message", name);
    } else {
        probe_hex("message", message);
    }
    probe_hex("ret", (DWORD) result);
    probe_end();
}

static void q07_default_procs(HWND window)
{
    HDC dc = GetDC(window);
    RECT update;

    q07_default(window, WM_CREATE, 0, 0);
    q07_default(window, WM_USER, 0, 0);
    q07_default(window, PROBE_MARK, 1, 2);
    q07_default(window, WM_TIMER, 1, 0);
    q07_default(window, WM_ERASEBKGND, (WPARAM) dc, 0);
    q07_default(window, WM_QUERYOPEN, 0, 0);
    q07_default(window, WM_QUERYENDSESSION, 0, 0);
    q07_default(window, WM_GETTEXTLENGTH, 0, 0);
    q07_default(window, WM_NCACTIVATE, TRUE, 0);
    q07_default(window, WM_ACTIVATE, WA_ACTIVE, 0);
    q07_default(window, WM_SHOWWINDOW, TRUE, 0);
    q07_default(window, WM_SIZE, 0, 0);
    q07_default(window, WM_MOVE, 0, 0);
    q07_default(window, WM_DESTROY, 0, 0);
    ReleaseDC(window, dc);

    InvalidateRect(window, NULL, FALSE);
    q07_default(window, WM_PAINT, 0, 0);
    probe_start("after_default_paint");
    probe_u32("update", (DWORD) GetUpdateRect(window, &update, FALSE));
    probe_end();

    q07_default(window, WM_CLOSE, 0, 0);
    probe_start("after_close");
    probe_u32("is_window", (DWORD) IsWindow(window));
    probe_end();
}

static void q07_windows(void)
{
    HWND windows[Q07_WINDOWS];
    HWND again;
    HWND lower;
    RECT rect;
    int index;

    for (index = 0; index < Q07_WINDOWS; index++) {
        windows[index] = q07_create("W95T_Q07A");
        probe_start("window");
        probe_u32("n", (DWORD) index);
        probe_hex("hwnd", (DWORD) windows[index]);
        probe_end();
    }
    probe_name_window(windows[0], "w0");
    probe_name_window(windows[1], "w1");
    probe_name_window(windows[2], "w2");
    probe_start("desktop");
    probe_hex("hwnd", (DWORD) GetDesktopWindow());
    probe_end();

    SetLastError(0);
    q07_result("destroy_w1", (DWORD) DestroyWindow(windows[1]));
    again = q07_create("W95T_Q07A");
    probe_start("recreated");
    probe_hex("hwnd", (DWORD) again);
    probe_u32("same_as_w1", (DWORD) (again == windows[1]));
    probe_end();

    SetLastError(0);
    q07_result("is_window_w1", (DWORD) IsWindow(windows[1]));
    SetLastError(0);
    q07_result("destroy_w1_again", (DWORD) DestroyWindow(windows[1]));
    SetLastError(0);
    q07_result("show_w1", (DWORD) ShowWindow(windows[1], SW_SHOW));
    SetLastError(0);
    q07_result("update_w1", (DWORD) UpdateWindow(windows[1]));
    SetLastError(0);
    q07_result("client_w1", (DWORD) GetClientRect(windows[1], &rect));
    SetLastError(0);
    q07_result("post_w1", (DWORD) PostMessageA(windows[1], PROBE_MARK, 0, 0));
    SetLastError(0);
    q07_result("invalidate_w1", (DWORD) InvalidateRect(windows[1], NULL, FALSE));
    SetLastError(0);
    q07_result("settimer_w1", (DWORD) SetTimer(windows[1], 1, 100, NULL));
    SetLastError(0);
    q07_result("defproc_w1", (DWORD) DefWindowProcA(windows[1], WM_USER, 0, 0));
    SetLastError(0);
    q07_result("is_window_bogus", (DWORD) IsWindow((HWND) 0x1234));
    SetLastError(0);
    q07_result("destroy_bogus", (DWORD) DestroyWindow((HWND) 0x1234));

    SetLastError(0);
    q07_result("create_unknown", (DWORD) q07_create("W95T_Q07_NONE"));
    SetLastError(0);
    lower = q07_create("w95t_q07b");
    q07_result("create_lowercase", (DWORD) (lower != NULL));
    if (lower != NULL) {
        DestroyWindow(lower);
    }

    q07_default_procs(windows[0]);

    DestroyWindow(again);
    DestroyWindow(windows[2]);
}

static void q07_objects(void)
{
    HWND window = q07_create("W95T_Q07A");
    HDC window_dc = GetDC(window);
    HDC screen_dc = GetDC(NULL);
    int index;

    probe_start("dc");
    probe_hex("window", (DWORD) window_dc);
    probe_hex("screen", (DWORD) screen_dc);
    probe_end();
    ReleaseDC(NULL, screen_dc);
    ReleaseDC(window, window_dc);
    DestroyWindow(window);

    probe_start("cursor");
    probe_hex("arrow", (DWORD) LoadCursorA(NULL, IDC_ARROW));
    probe_hex("arrow_again", (DWORD) LoadCursorA(NULL, IDC_ARROW));
    probe_hex("ibeam", (DWORD) LoadCursorA(NULL, IDC_IBEAM));
    probe_end();
    for (index = 0; index <= 17; index += 6) {
        int column;

        probe_start("stock");
        probe_u32("first", (DWORD) index);
        for (column = 0; column < 6 && index + column <= 17; column++) {
            char key[4];

            key[0] = 's';
            key[1] = (char) ('0' + column);
            key[2] = '\0';
            probe_hex(key, (DWORD) GetStockObject(index + column));
        }
        probe_end();
    }
    probe_start("module");
    probe_hex("self", (DWORD) GetModuleHandleA(NULL));
    probe_hex("kernel32", (DWORD) GetModuleHandleA("KERNEL32"));
    probe_hex("user32", (DWORD) GetModuleHandleA("USER32"));
    probe_hex("gdi32", (DWORD) GetModuleHandleA("GDI32"));
    probe_end();
}

void w95t_entry(void)
{
    probe_begin("Q07HANDL");
    q07_classes();
    q07_windows();
    q07_objects();
    probe_finish();
}
