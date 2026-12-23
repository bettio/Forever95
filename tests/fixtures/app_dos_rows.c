/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DOS program's window as the program changes its text's size (ADR-343).
 * On the work area Windows 95's taskbar leaves, 640 by 452, D2MODE runs in a
 * window of its own, put at 66,66 as Windows 95 had put it (D2): 80 columns,
 * 40, then 50 rows, 28, 50 again and 25, each two seconds long. The window
 * is held to the place and the size Windows 95 gave it at each, moved up
 * for 50 rows and left there; and at 50 rows each row's number has to be
 * drawn in its own row. It reports in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define SPI_SETWORKAREA 47U
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define WAIT_OBJECT_0 0UL

/* The work area Windows 95's taskbar leaves of a screen of 640 by 480. */
#define WORK_WIDTH 640
#define WORK_HEIGHT 452

/* Where Windows 95 had put the window. */
#define PLACE 66

/* A step may take its two seconds and the next one's start: 10 s, in steps of 50 ms. */
#define TRIES 200UL
#define STEP 50UL
/* The rows drawn once the window has their size. */
#define DRAWN_AFTER 300UL
#define END_WAIT 10000UL

/* The text of 6 by 8 cells in the client: under the toolbar, inside its edge. */
#define TEXT_LEFT 2
#define TEXT_TOP 30
#define CELL_WIDTH 6
#define CELL_HEIGHT 8
#define COLUMNS 80
#define NUMBER_COLUMNS 2
#define MOST_ROWS 50

/* The windows D2 read, as left, top, width and height. */
typedef struct
{
    long left;
    long top;
    long width;
    long height;
} Place;

static const Place places[] = {
    {PLACE, PLACE, 492, 259}, {PLACE, PLACE, 252, 259}, {PLACE, -1, 492, 459},
    {PLACE, -1, 492, 283},    {PLACE, -1, 492, 459},    {PLACE, -1, 492, 259},
};

#define PLACES (sizeof(places) / sizeof(places[0]))
/* The first of them with 50 rows. */
#define ROWS_50 2

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static char command[] = "C:\\DOS\\D2MODE.EXE HOLD";

static void *shown_window(void)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window;

        CALL(window = FindWindowA("tty", 0));
        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

/* Whether the window gets to @p place before the next step's time is over. */
static int reaches(void *window, const Place *place)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        RECT rect;
        int right;

        CALL(right = GetWindowRect(window, &rect));
        if (right && rect.left == place->left && rect.top == place->top &&
            rect.right - rect.left == place->width && rect.bottom - rect.top == place->height) {
            return 1;
        }
        CALL(Sleep(STEP));
    }

    return 0;
}

/* Whether each of the 50 rows has something drawn where its number ends it. */
static int rows_drawn(void *window)
{
    int drawn = 1;
    void *dc;

    CALL(Sleep(DRAWN_AFTER));
    CALL(dc = GetDC(window));
    for (int row = 0; row < MOST_ROWS && drawn; row++) {
        int inked = 0;

        for (int y = 0; y < CELL_HEIGHT && !inked; y++) {
            for (int x = 0; x < NUMBER_COLUMNS * CELL_WIDTH && !inked; x++) {
                inked = GetPixel(dc, TEXT_LEFT + (COLUMNS - NUMBER_COLUMNS) * CELL_WIDTH + x,
                                 TEXT_TOP + row * CELL_HEIGHT + y) != 0;
            }
        }
        drawn = inked;
    }
    CALL(ReleaseDC(window, dc));

    return drawn;
}

void mainCRTStartup(void)
{
    RECT work = {0, 0, WORK_WIDTH, WORK_HEIGHT};
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    void *window = 0;
    int sized = 1;
    int started;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(FreeConsole());
    CALL(ok = SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0));
    CALL(ok = ok && CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &process));
    started = ok;
    if (started) {
        window = shown_window();
    }
    if (window != 0) {
        checks |= APP_DOS_ROWS_STARTED;
        CALL(SetWindowPos(window, 0, PLACE, PLACE, 0, 0,
                          SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
        for (unsigned int at = 0; at < PLACES && sized; at++) {
            sized = reaches(window, &places[at]);
            if (sized && at == ROWS_50 && rows_drawn(window)) {
                checks |= APP_DOS_ROWS_DRAWN;
            }
        }
        if (sized) {
            checks |= APP_DOS_ROWS_SIZED;
        }
        /* Its last step over, the program ends and leaves its window, "Finished", to be closed. */
        for (unsigned long tries = 0; tries < TRIES && FindWindowA("tty", "Finished - D2MODE") == 0;
             tries++) {
            CALL(Sleep(STEP));
        }
        CALL(ok = PostMessageA(window, WM_SYSCOMMAND, SC_CLOSE, 0));
        if (ok && WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0) {
            checks |= APP_DOS_ROWS_ENDED;
        }
    }
    if (started) {
        CALL(CloseHandle(process.hThread));
        CALL(CloseHandle(process.hProcess));
    }
    if (stack_balanced) {
        checks |= APP_DOS_ROWS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
