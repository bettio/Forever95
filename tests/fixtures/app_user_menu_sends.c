/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A message another thread sends a window is answered while the window's
 * thread is inside a modal loop, a popup menu's and the keyboard move's, as
 * Windows 95 answers it (run 9's answers, part C): the sender does not wait
 * for the loop to end. A second thread sends with a time limit, then ends
 * the loop with Escape. It reports what it found in its exit status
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance,
                                                     void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                        unsigned int wParam, long lParam,
                                                        unsigned int fuFlags,
                                                        unsigned int uTimeout,
                                                        unsigned long *lpdwResult);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                               unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                  int nReserved, void *hWnd,
                                                  const void *prcRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define MF_STRING 0x0000
#define TPM_RETURNCMD 0x0100
#define WM_SYSCOMMAND 0x0112
#define WM_ENTERIDLE 0x0121
#define WM_ENTERSIZEMOVE 0x0231
#define WM_USER 0x0400
#define SC_MOVE 0xF010
#define SMTO_NORMAL 0x0000
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002
#define ASKED (WM_USER + 1)
#define ANSWER 0x4321

static void *window_m;
static volatile int in_loop;
static volatile int loop_entered;
static volatile int answered_inside;
static volatile int sent_ok;

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == ASKED) {
        answered_inside = in_loop;
        return ANSWER;
    }
    if (message == WM_ENTERIDLE || message == WM_ENTERSIZEMOVE) {
        loop_entered = 1;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Once the loop runs: a send with a limit, then Escape, which ends the loop either way. */
static unsigned long __stdcall sender(void *unused)
{
    unsigned long result = 0;
    int waited;

    (void) unused;
    for (waited = 0; waited < 300 && !loop_entered; waited++) {
        Sleep(10);
    }
    sent_ok = SendMessageTimeoutA(window_m, ASKED, 0, 0, SMTO_NORMAL, 2000, &result) != 0 &&
              result == ANSWER;
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
    keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
    return 0;
}

static int in_a_loop(int menu)
{
    unsigned long id;
    void *thread;
    void *popup = 0;

    loop_entered = 0;
    answered_inside = 0;
    sent_ok = 0;
    thread = CreateThread(0, 0, sender, 0, 0, &id);
    in_loop = 1;
    if (menu) {
        popup = CreatePopupMenu();
        AppendMenuA(popup, MF_STRING, 101, "One");
        TrackPopupMenu(popup, TPM_RETURNCMD, 100, 100, 0, window_m, 0);
    } else {
        SendMessageA(window_m, WM_SYSCOMMAND, SC_MOVE, 0);
    }
    in_loop = 0;
    if (thread != 0) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    if (popup != 0) {
        DestroyMenu(popup);
    }

    return sent_ok && answered_inside;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) m_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MENU_SENDS";
    RegisterClassA(&window_class);
    window_m = CreateWindowExA(0, "F95_MENU_SENDS", "m", WS_OVERLAPPEDWINDOW, 20, 20, 300, 200, 0,
                               0, GetModuleHandleA(0), 0);
    ShowWindow(window_m, SW_SHOW);

    if (in_a_loop(1)) {
        checks |= APP_USER_MENU_SENDS_MENU;
    }
    if (in_a_loop(0)) {
        checks |= APP_USER_MENU_SENDS_MOVE;
    }

    DestroyWindow(window_m);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
