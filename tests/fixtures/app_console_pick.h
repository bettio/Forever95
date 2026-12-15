/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows program code, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the fixtures that choose from a console window's font list share. An
 * item is chosen as D2's helper chose it on Windows 95, by the pointer and
 * keys, the only way a choice counts there: the window brought to the front,
 * a click on the list's button, Home, Down as many times as the item's
 * place, and Return. Everything here is static, as in app_support.h.
 */

#ifndef APP_CONSOLE_PICK_H
#define APP_CONSOLE_PICK_H

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                unsigned long dy, unsigned long dwData,
                                                unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) unsigned int __stdcall MapVirtualKeyA(unsigned int uCode,
                                                           unsigned int uMapType);

#define CB_GETCURSEL 0x0147U
#define CB_GETDROPPEDSTATE 0x0157U
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_RETURN 0x0D
#define VK_HOME 0x24
#define VK_DOWN 0x28

/* Two seconds for another process's window to come to a state. */
#define CONSOLE_PICK_TRIES 200
#define CONSOLE_PICK_TRY_MS 10

/* How far inside the list's right side its button is clicked, as D2's helper did. */
#define CONSOLE_PICK_BUTTON_INSET 9

/* The console's window once its view has made it and shows it, titled @p title. */
static void *console_pick_window(const char *title)
{
    int tries;

    for (tries = 0; tries < CONSOLE_PICK_TRIES; tries++) {
        void *window = FindWindowA("tty", title);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(CONSOLE_PICK_TRY_MS);
    }

    return 0;
}

/* The font list in the window's band. */
static void *console_pick_list(void *window)
{
    return FindWindowExA(window, 0, "ComboBox", 0);
}

static void console_pick_key(unsigned char key, int extended)
{
    unsigned char scan = (unsigned char) MapVirtualKeyA(key, 0);
    unsigned long flags = extended ? KEYEVENTF_EXTENDEDKEY : 0;

    keybd_event(key, scan, flags, 0);
    keybd_event(key, scan, flags | KEYEVENTF_KEYUP, 0);
}

/* Whether the list comes down, or goes up, within two seconds. */
static int console_pick_dropped(void *list, int dropped)
{
    int tries;

    for (tries = 0; tries < CONSOLE_PICK_TRIES; tries++) {
        if ((SendMessageA(list, CB_GETDROPPEDSTATE, 0, 0) != 0) == (dropped != 0)) {
            return 1;
        }
        Sleep(CONSOLE_PICK_TRY_MS);
    }

    return 0;
}

/* The click that brings the list down: whether it came. */
static int console_pick_drop(void *window, void *list)
{
    RECT rect = {0, 0, 0, 0};

    SetForegroundWindow(window);
    if (!GetWindowRect(list, &rect)) {
        return 0;
    }
    SetCursorPos((int) rect.right - CONSOLE_PICK_BUTTON_INSET, (int) (rect.top + rect.bottom) / 2);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);

    return console_pick_dropped(list, 1);
}

/* The keys that choose @p item in the list that is down: whether it went up with it chosen. */
static int console_pick_choose(void *list, int item)
{
    int index;

    console_pick_key(VK_HOME, 1);
    for (index = 0; index < item; index++) {
        console_pick_key(VK_DOWN, 1);
    }
    console_pick_key(VK_RETURN, 0);

    return console_pick_dropped(list, 0) && SendMessageA(list, CB_GETCURSEL, 0, 0) == item;
}

static int console_pick_item(void *window, void *list, int item)
{
    return console_pick_drop(window, list) && console_pick_choose(list, item);
}

/* Whether the window, which another process sizes, comes to @p expected within two seconds. */
static int console_pick_comes_to(void *window, const RECT *expected)
{
    int tries;

    for (tries = 0; tries < CONSOLE_PICK_TRIES; tries++) {
        RECT rect = {0, 0, 0, 0};

        if (GetWindowRect(window, &rect) && rect.left == expected->left &&
            rect.top == expected->top && rect.right == expected->right &&
            rect.bottom == expected->bottom) {
            return 1;
        }
        Sleep(CONSOLE_PICK_TRY_MS);
    }

    return 0;
}

#endif /* APP_CONSOLE_PICK_H */
