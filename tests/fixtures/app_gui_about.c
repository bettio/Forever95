/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The about box and message boxes, answered from the keyboard: each key is
 * queued before its box is up, and reaches the box's button once the box has
 * the focus. ShellAboutA answers TRUE once closed, Esc answers IDCANCEL, Enter
 * the default button, and the owner has the foreground back afterwards. The
 * boxes' class, #32770, answers to its atom, 32770, as Windows 95's does. One
 * bit per rule that held, with the app_checks signature (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MB_OKCANCEL 0x0001U
#define MB_YESNO 0x0004U
#define IDCANCEL 2
#define IDYES 6
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define SCAN_RETURN 0x1C
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002U
#define DIALOG_ATOM 32770UL

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                  WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall ShellAboutA(void *hWnd, const char *szApp,
                                                const char *szOtherStuff, void *hIcon);

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void press(unsigned char vk, unsigned char scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_ABOUT";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_ABOUT", "about", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0,
                             0, GetModuleHandleA(0), 0);

    if (window != 0) {
        ShowWindow(window, SW_SHOW);

        press(VK_RETURN, SCAN_RETURN);
        if (ShellAboutA(window, "Fixture#The first line", "and more", 0) == 1) {
            bits |= APP_GUI_ABOUT_ANSWER;
        }

        press(VK_ESCAPE, SCAN_ESCAPE);
        if (MessageBoxA(window, "Cancel me", "Box", MB_OKCANCEL) == IDCANCEL) {
            bits |= APP_GUI_ABOUT_ESCAPE;
        }

        press(VK_RETURN, SCAN_RETURN);
        if (MessageBoxA(window, "Two\nlines", 0, MB_YESNO) == IDYES) {
            bits |= APP_GUI_ABOUT_ENTER;
        }

        if (GetActiveWindow() == window) {
            bits |= APP_GUI_ABOUT_OWNER;
        }
        if (GetClassInfoA(0, (const char *) DIALOG_ATOM, &window_class) != 0 &&
            window_class.lpfnWndProc != 0) {
            bits |= APP_GUI_ABOUT_DIALOG_CLASS;
        }
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
