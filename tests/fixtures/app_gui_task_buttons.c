/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The taskbar's buttons of a program made for Windows 3.10, as one of Visual
 * Basic's is: its main window has no size and owns the form, and the button is
 * the form's. The windows are there before SHELL.EXE starts, and then come and
 * change under it. How many buttons there are, and which is pushed, is asked
 * of the taskbar's own tab control. Each line says what is looked at, and 1
 * where it is so, and Windows 95's taskbar says the same.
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
    unsigned long cb;
    void *words[8];
    unsigned long numbers[5];
    void *more[4];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hWndParent, void *hWndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);

#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_SYSMENU 0x00080000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define GWL_STYLE (-16)
#define SW_SHOW 5
#define PM_REMOVE 1U
#define TCM_GETITEMCOUNT 0x1304U
#define TCM_GETCURSEL 0x130BU
#define PATIENCE 8000UL
/* Long enough for a notice to have come where none should. */
#define A_WHILE 200UL
#define POLL_MS 20UL
#define NONE (-1L)

static void *tabs;

static void put(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

static void say(const char *what, int so)
{
    put(what);
    put(so ? " 1\r\n" : " 0\r\n");
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void go_on(unsigned long ms)
{
    unsigned long begun = GetTickCount();

    do {
        MSG message;

        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(POLL_MS);
    } while (GetTickCount() - begun < ms);
}

/* So many buttons, and that one pushed, counted from the left, and it stays so. */
static int buttons(long count, long pushed)
{
    unsigned long begun = GetTickCount();
    int so;

    do {
        go_on(A_WHILE);
        so = SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0) == count &&
             SendMessageA(tabs, TCM_GETCURSEL, 0, 0) == pushed;
    } while (!so && GetTickCount() - begun < PATIENCE);

    return so;
}

static void *shown(const char *title, unsigned long style, void *owner, int width, int height)
{
    void *hwnd = CreateWindowExA(0, "TaskButtons", title, style, 60, 60, width, height, owner, 0,
                                 GetModuleHandleA(0), 0);

    ShowWindow(hwnd, SW_SHOW);

    return hwnd;
}

static void *find_tabs(void)
{
    void *tray = FindWindowA("Shell_TrayWnd", 0);
    void *band = tray != 0 ? FindWindowExA(tray, 0, "MSTaskSwWClass", 0) : 0;

    return band != 0 ? FindWindowExA(band, 0, "SysTabControl32", 0) : 0;
}

/* Our own shell, unless a taskbar is there already, as on Windows 95. */
static void *start_shell(void)
{
    static char command[] = "SHELL.EXE";
    STARTUPINFOA startup;
    PROCESS_INFORMATION shell = {0};
    unsigned long begun = GetTickCount();

    tabs = find_tabs();
    if (tabs != 0) {
        return 0;
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        CloseHandle(shell.hThread);
        while ((tabs = find_tabs()) == 0 && GetTickCount() - begun < PATIENCE) {
            go_on(POLL_MS);
        }
    }

    return shell.hProcess;
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    void *shell;
    void *main_window;
    void *form;
    void *second;
    void *bare;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "TaskButtons";
    (void) RegisterClassA(&wc);

    main_window = shown("main", WS_POPUP | WS_SYSMENU, 0, 0, 0);
    form = shown("form", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, main_window, 200,
                 120);
    bare = shown("bare", WS_POPUP | WS_CAPTION, 0, 120, 80);
    SetForegroundWindow(form);
    shell = start_shell();
    say("a taskbar", tabs != 0);
    /* The taskbar listens from a moment after it is there, and hears of a change alone. */
    go_on(4 * A_WHILE);
    SetForegroundWindow(bare);
    go_on(A_WHILE);
    SetForegroundWindow(form);
    say("of a program that was there, one button, its form's, pushed", buttons(1, 0));
    DestroyWindow(form);
    say("none once that is gone", buttons(0, NONE));
    form = shown("form", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, main_window, 200,
                 120);
    say("one for a form that comes", buttons(1, 0));
    second = shown("second", WS_POPUP | WS_CAPTION | WS_SYSMENU, main_window, 160, 100);
    say("and one for each", buttons(2, 1));
    DestroyWindow(second);
    say("the first stays, not pushed: the main window is active", buttons(1, NONE));
    SetForegroundWindow(form);
    SetForegroundWindow(bare);
    say("none for a caption alone, and the form's stays pushed", buttons(1, 0));
    SetWindowLongA(bare, GWL_STYLE, GetWindowLongA(bare, GWL_STYLE) | (long) WS_SYSMENU);
    say("nor with a system menu given to it", buttons(1, 0));
    SetForegroundWindow(form);
    SetForegroundWindow(bare);
    say("until it is active again, and then it is not pushed", buttons(2, NONE));
    DestroyWindow(bare);
    DestroyWindow(main_window);
    say("all gone", buttons(0, NONE));
    if (shell != 0) {
        TerminateProcess(shell, 0);
        WaitForSingleObject(shell, PATIENCE);
        CloseHandle(shell);
    }
    ExitProcess(0);
}
