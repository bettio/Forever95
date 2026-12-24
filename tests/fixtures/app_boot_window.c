/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this file is a Windows test fixture, not kernel code. It
 * keeps the Windows spelling of the API it calls and declares it itself, so
 * that what a program sees is written down here.
 */

/*
 * The shell of a boot that shows init's window in place of its messages
 * (ADR-800), started while that window is still up. Its command line's last
 * letter says what it does:
 *
 *   s  finds the window in the middle of the screen, in front, with its ribbon
 *      and no console beside it, and says BOOTWIN: shown; then it waits for
 *      input as a shell does, says BOOTWIN: gone once the window is, and waits
 *      for a key, which has to reach it
 *   p  finds the window as s does, and then stands still, for its picture
 *   b  is busy for longer than init waits: the window says that the step takes
 *      a while and stays, until this shows a window of its own
 *   h  is busy as b is, shows no window at all, and ends the session
 *   e  ends at once with code 3, as a shell that fails
 *   t  finds that the boot's steps have had their time before this started, and
 *      the window as s does, and ends the session
 *   m  finds that a boot without the window has not waited for them, and ends the
 *      session
 *   d  finds the window as s does, and ends the session
 *   r  ends the session to restart
 *
 * With s, b, h, d, t and m the session ends to shut down when all was as it should
 * be, and otherwise this ends with one bit for each thing that was not. It is a
 * windowed program, so that it has no console and init waits for it.
 *
 * Built with AS_MMTASK it stands in for MMTASK.EXE, which init starts at a
 * session's end and waits for: it finds the window there again, and says so.
 */

#define FAIL_NOT_SHOWN 1
#define FAIL_NOT_CENTRED 2
#define FAIL_NOT_IN_FRONT 4
#define FAIL_CONSOLE 8
#define FAIL_NOT_GONE 16
#define FAIL_NO_KEY 32
#define FAIL_NOT_SLOW 64
#define FAIL_GONE_EARLY 128
#define FAIL_NO_RIBBON 256
#define FAIL_TOO_SOON 512
#define FAIL_TOO_LATE 1024
#define ENDED_CODE 3

#define BOOT_CLASS "Forever95Boot"
#define CONSOLE_CLASS "tty"
#define OWN_CLASS "BootWindowShell"

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SW_SHOW 5
#define WM_KEYDOWN 0x0100
#define WM_TIMER 0x0113
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define EWX_SHUTDOWN 1
#define EWX_REBOOT 2

/* What the three steps before the shell's have together; the boot's own time is less. */
#define STEPS_MS 750
#define TRY_MS 100
/* Long enough for the window to have painted its last step, and for a picture of it. */
#define PAINTED_MS 500
#define PICTURE_MS 5000
#define TRIES 100
/* Init waits 30 seconds for a shell to be idle, and the window 8 before it says so. */
#define SLOW_MS 9000
#define BUSY_MS 32000
/* Where the window says that a step takes a while: a line of its client area. */
#define SLOW_LEFT 16
#define SLOW_RIGHT 200
#define SLOW_ROW 152
/* A line through the middle of the ribbon, and how much of it has a colour at least. */
#define RIBBON_LEFT 18
#define RIBBON_RIGHT 162
#define RIBBON_ROW 48
#define RIBBON_COLOURED 30

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;
typedef struct
{
    long x;
    long y;
} POINT;
typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;
typedef struct
{
    unsigned int style;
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

#define IMPORT __declspec(dllimport)
IMPORT void __stdcall ExitProcess(unsigned int code);
IMPORT char *__stdcall GetCommandLineA(void);
IMPORT void *__stdcall GetModuleHandleA(const char *name);
IMPORT void *__stdcall GetStdHandle(unsigned long which);
IMPORT unsigned long __stdcall GetTickCount(void);
IMPORT void __stdcall Sleep(unsigned long milliseconds);
IMPORT int __stdcall WriteFile(void *file, const void *bytes, unsigned long size,
                               unsigned long *written, void *overlapped);
IMPORT void *__stdcall CreateWindowExA(unsigned long ex, const char *class_name, const char *name,
                                       unsigned long style, int x, int y, int cx, int cy,
                                       void *parent, void *menu, void *instance, void *param);
IMPORT long __stdcall DefWindowProcA(void *window, unsigned int message, unsigned int wparam,
                                     long lparam);
IMPORT long __stdcall DispatchMessageA(const MSG *message);
IMPORT int __stdcall ExitWindowsEx(unsigned int flags, unsigned long reserved);
IMPORT void *__stdcall FindWindowA(const char *class_name, const char *name);
IMPORT void *__stdcall GetDC(void *window);
IMPORT void *__stdcall GetForegroundWindow(void);
IMPORT int __stdcall GetMessageA(MSG *message, void *window, unsigned int first, unsigned int last);
IMPORT int __stdcall GetSystemMetrics(int index);
IMPORT int __stdcall GetWindowRect(void *window, RECT *rect);
IMPORT int __stdcall InvalidateRect(void *window, const RECT *rect, int erase);
IMPORT int __stdcall IsWindowVisible(void *window);
IMPORT unsigned short __stdcall RegisterClassA(const WNDCLASSA *window_class);
IMPORT int __stdcall ReleaseDC(void *window, void *dc);
IMPORT unsigned int __stdcall SetTimer(void *window, unsigned int id, unsigned int elapse,
                                       void *procedure);
IMPORT unsigned long __stdcall GetPixel(void *dc, int x, int y);

static unsigned int failures;
static int tries;
static int gone;
static int wants_key;

static void say(const char *line, unsigned long length)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, length, &written, 0);
}
#define SAY(line) say(line "\r\n", sizeof(line) + 1)

static int visible(const char *class_name)
{
    void *window = FindWindowA(class_name, 0);

    return window != 0 && IsWindowVisible(window);
}

static int about(long a, long b)
{
    return a - b <= 1 && b - a <= 1;
}

/* Painted once more with what the window still has to paint with. */
static int paints_ribbon(void *window)
{
    void *dc;
    int coloured = 0;

    InvalidateRect(window, 0, 0);
    Sleep(PAINTED_MS);
    dc = GetDC(window);
    for (int x = RIBBON_LEFT; x < RIBBON_RIGHT; x++) {
        unsigned long pixel = GetPixel(dc, x, RIBBON_ROW);

        if ((pixel & 0xFF) != ((pixel >> 8) & 0xFF) || (pixel & 0xFF) != ((pixel >> 16) & 0xFF)) {
            coloured++;
        }
    }
    ReleaseDC(window, dc);

    return coloured >= RIBBON_COLOURED;
}

static void look_at_window(void)
{
    void *window = FindWindowA(BOOT_CLASS, 0);
    RECT rect;

    if (window == 0 || !IsWindowVisible(window)) {
        failures |= FAIL_NOT_SHOWN;
        return;
    }
    GetWindowRect(window, &rect);
    if (!about(rect.left + rect.right, GetSystemMetrics(SM_CXSCREEN)) ||
        !about(rect.top + rect.bottom, GetSystemMetrics(SM_CYSCREEN))) {
        failures |= FAIL_NOT_CENTRED;
    }
    if (GetForegroundWindow() != window) {
        failures |= FAIL_NOT_IN_FRONT;
    }
    if (visible(CONSOLE_CLASS)) {
        failures |= FAIL_CONSOLE;
    }
    if (!paints_ribbon(window)) {
        failures |= FAIL_NO_RIBBON;
    }
}

/* Whether the window's last line has anything written in it. */
static int says_slow(void)
{
    void *window = FindWindowA(BOOT_CLASS, 0);
    void *dc = GetDC(window);
    unsigned long ground = GetPixel(dc, SLOW_LEFT - 2, SLOW_ROW);
    int found = 0;

    for (int x = SLOW_LEFT; x < SLOW_RIGHT; x++) {
        if (GetPixel(dc, x, SLOW_ROW) != ground) {
            found = 1;
        }
    }
    ReleaseDC(window, dc);

    return window != 0 && found;
}

/* What was found: the session's end when all held, a code of its own otherwise. */
static void end_shell(void)
{
    if (failures == 0) {
        ExitWindowsEx(EWX_SHUTDOWN, 0);
        Sleep(BUSY_MS);
    }
    ExitProcess(failures);
}

static long __stdcall shell_procedure(void *window, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_TIMER) {
        if (!gone && !visible(BOOT_CLASS)) {
            gone = 1;
            SAY("BOOTWIN: gone");
            if (!wants_key) {
                end_shell();
            }
        }
        tries++;
        if (tries > TRIES) {
            failures |= gone ? FAIL_NO_KEY : FAIL_NOT_GONE;
            end_shell();
        }
        return 0;
    }
    if (message == WM_KEYDOWN) {
        failures |= gone ? 0 : FAIL_NOT_GONE;
        end_shell();
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void run_shell(void)
{
    static WNDCLASSA shell_class;
    void *instance = GetModuleHandleA(0);
    void *window;
    MSG message;

    shell_class.lpfnWndProc = shell_procedure;
    shell_class.hInstance = instance;
    shell_class.lpszClassName = OWN_CLASS;
    RegisterClassA(&shell_class);
    window = CreateWindowExA(0, OWN_CLASS, "Shell", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 200,
                             100, 0, 0, instance, 0);
    SetTimer(window, 1, TRY_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
}

static void stay_busy(void)
{
    if (says_slow()) {
        failures |= FAIL_NOT_SLOW;
    }
    Sleep(SLOW_MS);
    if (!says_slow()) {
        failures |= FAIL_NOT_SLOW;
    }
    SAY("BOOTWIN: slow");
    Sleep(BUSY_MS - SLOW_MS);
    if (!visible(BOOT_CLASS)) {
        failures |= FAIL_GONE_EARLY;
    }
}

#ifdef AS_MMTASK
static void stand_in(const char *command_line)
{
    /* MMTASK.EXE /exit, at the session's end, and /start at its beginning. */
    while (command_line[0] != '\0' && command_line[0] != '/') {
        command_line++;
    }
    if (command_line[0] == '/' && command_line[1] == 'e') {
        Sleep(PAINTED_MS);
        look_at_window();
        if (failures == 0) {
            SAY("BOOTWIN: shown at the end");
        }
        Sleep(PICTURE_MS);
    }
    ExitProcess(0);
}
#endif

/* The clock begins with the boot: when this program started, by it, for whoever reads the log. */
static void say_started(unsigned long ticks)
{
    static char line[] = "BOOTWIN: started at 00000 ms\r\n";
    char *digit = line + sizeof(line) - sizeof(" ms\r\n") - 1;

    for (int digits = 0; digits < 5; digits++) {
        *digit-- = (char) ('0' + ticks % 10);
        ticks /= 10;
    }
    say(line, sizeof(line) - 1);
}

void mainCRTStartup(void)
{
    unsigned long started = GetTickCount();
    const char *end = GetCommandLineA();

#ifdef AS_MMTASK
    stand_in(end);
#endif
    while (end[0] != '\0' && end[1] != '\0') {
        end++;
    }
    switch (*end) {
    case 'e':
        ExitProcess(ENDED_CODE);
    case 'd':
        look_at_window();
        end_shell();
        break;
    case 't':
        say_started(started);
        failures |= started < STEPS_MS ? FAIL_TOO_SOON : 0;
        failures |= started >= 2 * STEPS_MS ? FAIL_TOO_LATE : 0;
        look_at_window();
        end_shell();
        break;
    case 'm':
        say_started(started);
        failures |= started >= STEPS_MS ? FAIL_TOO_LATE : 0;
        end_shell();
        break;
    case 'r':
        ExitWindowsEx(EWX_REBOOT, 0);
        Sleep(BUSY_MS);
        break;
    case 'b':
        look_at_window();
        stay_busy();
        run_shell();
        break;
    case 'h':
        stay_busy();
        end_shell();
        break;
    case 'p':
        Sleep(PAINTED_MS);
        look_at_window();
        if (failures == 0) {
            SAY("BOOTWIN: shown");
        }
        Sleep(PICTURE_MS);
        break;
    default:
        wants_key = 1;
        look_at_window();
        SAY("BOOTWIN: shown");
        run_shell();
        break;
    }
    ExitProcess(failures);
}
