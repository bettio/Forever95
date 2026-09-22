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
 * What one process can see and do of another's windows and classes. The
 * parent registers W95T_Q08, shows a window and starts itself again with
 * "/child <hwnd>". The child registers the same class name and one of its
 * own, then tries the common calls on the parent's HWND (including destroying
 * it) and posts it two messages. While the child is still alive the parent
 * tries the child's private class; the child then exits without destroying its
 * window, and the parent looks at what is left.
 *
 * Both processes write to the same inherited output, so the child's lines sit
 * between the parent's, tagged child_*.
 */

#include "PROBE.H"

#define Q08_CHILD_ARGUMENT "/child"
#define Q08_CHILD_LINGER_MS 800
#define Q08_WAIT_SLICE_MS 20

static HWND q08_child_window;

static LRESULT CALLBACK q08_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DESTROY) {
        probe_start("destroyed");
        probe_window("window", window);
        probe_end();
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static ATOM q08_register(const char *name)
{
    WNDCLASSA window_class;

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q08_proc;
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

static HWND q08_create(const char *class_name, int x, int y)
{
    return CreateWindowExA(0, class_name, "Q08SCOPE", WS_OVERLAPPEDWINDOW, x, y, 240, 160, NULL,
                           NULL, GetModuleHandleA(NULL), NULL);
}

static void q08_result(const char *what, DWORD value)
{
    probe_start(what);
    probe_hex("ret", value);
    probe_u32("error", GetLastError());
    probe_end();
}

static void q08_try_class(const char *what, const char *class_name)
{
    HWND window;

    SetLastError(0);
    window = q08_create(class_name, 300, 200);
    q08_result(what, (DWORD) (window != NULL));
    if (window != NULL) {
        DestroyWindow(window);
    }
}

static void q08_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        probe_trace('P', message.hwnd, message.message, message.wParam, message.lParam);
        if (message.message == PROBE_READY) {
            q08_child_window = (HWND) message.lParam;
            probe_name_window(q08_child_window, "child");
            q08_try_class("parent_uses_child_class_live", "W95T_Q08C");
            probe_start("parent_sees_child");
            probe_u32("is_window", (DWORD) IsWindow(q08_child_window));
            probe_end();
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

static void q08_child(void)
{
    HWND parent = (HWND) probe_argument_hex(Q08_CHILD_ARGUMENT);
    HWND own;
    HWND found;
    RECT rect;
    DWORD pid = 0;
    DWORD tid;

    probe_name_window(parent, "parent");
    SetLastError(0);
    q08_result("child_register_same", q08_register("W95T_Q08"));
    SetLastError(0);
    q08_result("child_register_own", q08_register("W95T_Q08C"));
    own = q08_create("W95T_Q08", 300, 200);
    probe_name_window(own, "child");
    probe_start("child_window");
    probe_window("hwnd", own);
    probe_end();
    if (own != NULL) {
        ShowWindow(own, SW_SHOW);
        UpdateWindow(own);
    }
    q08_pump();

    SetLastError(0);
    q08_result("child_is_window_parent", (DWORD) IsWindow(parent));
    SetLastError(0);
    q08_result("child_window_rect_parent", (DWORD) GetWindowRect(parent, &rect));
    probe_start("child_parent_rect");
    probe_rect("rc", &rect);
    probe_end();
    SetLastError(0);
    q08_result("child_client_rect_parent", (DWORD) GetClientRect(parent, &rect));
    tid = GetWindowThreadProcessId(parent, &pid);
    probe_start("child_parent_owner");
    probe_u32("tid_set", (DWORD) (tid != 0));
    probe_u32("same_tid", (DWORD) (tid == GetCurrentThreadId()));
    probe_u32("same_pid", (DWORD) (pid == GetCurrentProcessId()));
    probe_end();
    found = FindWindowA("W95T_Q08", NULL);
    probe_start("child_find");
    probe_window("found", found);
    probe_end();
    SetLastError(0);
    q08_result("child_post_parent", (DWORD) PostMessageA(parent, PROBE_MARK, 0x1234, 0));
    SetLastError(0);
    q08_result("child_invalidate_parent", (DWORD) InvalidateRect(parent, NULL, FALSE));
    SetLastError(0);
    q08_result("child_destroy_parent", (DWORD) DestroyWindow(parent));
    SetLastError(0);
    q08_result("child_ready", (DWORD) PostMessageA(parent, PROBE_READY, 0, (LPARAM) own));
    Sleep(Q08_CHILD_LINGER_MS);
    q08_pump();
    probe_start("child_exit");
    probe_str("destroyed_own", "no");
    probe_end();
    probe_exit(0);
}

static void q08_parent(void)
{
    HWND parent;
    char arguments[32];
    DWORD length = 0;
    const char *word = Q08_CHILD_ARGUMENT " ";
    PROCESS_INFORMATION process;
    DWORD code = 0;
    HWND found;

    SetLastError(0);
    q08_result("parent_register", q08_register("W95T_Q08"));
    parent = q08_create("W95T_Q08", 40, 40);
    probe_check(parent != NULL, "created");
    if (parent == NULL) {
        probe_finish();
    }
    probe_name_window(parent, "parent");
    ShowWindow(parent, SW_SHOW);
    UpdateWindow(parent);
    q08_pump();

    while (word[length] != '\0') {
        arguments[length] = word[length];
        length++;
    }
    probe_format_hex(arguments, length, (DWORD) parent);
    probe_check(probe_spawn_self(arguments, &process), "spawned");
    if (process.hProcess == NULL) {
        probe_finish();
    }
    while (WaitForSingleObject(process.hProcess, Q08_WAIT_SLICE_MS) == WAIT_TIMEOUT) {
        q08_pump();
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("parent_child_exited");
    probe_u32("code", code);
    probe_end();
    q08_pump();

    SetLastError(0);
    q08_result("parent_is_window_child", (DWORD) IsWindow(q08_child_window));
    q08_try_class("parent_uses_child_class_after", "W95T_Q08C");
    SetLastError(0);
    q08_result("parent_is_window_self", (DWORD) IsWindow(parent));
    found = FindWindowA("W95T_Q08", NULL);
    probe_start("parent_find");
    probe_window("found", found);
    probe_end();
    DestroyWindow(parent);
    q08_pump();
    probe_finish();
}

void w95t_entry(void)
{
    probe_begin("Q08SCOPE");
    if (probe_has_argument(Q08_CHILD_ARGUMENT)) {
        q08_child();
    }
    q08_parent();
}
