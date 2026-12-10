/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The watcher of gui.w16_isdel: a 16-bit program that deletes the files a list
 * names at a timer, run from C: and watched. STDIN.TXT's lines are its
 * command, its directory, the list's path, the two files the list names, the
 * names of the two messages it registers (a query it answers, and one it
 * broadcasts when it is done), the query's and the answer's lParams, and its
 * hidden window's style. The watcher keeps a window of its own and pumps its
 * messages throughout, as the program's broadcast is a send; it reports each
 * step in its exit status (ADR-029).
 */
#include "app_checks.h"
#include "app_support.h"

typedef long(__stdcall *WNDPROC)(void *, unsigned int, unsigned int, long);

typedef struct
{
    unsigned int style;
    WNDPROC lpfnWndProc;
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

typedef int(__stdcall *WNDENUMPROC)(void *hwnd, long lparam);

__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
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
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                         unsigned int wParam, long lParam,
                                                         unsigned int fuFlags,
                                                         unsigned int uTimeout,
                                                         unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall InSendMessage(void);
__declspec(dllimport) int __stdcall EnumWindows(WNDENUMPROC lpEnumFunc, long lParam);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);

#define WAIT_OBJECT_0 0UL
#define NO_FILE 0xFFFFFFFFUL
#define PM_REMOVE 0x0001U
#define SMTO_NORMAL 0x0000U
#define GWL_STYLE (-16)
#define WS_CLIPSIBLINGS 0x04000000UL
#define WATCH_TIME 20000UL
#define POLL 20UL
#define TIMER_SOONEST 2000UL
#define TIMER_LATEST 10000UL
#define LINES 10
#define TEXT_ROOM 512

void mainCRTStartup(void);

static char *lines[LINES];
static unsigned int query_message;
static unsigned int done_message;
static unsigned long answer_value;
static int answered;
static int done_count;
static int done_ok;

static unsigned long hex(const char *text)
{
    unsigned long value = 0;

    for (; *text != '\0'; text++) {
        unsigned long digit = *text >= 'A' ? (unsigned long) (*text - 'A' + 10)
                                           : (unsigned long) (*text - '0');

        value = value * 16 + digit;
    }

    return value;
}

static int files_gone(void)
{
    return GetFileAttributesA(lines[3]) == NO_FILE && GetFileAttributesA(lines[4]) == NO_FILE;
}

static long __stdcall watcher_proc(void *hwnd, unsigned int msg, unsigned int wp, long lp)
{
    if (msg == query_message && (unsigned long) lp == answer_value) {
        answered = 1;
        return 0;
    }
    if (msg == done_message) {
        done_count++;
        if (wp == 0 && lp == 0 && InSendMessage() && files_gone()) {
            done_ok = 1;
        }
        return 0;
    }

    return DefWindowProcA(hwnd, msg, wp, lp);
}

typedef struct
{
    unsigned long process;
    void *found;
} Search;

static int __stdcall find_window(void *hwnd, long lparam)
{
    Search *search = (Search *) lparam;
    unsigned long process = 0;

    (void) GetWindowThreadProcessId(hwnd, &process);
    if (process == search->process) {
        search->found = hwnd;
        return 0;
    }

    return 1;
}

static void pump(void)
{
    MSG m;

    while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&m);
    }
}

/* STDIN.TXT's lines, each cut at its CR or LF; false when fewer than LINES came. */
static int read_lines(char *text, unsigned long size)
{
    unsigned long got = 0;
    unsigned long at = 0;
    int count = 0;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), text, size - 1, &got, 0)) {
        return 0;
    }
    text[got] = '\0';
    while (count < LINES && at < got) {
        lines[count++] = &text[at];
        while (at < got && text[at] != '\r' && text[at] != '\n') {
            at++;
        }
        while (at < got && (text[at] == '\r' || text[at] == '\n')) {
            text[at++] = '\0';
        }
    }

    return count == LINES;
}

/* The program watched to its end: the APP_W16_ISDEL_ bits seen. */
static unsigned long watch(void *own, const PROCESS_INFORMATION *process, unsigned long start)
{
    unsigned long checks = APP_W16_ISDEL_STARTED;
    Search search = {process->dwProcessId, 0};

    while (GetTickCount() - start < WATCH_TIME) {
        pump();
        if (search.found == 0) {
            (void) EnumWindows(find_window, (long) &search);
            if (search.found != 0) {
                unsigned long result = 0;

                /* A top-level window always clips its siblings (Q29BASE place). */
                unsigned long style =
                    (unsigned long) GetWindowLongA(search.found, GWL_STYLE) & ~WS_CLIPSIBLINGS;

                if (!IsWindowVisible(search.found) && style == hex(lines[9])) {
                    checks |= APP_W16_ISDEL_WINDOW;
                }
                (void) SendMessageTimeoutA(search.found, query_message, (unsigned int) own,
                                           (long) hex(lines[7]), SMTO_NORMAL, 5000, &result);
                if (answered) {
                    checks |= APP_W16_ISDEL_ANSWERED;
                }
            }
        }
        if ((checks & APP_W16_ISDEL_DELETED) == 0 && files_gone()) {
            unsigned long after = GetTickCount() - start;

            checks |= APP_W16_ISDEL_DELETED;
            if (after >= TIMER_SOONEST && after <= TIMER_LATEST) {
                checks |= APP_W16_ISDEL_TIMED;
            }
        }
        if (WaitForSingleObject(process->hProcess, 0) == WAIT_OBJECT_0) {
            checks |= APP_W16_ISDEL_ENDED;
            pump();
            break;
        }
        Sleep(POLL);
    }
    if (GetFileAttributesA(lines[2]) == NO_FILE) {
        checks |= APP_W16_ISDEL_LIST_GONE;
    }
    if (done_count == 1 && done_ok) {
        checks |= APP_W16_ISDEL_DONE;
    }

    return checks;
}

void mainCRTStartup(void)
{
    static char text[TEXT_ROOM];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    WNDCLASSA wc;
    unsigned long checks = 0;

    if (read_lines(text, sizeof(text))) {
        void *own;

        query_message = RegisterWindowMessageA(lines[5]);
        done_message = RegisterWindowMessageA(lines[6]);
        answer_value = hex(lines[8]);
        app_fill(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = watcher_proc;
        wc.hInstance = GetModuleHandleA(0);
        wc.lpszClassName = "W16WATCHER";
        RegisterClassA(&wc);
        own = CreateWindowExA(0, "W16WATCHER", "Watcher", 0, 0, 0, 10, 10, 0, 0, wc.hInstance, 0);
        app_fill(&startup, 0, sizeof(startup));
        startup.cb = sizeof(startup);
        if (own != 0 &&
            CreateProcessA(0, lines[0], 0, 0, 0, 0, 0, lines[1], &startup, &process)) {
            checks = watch(own, &process, GetTickCount());
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
