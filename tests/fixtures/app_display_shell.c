/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our shell at a change of the screen's mode (ADR-405), started first as the
 * shell runner starts it (ADR-222): at 800 by 600 its taskbar lies along the
 * new bottom edge, as wide, the band widened and the notification area at the
 * bar's right as before; the work area is the screen above the bar, the
 * desktop window the whole screen and its view the work area, as Explorer's
 * were (V1, Q105SWCH), and the clock's tip above the clock, not at the edge of
 * a narrower screen; back at 640 by 480, all as they were. It reports what it
 * found in its exit status (ADR-029).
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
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
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                               unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) long __stdcall ChangeDisplaySettingsA(void *lpDevMode, unsigned long dwFlags);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);

#define WM_QUIT 0x0012U
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SPI_GETWORKAREA 48U
#define SHELL_WAIT_MS 30000UL
#define FOLLOW_WAIT_MS 5000UL
#define POLL_MS 50UL
#define DEVMODE_BYTES 148
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define DISP_CHANGE_SUCCESSFUL 0L

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *tray;
static void *desktop;
/* The band's and the notification area's places against the bar's right, at the start. */
static long band_gap;
static long notify_gap;
static long notify_width;

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

static int shown(const char *class_name)
{
    unsigned long waited;

    for (waited = 0; waited < SHELL_WAIT_MS; waited += POLL_MS) {
        void *window;
        int visible = 0;

        CALL(window = FindWindowA(class_name, 0));
        if (window != 0) {
            CALL(visible = IsWindowVisible(window));
        }
        if (visible) {
            return 1;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

static int rect_is(void *window, long left, long top, long right, long bottom)
{
    RECT rect;
    int got;

    CALL(got = GetWindowRect(window, &rect));

    return got && rect.left == left && rect.top == top && rect.right == right &&
           rect.bottom == bottom;
}

/* The band's gap to the notification area, the area's gap to the bar's right, and its width. */
static void bar_parts(long *gap, long *right_gap, long *width)
{
    RECT bar;
    RECT band;
    RECT notify;

    CALL(GetWindowRect(tray, &bar));
    CALL(GetWindowRect(FindWindowExA(tray, 0, "MSTaskSwWClass", 0), &band));
    CALL(GetWindowRect(FindWindowExA(tray, 0, "TrayNotifyWnd", 0), &notify));
    *gap = notify.left - band.right;
    *right_gap = bar.right - notify.right;
    *width = notify.right - notify.left;
}

/* The mode changed and, the shell having heard of it, its windows where they go there. */
static int follows(unsigned long width, unsigned long height)
{
    static unsigned char mode[DEVMODE_BYTES];
    long answer;
    long bar_top = (long) height - 28;
    unsigned long waited;
    RECT bar;
    RECT work;
    long gap;
    long right_gap;
    long area_width;

    app_fill(mode, 0, sizeof(mode));
    mode[36] = DEVMODE_BYTES;
    put32(mode + 40, DM_PELSWIDTH | DM_PELSHEIGHT);
    put32(mode + 108, width);
    put32(mode + 112, height);
    CALL(answer = ChangeDisplaySettingsA(mode, 0));
    for (waited = 0; waited < FOLLOW_WAIT_MS; waited += POLL_MS) {
        CALL(GetWindowRect(tray, &bar));
        if (bar.top == bar_top && bar.right == (long) width + 2) {
            break;
        }
        CALL(Sleep(POLL_MS));
    }
    /* The work area is set after the bar moves: a moment more for it. */
    CALL(Sleep(200));
    CALL(SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0));
    bar_parts(&gap, &right_gap, &area_width);

    return answer == DISP_CHANGE_SUCCESSFUL &&
           rect_is(tray, -2, bar_top, (long) width + 2, (long) height + 2) && work.left == 0 &&
           work.top == 0 && work.right == (long) width && work.bottom == bar_top &&
           rect_is(desktop, 0, 0, (long) width, (long) height) &&
           rect_is(FindWindowExA(desktop, 0, "SHELLDLL_DefView", 0), 0, 0, (long) width,
                   bar_top) &&
           gap == band_gap && right_gap == notify_gap && area_width == notify_width;
}

/* The pointer rested on the clock at 800 by 600: its tip is above it, and ends before the edge. */
static int clock_tip(void)
{
    void *area;
    void *clock;
    RECT place = {0, 0, 0, 0};
    RECT tip = {0, 0, 0, 0};
    int seen = 0;

    CALL(area = FindWindowExA(tray, 0, "TrayNotifyWnd", 0));
    CALL(clock = FindWindowExA(area, 0, "TrayClockWClass", 0));
    CALL(GetWindowRect(clock, &place));
    CALL(mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                     (unsigned long) (place.left + place.right) / 2 * 65536UL / 800UL + 40UL,
                     (unsigned long) (place.top + place.bottom) / 2 * 65536UL / 600UL + 54UL, 0,
                     0));
    for (unsigned long waited = 0; waited < FOLLOW_WAIT_MS && !seen; waited += POLL_MS) {
        void *window = 0;

        CALL(Sleep(POLL_MS));
        do {
            CALL(window = FindWindowExA(0, window, "tooltips_class32", 0));
            CALL(seen = window != 0 && IsWindowVisible(window) && GetWindowRect(window, &tip));
        } while (window != 0 && !seen);
    }

    return seen && tip.right <= 799 && tip.right > place.left && tip.left < place.right &&
           tip.bottom <= place.top;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    static STARTUPINFOA startup;
    PROCESS_INFORMATION shell;
    unsigned long checks = 0;
    int started;
    unsigned long ended;

    startup.cb = sizeof(startup);
    CALL(started = CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell));
    if (!started) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    CALL(WaitForInputIdle(shell.hProcess, SHELL_WAIT_MS));
    if (shown("Shell_TrayWnd") && shown("Progman")) {
        checks |= APP_DSHELL_STARTED;
        CALL(tray = FindWindowA("Shell_TrayWnd", 0));
        CALL(desktop = FindWindowA("Progman", 0));
        bar_parts(&band_gap, &notify_gap, &notify_width);
        if (follows(800, 600)) {
            checks |= APP_DSHELL_UP;
        }
        if (clock_tip()) {
            checks |= APP_DSHELL_TIP;
        }
        if (follows(640, 480)) {
            checks |= APP_DSHELL_BACK;
        }
    }

    CALL(PostMessageA(FindWindowA("Shell_TrayWnd", 0), WM_QUIT, 0, 0));
    CALL(ended = WaitForSingleObject(shell.hProcess, SHELL_WAIT_MS));
    if (ended == 0) {
        checks |= APP_DSHELL_ENDED;
    } else {
        CALL(TerminateProcess(shell.hProcess, 0));
        CALL(WaitForSingleObject(shell.hProcess, SHELL_WAIT_MS));
    }
    CALL(CloseHandle(shell.hThread));
    CALL(CloseHandle(shell.hProcess));
    if (stack_balanced) {
        checks |= APP_DSHELL_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
