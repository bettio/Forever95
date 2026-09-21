/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#include "RAWTEST.H"

#define U09_TIMER_ID 1
#define U09_TARGET 3

static int u09_ticks;

static int u09_is_auto(void)
{
    const char *command = GetCommandLineA();
    int index;

    if (command == NULL) {
        return 0;
    }
    for (index = 0; command[index] != '\0'; index++) {
        if (command[index] == '/' && command[index + 1] == 'a' && command[index + 2] == 'u' &&
            command[index + 3] == 't' && command[index + 4] == 'o') {
            return 1;
        }
    }
    return 0;
}

static LRESULT CALLBACK u09_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_CREATE) {
        SetTimer(window, U09_TIMER_ID, 200, NULL);
        return 0;
    }
    if (message == WM_TIMER && wparam == U09_TIMER_ID) {
        u09_ticks++;
        if (u09_ticks >= U09_TARGET) {
            KillTimer(window, U09_TIMER_ID);
            DestroyWindow(window);
        }
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND window;
    MSG message;

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = u09_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_U09";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "W95T_U09", "U09TIME", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                             NULL, instance, NULL);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (u09_is_auto()) {
        rawtest_begin("U09TIME");
        rawtest_check_u32((DWORD) u09_ticks, U09_TARGET, "ticks");
        rawtest_finish();
    }
    ExitProcess((UINT) message.wParam);
}
