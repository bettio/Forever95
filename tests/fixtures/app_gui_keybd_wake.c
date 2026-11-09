/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The typed-while-waiting program: a second thread shows a window and pumps
 * its messages, while the first types a key with keybd_event and then waits
 * for an event, pumping nothing, as Q57CON waits for its reader thread. The
 * key must reach the window during the wait. It reports in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes, unsigned long dwStackSize,
                                                  void *lpStartAddress, void *lpParameter,
                                                  unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOWNORMAL 1
#define WM_DESTROY 0x0002U
#define WM_CLOSE 0x0010U
#define WM_KEYDOWN 0x0100U
#define KEYEVENTF_KEYUP 0x0002UL
#define WAIT_OBJECT_0 0UL

/* Two seconds for the key, and for the window to be up. */
#define WAIT_MS 2000UL
/* Long enough for the window's thread to be left waiting for its messages. */
#define IDLE_MS 200UL

void mainCRTStartup(void);

static void *ready;
static void *seen;
static void *window;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long __stdcall pump(void *parameter)
{
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "KeybdWake"};
    MSG message;

    (void) parameter;
    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);
    window = CreateWindowExA(0, "KeybdWake", "KEYBD WAKE", WS_OVERLAPPEDWINDOW, 20, 20, 200, 100,
                             0, 0, class_info.hInstance, 0);
    ShowWindow(window, SW_SHOWNORMAL);
    SetEvent(ready);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_KEYDOWN && message.wParam == 'A') {
            SetEvent(seen);
        }
        DispatchMessageA(&message);
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long id;
    void *thread;

    ready = CreateEventA(0, 1, 0, 0);
    seen = CreateEventA(0, 1, 0, 0);
    thread = CreateThread(0, 0, (void *) pump, 0, 0, &id);
    if (thread != 0 && WaitForSingleObject(ready, WAIT_MS) == WAIT_OBJECT_0) {
        Sleep(IDLE_MS);
        keybd_event('A', 0x1E, 0, 0);
        keybd_event('A', 0x1E, KEYEVENTF_KEYUP, 0);
        if (WaitForSingleObject(seen, WAIT_MS) == WAIT_OBJECT_0) {
            checks |= APP_KEYBD_WAKE_REACHED;
        }
        PostMessageA(window, WM_CLOSE, 0, 0);
        if (WaitForSingleObject(thread, WAIT_MS) == WAIT_OBJECT_0) {
            checks |= APP_KEYBD_WAKE_ENDED;
        }
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
