/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Starts Windows 95's TELNET.EXE to the address this is given and says what
 * becomes of it, which TELNET, a window program, does not: that it is
 * connected, as its title shows, which the test's keys wait for; what the box
 * says that it puts up when the other side has ended the connection, with all
 * that came before on the screen by then; and the text of its terminal, which
 * its own Select All and Copy put on the clipboard. With "/still" before the
 * address it stops at the box, for a picture of the screen.
 */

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

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hWndParent, void *hWndChildAfter,
                                                    const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) void *__stdcall GetClipboardData(unsigned int uFormat);
__declspec(dllimport) int __stdcall CloseClipboard(void);

#define WM_GETTEXT 0x000DU
#define WM_CLOSE 0x0010U
#define WM_COMMAND 0x0111U
#define CF_TEXT 1U
/* The number of a lone OK. */
#define IDCANCEL 2U
#define POLL_MS 10UL
#define POLLS 2000
/* Longer than the display driver takes to send a screen that has been drawn. */
#define SENT_MS 50UL
#define INFINITE 0xFFFFFFFFUL
#define STILL "/still "

/* TELNET's own: its titles, the class of a box, and its menu's commands. */
#define PROGRAM "TELNET.EXE "
#define TITLE "Telnet - "
#define TITLE_UNCONNECTED TITLE "(None)"
#define BOX_CLASS "#32770"
#define BOX_TITLE "Telnet"
#define ID_COPY 121U
#define ID_SELECT_ALL 126U

static void *out;

static void fail(const char *what)
{
    app_report(out, "TELNET: no ", what);
    ExitProcess(1);
}

/* The window of that class and title once it is shown, whole. */
static void *window_named(const char *class_name, const char *title)
{
    for (int polls = 0; polls < POLLS; polls++) {
        void *window = FindWindowA(class_name, title);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(POLL_MS);
    }
    fail(title);
    return 0;
}

/* A line without the blanks it ends with, after the empty ones before it. */
static void say_line(const char *line, unsigned long length)
{
    static unsigned long empty;

    while (length > 0 && line[length - 1] == ' ') {
        length--;
    }
    if (length == 0) {
        empty++;
        return;
    }
    for (; empty > 0; empty--) {
        app_write_text(out, "|\n");
    }
    app_write_text(out, "|");
    app_write(out, line, length);
    app_write_text(out, "\n");
}

/* The terminal's lines, up to the last that is not empty. */
static void say_terminal(void *telnet)
{
    void *copied;
    const char *line;

    SendMessageA(telnet, WM_COMMAND, ID_SELECT_ALL, 0);
    SendMessageA(telnet, WM_COMMAND, ID_COPY, 0);
    if (!OpenClipboard(0)) {
        fail("clipboard");
    }
    copied = GetClipboardData(CF_TEXT);
    line = copied != 0 ? (const char *) GlobalLock(copied) : 0;
    if (line == 0) {
        fail("text");
    }
    for (const char *at = line; *at != '\0'; at++) {
        if (*at == '\n') {
            say_line(line, (unsigned long) (at - line) - (at > line && at[-1] == '\r' ? 1 : 0));
            line = at + 1;
        }
    }
    say_line(line, app_strlen(line));
    GlobalUnlock(copied);
    CloseClipboard();
}

void mainCRTStartup(void)
{
    static char title[128] = TITLE;
    static char command[128] = PROGRAM;
    static char said[128];
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    const char *arguments = GetCommandLineA();
    unsigned long code = 0;
    int still;
    void *telnet;
    void *box;

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    while (*arguments != '\0' && *arguments != ' ') {
        arguments++;
    }
    while (*arguments == ' ') {
        arguments++;
    }
    still = *arguments == STILL[0];
    arguments += still ? sizeof(STILL) - 1 : 0;
    for (unsigned long index = 0; arguments[index] != '\0'; index++) {
        title[sizeof(TITLE) - 1 + index] = arguments[index];
        command[sizeof(PROGRAM) - 1 + index] = arguments[index];
    }

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        fail(PROGRAM);
    }
    telnet = window_named(0, title);
    app_report(out, "TELNET: ", title);

    box = window_named(BOX_CLASS, BOX_TITLE);
    SendMessageA(FindWindowExA(box, 0, "Static", 0), WM_GETTEXT, sizeof(said), (long) said);
    UpdateWindow(telnet);
    UpdateWindow(box);
    Sleep(SENT_MS);
    app_report(out, "TELNET: ", said);
    if (still) {
        Sleep(INFINITE);
    }
    say_terminal(telnet);

    /* It empties the terminal once the box is answered. */
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    window_named(0, TITLE_UNCONNECTED);
    app_report(out, "TELNET: ", TITLE_UNCONNECTED);
    PostMessageA(telnet, WM_CLOSE, 0, 0);
    WaitForSingleObject(started.hProcess, POLL_MS * POLLS);
    GetExitCodeProcess(started.hProcess, &code);
    if (code != 0) {
        fail("clean end");
    }
    ExitProcess(0);
}
