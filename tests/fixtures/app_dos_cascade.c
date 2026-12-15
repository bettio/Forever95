/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Where a DOS program's window is put, as Windows 95 puts it (D2, W3). On
 * the work area Windows 95's taskbar leaves, 640 by 452, this program starts
 * C:\DOS\HELLO.COM seven times, each window closed before the next start.
 * Each takes the next place of the window system's cascade, 22 further
 * right and down, and the sixth starts again at 0,0: five places, as on
 * Windows 95 there. Each is 492 by 259, the window of 6 x 8 cells Auto
 * takes under a taskbar.
 *
 * The window system starts its cascade again when one window or none is
 * left, as at a boot's first window, and Windows 95 always has its shell's
 * windows: this program keeps two windows of its own, as a shell would. It
 * reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance,
                                                      void *lpParam);

#define SPI_SETWORKAREA 47U
#define WS_POPUP 0x80000000UL
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define WAIT_OBJECT_0 0UL

/* The work area Windows 95's taskbar leaves of a screen of 640 by 480. */
#define WORK_WIDTH 640
#define WORK_HEIGHT 452

/* The cascade there: five places, 22 apart (D2). */
#define STARTS 7
#define PLACES 5
#define PLACE_STEP 22

/* The window of 80 by 25 cells of 6 by 8, with its toolbar (D2). */
#define WINDOW_WIDTH 492
#define WINDOW_HEIGHT 259

#define FINISHED_TITLE "Finished - HELLO"
/* How long HELLO may take to finish, or its window to go: 10 s, in steps of 50 ms. */
#define TRIES 200UL
#define STEP 50UL
#define END_WAIT 10000UL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static char hello_com[] = "C:\\DOS\\HELLO.COM";

/* The finished window, once HELLO has ended in it. */
static void *finished_window(void)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", FINISHED_TITLE));
        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

static int gone(void *window)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        if (!IsWindow(window)) {
            return 1;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

/*
 * HELLO started, its finished window read into @p rect and closed, and the
 * program ended with it: whether all of that happened.
 */
static int start_reads(RECT *rect)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    void *window;
    int right;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(right = CreateProcessA(0, hello_com, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!right) {
        return 0;
    }
    window = finished_window();
    CALL(right = window != 0 && GetWindowRect(window, rect));
    CALL(right = right && PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0));
    right = right && gone(window) &&
            WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0;
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return right;
}

void mainCRTStartup(void)
{
    RECT work = {0, 0, WORK_WIDTH, WORK_HEIGHT};
    unsigned long checks = 0;
    int started = 1;
    int placed = 1;
    int sized = 1;
    void *first;
    void *second;
    int start;
    int ok;

    CALL(FreeConsole());
    CALL(ok = SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0));
    CALL(first = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 8, 8, 0, 0, 0, 0));
    CALL(second = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 8, 8, 0, 0, 0, 0));
    if (ok && first != 0 && second != 0) {
        for (start = 0; start < STARTS; start++) {
            long place = (long) (start % PLACES) * PLACE_STEP;
            RECT rect = {0, 0, 0, 0};

            if (!start_reads(&rect)) {
                started = 0;
                break;
            }
            if (rect.left != place || rect.top != place) {
                placed = 0;
            }
            if (rect.right - rect.left != WINDOW_WIDTH || rect.bottom - rect.top != WINDOW_HEIGHT) {
                sized = 0;
            }
        }
        if (started) {
            checks |= APP_DOS_CASCADE_STARTED;
            if (placed) {
                checks |= APP_DOS_CASCADE_PLACED;
            }
            if (sized) {
                checks |= APP_DOS_CASCADE_SIZED;
            }
        }
    }
    if (stack_balanced) {
        checks |= APP_DOS_CASCADE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
