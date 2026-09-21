/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it parses its own command line rather
 * than relying on argv.
 */

#include "WINUTIL.H"

#define WINUTIL_TIMER_ID 1
#define WINUTIL_TIMER_MS 1500

static const WinutilTest *winutil_active;
static int winutil_auto;

static int winutil_scan_auto(void)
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

int winutil_is_auto(void)
{
    return winutil_auto;
}

static LRESULT CALLBACK winutil_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    PAINTSTRUCT paint;
    HDC dc;
    RECT client;

    if (winutil_active != NULL && winutil_active->on_message != NULL) {
        int handled = 0;
        LRESULT result = winutil_active->on_message(window, message, wparam, lparam, &handled);

        if (handled) {
            return result;
        }
    }

    switch (message) {
        case WM_CREATE:
            if (winutil_auto) {
                SetTimer(window, WINUTIL_TIMER_ID, WINUTIL_TIMER_MS, NULL);
            }
            return 0;

        case WM_TIMER:
            if (wparam == WINUTIL_TIMER_ID) {
                KillTimer(window, WINUTIL_TIMER_ID);
                DestroyWindow(window);
            }
            return 0;

        case WM_PAINT:
            dc = BeginPaint(window, &paint);
            if (winutil_active != NULL && winutil_active->paint != NULL) {
                GetClientRect(window, &client);
                winutil_active->paint(window, dc, &client);
            }
            EndPaint(window, &paint);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

int winutil_run(const WinutilTest *test)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND window;
    MSG message;

    winutil_active = test;
    winutil_auto = winutil_scan_auto();

    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = winutil_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = test->class_name;
    if (RegisterClassA(&window_class) == 0) {
        return -1;
    }

    window = CreateWindowExA(0, test->class_name, test->title, WS_OVERLAPPEDWINDOW, 40, 40, 320,
                             240, NULL, NULL, instance, NULL);
    if (window == NULL) {
        return -1;
    }

    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return (int) message.wParam;
}
