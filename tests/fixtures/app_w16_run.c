/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The runner of gui.w16_run's tests (ADR-278): STDIN.TXT's three lines are a
 * program's command, the directory it starts in, and the exit code it should
 * end with. The program runs, a 16-bit one in W16HOST.EXE, from C:, its lines
 * on the boot's output as any process's are; this program reports in its exit
 * status that it started, that it ended and with what (ADR-029). Two more
 * lines, a window's title and keys as VK:SCAN pairs in hex, type each key into
 * the next window of that title once it is up, and wait for it to go: a box
 * the program shows is answered, each key through the system's input, as a
 * person's would be; that every key answered a window that then went is a
 * check of its own, and that no such window had a taskbar button (it was
 * owned, or a tool window) another, both passed at once when no keys are
 * given. Each line after these is a text that a control of one of the windows
 * has to have somewhere in its own, looked for before the window's key; that
 * all of them were found is the last check, passed at once when none is given.
 */

#include "app_checks.h"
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

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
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
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 60000UL
#define LINES 3
#define KEY_LINES 5
#define MOST_LINES 9
#define KEYEVENTF_KEYUP 0x0002UL
#define WM_GETTEXT 0x000DU
#define GW_HWNDNEXT 2U
#define GW_OWNER 4U
#define GW_CHILD 5U
#define GWL_EXSTYLE (-20)
#define WS_EX_TOOLWINDOW 0x00000080L
/* How long a box may take to come or go, in steps of STEP milliseconds. */
#define STEPS 200
#define STEP 50UL

void mainCRTStartup(void);

/* STDIN.TXT's lines, each cut at its CR or LF; how many came, at most MOST_LINES. */
static int read_lines(char *text, unsigned long size, char **lines)
{
    unsigned long got = 0;
    unsigned long at = 0;
    int count = 0;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), text, size - 1, &got, 0)) {
        return 0;
    }
    text[got] = '\0';
    while (count < MOST_LINES && at < got) {
        lines[count++] = &text[at];
        while (at < got && text[at] != '\r' && text[at] != '\n') {
            at++;
        }
        while (at < got && (text[at] == '\r' || text[at] == '\n')) {
            text[at++] = '\0';
        }
    }

    return count;
}

static unsigned long number(const char *text)
{
    unsigned long value = 0;

    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (unsigned long) (*text++ - '0');
    }

    return value;
}

/* A hex number at @p text, and where it ends. */
static unsigned long hex(const char **text)
{
    unsigned long value = 0;

    for (;;) {
        char c = **text;

        if (c >= '0' && c <= '9') {
            value = value * 16 + (unsigned long) (c - '0');
        } else if (c >= 'A' && c <= 'F') {
            value = value * 16 + (unsigned long) (c - 'A' + 10);
        } else {
            return value;
        }
        (*text)++;
    }
}

/* Whether @p text is somewhere in the text of a control of @p window, another process's. */
static int has_text(void *window, const char *text)
{
    static char found[1024];
    void *control;

    for (control = GetWindow(window, GW_CHILD); control != 0;
         control = GetWindow(control, GW_HWNDNEXT)) {
        const char *from;

        found[0] = '\0';
        SendMessageA(control, WM_GETTEXT, sizeof(found), (long) found);
        for (from = found; *from != '\0'; from++) {
            unsigned long same = 0;

            while (text[same] != '\0' && from[same] == text[same]) {
                same++;
            }
            if (text[same] == '\0') {
                return 1;
            }
        }
    }

    return 0;
}

/*
 * Each VK:SCAN pair typed into the next window titled @p title, once it is
 * up; then it is waited out. True when each key found its window, and the
 * window went; @p unlisted is cleared for a window a taskbar would list (an
 * unowned one, not a tool window), and what a window has of the first
 * @p left of @p texts is taken off them.
 */
static int type_keys(const char *title, const char *keys, int *unlisted, char **texts, int *left)
{
    while (*keys != '\0') {
        const char *pair = keys;
        unsigned char vk = (unsigned char) hex(&keys);
        unsigned char scan = 0;
        void *window = 0;
        int step;
        int at;

        if (keys == pair) {
            return 0;
        }
        if (*keys == ':') {
            keys++;
            scan = (unsigned char) hex(&keys);
        }
        while (*keys == ' ') {
            keys++;
        }
        for (step = 0; step < STEPS && window == 0; step++) {
            window = FindWindowA(0, title);
            if (window == 0) {
                Sleep(STEP);
            }
        }
        if (window == 0) {
            return 0;
        }
        if (GetWindow(window, GW_OWNER) == 0 &&
            (GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) == 0) {
            *unlisted = 0;
        }
        for (at = *left; at > 0; at--) {
            if (has_text(window, texts[at - 1])) {
                texts[at - 1] = texts[--*left];
            }
        }
        keybd_event(vk, scan, 0, 0);
        keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
        for (step = 0; step < STEPS && IsWindow(window); step++) {
            Sleep(STEP);
        }
        if (IsWindow(window)) {
            return 0;
        }
    }

    return 1;
}

void mainCRTStartup(void)
{
    static char text[512];
    char *lines[MOST_LINES];
    int count = read_lines(text, sizeof(text), lines);
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long checks = 0;

    if (count >= LINES) {
        app_fill(&startup, 0, sizeof(startup));
        startup.cb = sizeof(startup);
        if (CreateProcessA(0, lines[0], 0, 0, 0, 0, 0, lines[1], &startup, &process)) {
            int left = count > KEY_LINES ? count - KEY_LINES : 0;
            int unlisted = 1;

            checks |= APP_W16_RUN_STARTED;
            if (count < KEY_LINES ||
                type_keys(lines[3], lines[4], &unlisted, &lines[KEY_LINES], &left)) {
                checks |= APP_W16_RUN_KEYS;
            }
            if (left == 0) {
                checks |= APP_W16_RUN_TEXT;
            }
            if (unlisted) {
                checks |= APP_W16_RUN_UNLISTED;
            }
            if (WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0 &&
                GetExitCodeProcess(process.hProcess, &code)) {
                checks |= APP_W16_RUN_ENDED;
                if (code == number(lines[2])) {
                    checks |= APP_W16_RUN_CODE;
                }
            }
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
