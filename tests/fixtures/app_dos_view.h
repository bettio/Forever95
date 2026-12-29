/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * What the programs that look at a DOS program's picture (ADR-360, ADR-361)
 * share: the API, and the waits for what is to be seen, each with an end.
 */
#ifndef APP_DOS_VIEW_H
#define APP_DOS_VIEW_H

#include "app_support.h"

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

__declspec(dllimport) int __stdcall FreeConsole(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) int __stdcall GetCursorPos(long lpPoint[2]);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) long __stdcall ChangeDisplaySettingsA(void *lpDevMode, unsigned long dwFlags);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, long dx, long dy,
                                                 unsigned long cButtons, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WAIT_OBJECT_0 0UL
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define SW_RESTORE 9
#define PM_REMOVE 1U
#define KEYEVENTF_KEYUP 2UL
#define MOUSEEVENTF_MOVE 1UL
#define MOUSEEVENTF_LEFTDOWN 2UL
#define MOUSEEVENTF_LEFTUP 4UL
#define VK_SHIFT 0x10
#define VK_ESCAPE 0x1B

/* DEVMODEA as Windows 95 lays it out: its size, and where the display's fields are. */
#define DEVMODE_BYTES 148
#define DEVMODE_SIZE_AT 36
#define DEVMODE_FIELDS_AT 40
#define DEVMODE_WIDTH_AT 108
#define DEVMODE_HEIGHT_AT 112
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define DISP_CHANGE_SUCCESSFUL 0L

/* Colours as GetPixel has them, 00BBGGRR. */
#define BLACK 0x00000000UL
#define WHITE 0x00FFFFFFUL
#define DESKTOP 0x00808000UL

/* A suite takes the picture once it is whole: nothing changes for so long. */
#define HELD 500UL
/* How long each step may take, unless the program has said, and how often it is looked at. */
#define STEP 10UL
#ifndef TRIES
#define TRIES 1000UL
#endif
#define END_WAIT 20000UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* A wait, in which this program's own window, when it has one, answers. */
static inline void rest(void)
{
    MSG message;
    int got;

    do {
        CALL(got = PeekMessageA(&message, 0, 0, 0, PM_REMOVE));
        if (got) {
            CALL(DispatchMessageA(&message));
        }
    } while (got);
    CALL(Sleep(STEP));
}

/* Whether the pixel at @p x, @p y of the screen gets to be @p colour. */
static inline int turns(int x, int y, unsigned long colour)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        unsigned long now;
        void *dc;

        CALL(dc = GetDC(0));
        CALL(now = GetPixel(dc, x, y));
        CALL(ReleaseDC(0, dc));
        if (now == colour) {
            return 1;
        }
        rest();
    }

    return 0;
}

/* Whether the screen gets to be @p width by @p height. */
static inline int screen_is(int width, int height)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        int across;
        int down;

        CALL(across = GetSystemMetrics(SM_CXSCREEN));
        CALL(down = GetSystemMetrics(SM_CYSCREEN));
        if (across == width && down == height) {
            return 1;
        }
        rest();
    }

    return 0;
}

/* Whether a window of @p class_name gets to be seen or, with @p seen 0, no longer to be. */
static inline int window_is(const char *class_name, int seen)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window;
        int visible = 0;

        CALL(window = FindWindowA(class_name, 0));
        if (window != 0) {
            CALL(visible = IsWindowVisible(window));
        }
        if ((visible != 0) == seen) {
            return 1;
        }
        rest();
    }

    return 0;
}

static inline void key(unsigned char code, unsigned char scan)
{
    CALL(keybd_event(code, scan, 0, 0));
    CALL(keybd_event(code, scan, KEYEVENTF_KEYUP, 0));
}

static inline int set_screen(int width, int height)
{
    static unsigned long mode[DEVMODE_BYTES / 4];
    long changed;

    mode[DEVMODE_SIZE_AT / 4] = DEVMODE_BYTES;
    mode[DEVMODE_FIELDS_AT / 4] = DM_PELSWIDTH | DM_PELSHEIGHT;
    mode[DEVMODE_WIDTH_AT / 4] = (unsigned long) width;
    mode[DEVMODE_HEIGHT_AT / 4] = (unsigned long) height;
    CALL(changed = ChangeDisplaySettingsA(mode, 0));

    return changed == DISP_CHANGE_SUCCESSFUL;
}

/* A program started by its command line; 0 when it was not. */
static inline int start_program(char *line, PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;
    int started;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(started = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, process));
    if (started) {
        CALL(CloseHandle(process->hThread));
    }

    return started;
}

#endif
