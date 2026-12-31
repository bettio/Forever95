/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a shell hears of a 16-bit program's windows, and what Windows it was
 * made for: it goes by the program's own header, not by its host's (ADR-829).
 * W16TASKW.EXE has a main window of no size and a form owned by it, as
 * programs of Visual Basic have, and is closed by its form. Windows 95 prints
 * the same lines.
 */

#include "app_support.h"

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
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned int __stdcall WinExec(const char *lpCmdLine, unsigned int uCmdShow);
__declspec(dllimport) unsigned long __stdcall GetProcessVersion(unsigned long dwProcessId);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) unsigned long __stdcall
GetWindowThreadProcessId(void *hWnd, unsigned long *lpdwProcessId);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                         unsigned int uiParam, void *pvParam,
                                                         unsigned int fWinIni);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);

#define WM_CLOSE 0x0010U
#define WS_POPUP 0x80000000UL
#define PM_REMOVE 1U
#define SW_SHOWNORMAL 1U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 0x0008
#define HSHELL_WINDOWCREATED 1U
#define HSHELL_WINDOWDESTROYED 2U
#define HSHELL_WINDOWACTIVATED 4U
#define LISTENS 1UL
#define FORGETS 0UL
#define PATIENCE 10000UL
#define POLL_MS 20UL

static unsigned int shell_message;
static void *form;
static int gone;

static void put(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

static void tell(const char *what, void *hwnd)
{
    char title[40];

    put(what);
    if (hwnd == 0) {
        put("nobody\r\n");
        return;
    }
    title[0] = '\0';
    GetWindowTextA(hwnd, title, sizeof(title));
    put(title);
    put("\r\n");
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == shell_message && message != 0) {
        if (wparam == HSHELL_WINDOWCREATED) {
            tell("there is ", (void *) lparam);
            form = (void *) lparam;
        } else if (wparam == HSHELL_WINDOWACTIVATED && !gone) {
            tell("active is ", (void *) lparam);
        } else if (wparam == HSHELL_WINDOWDESTROYED) {
            put("it is gone\r\n");
            gone = (void *) lparam == form;
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void go_on(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    Sleep(POLL_MS);
}

void mainCRTStartup(void)
{
    MINIMIZEDMETRICS metrics = {sizeof(metrics), 154, 0, 0, ARW_HIDE};
    WNDCLASSA wc = {0};
    unsigned long begun;
    unsigned long process = 0;
    void *listener;
    int turn;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "TaskWindow";
    (void) RegisterClassA(&wc);
    (void) SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    listener = CreateWindowExA(0, "TaskWindow", "", WS_POPUP, 0, 0, 10, 10, 0, 0,
                               GetModuleHandleA(0), 0);
    go_on();
    shell_message = RegisterWindowMessageA("SHELLHOOK");
    (void) RegisterShellHook(listener, LISTENS);
    if (WinExec("W16TASKW.EXE", SW_SHOWNORMAL) < 32U) {
        put("it does not start\r\n");
    }
    begun = GetTickCount();
    while (form == 0 && GetTickCount() - begun < PATIENCE) {
        go_on();
    }
    for (turn = 0; turn < 10; turn++) {
        go_on();
    }
    if (FindWindowA("W16TaskWin", "main") != 0) {
        put("its main window is there too\r\n");
    }
    GetWindowThreadProcessId(form, &process);
    put(GetProcessVersion(process) == 0x0003000AUL ? "made for Windows 3.10\r\n"
                                                   : "made for another\r\n");
    PostMessageA(form, WM_CLOSE, 0, 0);
    begun = GetTickCount();
    while (!gone && GetTickCount() - begun < PATIENCE) {
        go_on();
    }
    while (FindWindowA("W16TaskWin", 0) != 0 && GetTickCount() - begun < PATIENCE) {
        go_on();
    }
    (void) RegisterShellHook(listener, FORGETS);
    DestroyWindow(listener);
    ExitProcess(0);
}
