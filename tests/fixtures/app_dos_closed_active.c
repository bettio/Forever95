/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The foreground after a DOS program's finished window is closed (D2, W11;
 * ADR-322). This program has a window of its own, the foreground when it
 * starts C:\APPS\A1\TITLED.EXE. The DOS program's window takes the
 * foreground and stays "Finished - A Known Program". The message a
 * console's viewer is told its console's end with closes nothing when this
 * program posts it: the console has not ended. Closed at its close box, the
 * window goes, and this program's window is the foreground and the active
 * window again, as Notepad was on Windows 95 after Alt+F4 on a finished
 * box; the next key typed is its own, as the next keys were another DOS
 * box's there. It reports in its exit status (ADR-029).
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

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall FreeConsole(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd,
                                                 unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define WM_KEYDOWN 0x0100U
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define PM_REMOVE 0x0001U
#define COLOR_WINDOW 5
#define KEYEVENTF_KEYUP 0x0002UL
#define STILL_ACTIVE 259UL
#define WAIT_OBJECT_0 0UL
/* A window or a change is looked for every 20 ms, for 20 s at most. */
#define TRIES 1000UL
#define STEP 20UL
#define END_WAIT 20000UL
/* How long something that must stay is watched. */
#define STAYS 600UL
/* The key typed at the end, and its scan code. */
#define KEY_TYPED 'A'
#define KEY_SCAN 0x1E

#define FINISHED "Finished - A Known Program"
/* The registered message a console's viewer is told its console's end with. */
#define VIEW_ENDED "Forever95ConsoleEnded"

void mainCRTStartup(void);

static volatile unsigned long keys_heard;

static long __stdcall own_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    if (message == WM_KEYDOWN && wparam == KEY_TYPED) {
        keys_heard++;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Everything posted or left for this thread so far, handled. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void rest(unsigned long milliseconds)
{
    for (unsigned long waited = 0; waited < milliseconds; waited += STEP) {
        pump();
        Sleep(STEP);
    }
    pump();
}

/* The DOS program's window once it is shown as finished, or 0. */
static void *finished(void)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window = FindWindowA("tty", FINISHED);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        rest(STEP);
    }

    return 0;
}

static int gone(void *window)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (!IsWindow(window)) {
            return 1;
        }
        rest(STEP);
    }

    return 0;
}

/* Whether @p own becomes the foreground and this thread's active window. */
static int front_again(void *own)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (GetForegroundWindow() == own && GetActiveWindow() == own) {
            return 1;
        }
        rest(STEP);
    }

    return 0;
}

void mainCRTStartup(void)
{
    static char line[] = "C:\\APPS\\A1\\TITLED.EXE";
    WNDCLASSA window_class;
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    unsigned long code = 0;
    void *window;
    void *own;
    int first;

    FreeConsole();
    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = own_procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_CLOSED_ACTIVE";
    RegisterClassA(&window_class);
    own = CreateWindowExA(0, "F95_CLOSED_ACTIVE", "own", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 320, 300,
                          240, 120, 0, 0, GetModuleHandleA(0), 0);
    pump();
    first = own != 0 && GetForegroundWindow() == own;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    window = finished();
    if (first && window != 0 && GetForegroundWindow() == window) {
        checks |= APP_DOS_CLOSED_FRONT;
    }
    if (window != 0) {
        unsigned int told = RegisterWindowMessageA(VIEW_ENDED);

        if (told != 0 && PostMessageA(window, told, 0, 0)) {
            rest(STAYS);
            if (FindWindowA("tty", FINISHED) == window && IsWindowVisible(window) &&
                GetExitCodeProcess(process.hProcess, &code) && code == STILL_ACTIVE) {
                checks |= APP_DOS_CLOSED_SPOOF;
            }
        }
        if (PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0) &&
            WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code) && code == 0 && gone(window)) {
            checks |= APP_DOS_CLOSED_GONE;
        }
        if (front_again(own)) {
            checks |= APP_DOS_CLOSED_ACTIVE;
        }
        keybd_event(KEY_TYPED, KEY_SCAN, 0, 0);
        keybd_event(KEY_TYPED, KEY_SCAN, KEYEVENTF_KEYUP, 0);
        for (unsigned long tries = 0; tries < TRIES / 10 && keys_heard == 0; tries++) {
            rest(STEP);
        }
        if (keys_heard == 1) {
            checks |= APP_DOS_CLOSED_KEYS;
        }
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
