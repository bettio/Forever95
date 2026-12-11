/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The watcher of gui.write_readme: a Write file opened as a person opens one
 * with Windows 95's WRITE.EXE, which hands it to WordPad. STDIN.TXT's lines
 * are the command, its directory, the title WordPad's window is to show, and
 * the least length its text is to have. The watcher waits for a window of
 * another process with that title, finds the child holding the most text,
 * measures it, closes the window and waits for WRITE.EXE's and the window's
 * process's ends; it reports each step in its exit status (ADR-029).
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

typedef int(__stdcall *WNDENUMPROC)(void *hwnd, long lparam);

__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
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
__declspec(dllimport) void *__stdcall OpenProcess(unsigned long dwDesiredAccess,
                                                  int bInheritHandle, unsigned long dwProcessId);
__declspec(dllimport) int __stdcall EnumWindows(WNDENUMPROC lpEnumFunc, long lParam);
__declspec(dllimport) int __stdcall EnumChildWindows(void *hWndParent, WNDENUMPROC lpEnumFunc,
                                                     long lParam);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                         unsigned int wParam, long lParam,
                                                         unsigned int fuFlags, unsigned int uTimeout,
                                                         unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define WAIT_OBJECT_0 0UL
#define SYNCHRONIZE 0x00100000UL
#define WM_GETTEXTLENGTH 0x000EU
#define WM_CLOSE 0x0010U
#define SMTO_ABORTIFHUNG 0x0002U
#define LINES 4
#define TEXT_ROOM 1024
#define WATCH_TIME 120000UL
#define END_WAIT 30000UL
#define POLL 500UL

typedef struct
{
    const char *title;
    void *found;
    unsigned long process;
} TitleSearch;

typedef struct
{
    void *child;
    unsigned long length;
} TextSearch;

static int __stdcall find_title(void *hwnd, long lparam)
{
    TitleSearch *search = (TitleSearch *) lparam;
    static char text[256];
    unsigned long process = 0;

    (void) GetWindowThreadProcessId(hwnd, &process);
    if (process != GetCurrentProcessId() && GetWindowTextA(hwnd, text, sizeof(text)) > 0 &&
        app_text_equal(text, search->title)) {
        search->found = hwnd;
        search->process = process;
        return 0;
    }

    return 1;
}

/* The child with the most text, as a document's view is. */
static int __stdcall find_text(void *hwnd, long lparam)
{
    TextSearch *search = (TextSearch *) lparam;
    unsigned long length = 0;

    if (SendMessageTimeoutA(hwnd, WM_GETTEXTLENGTH, 0, 0, SMTO_ABORTIFHUNG, 5000, &length) != 0 &&
        length > search->length) {
        search->length = length;
        search->child = hwnd;
    }

    return 1;
}

/* STDIN.TXT's lines, each cut at its CR or LF; false when fewer than LINES came. */
static int read_lines(char *text, unsigned long size, char **lines)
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

static unsigned long number(const char *text)
{
    unsigned long value = 0;

    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (unsigned long) (*text++ - '0');
    }

    return value;
}

void mainCRTStartup(void)
{
    static char text[TEXT_ROOM];
    char *lines[LINES];
    STARTUPINFOA startup;
    PROCESS_INFORMATION writer;
    TitleSearch window = {0, 0, 0};
    TextSearch view = {0, 0};
    unsigned long checks = 0;
    unsigned long start;

    if (!read_lines(text, sizeof(text), lines)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, lines[0], 0, 0, 0, 0, 0, lines[1], &startup, &writer)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    checks |= APP_WRITE_WATCH_STARTED;
    if (WaitForSingleObject(writer.hProcess, END_WAIT) == WAIT_OBJECT_0) {
        checks |= APP_WRITE_WATCH_HANDED;
    }
    CloseHandle(writer.hThread);
    CloseHandle(writer.hProcess);

    window.title = lines[2];
    start = GetTickCount();
    while (window.found == 0 && GetTickCount() - start < WATCH_TIME) {
        (void) EnumWindows(find_title, (long) &window);
        if (window.found == 0) {
            Sleep(POLL);
        }
    }
    if (window.found != 0) {
        void *shown = OpenProcess(SYNCHRONIZE, 0, window.process);

        checks |= APP_WRITE_WATCH_TITLE;
        Sleep(2000);
        (void) EnumChildWindows(window.found, find_text, (long) &view);
        if (view.child != 0 && view.length >= number(lines[3])) {
            checks |= APP_WRITE_WATCH_TEXT;
        }
        if (PostMessageA(window.found, WM_CLOSE, 0, 0) && shown != 0 &&
            WaitForSingleObject(shown, END_WAIT) == WAIT_OBJECT_0) {
            checks |= APP_WRITE_WATCH_CLOSED;
        }
        if (shown != 0) {
            CloseHandle(shown);
        }
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
