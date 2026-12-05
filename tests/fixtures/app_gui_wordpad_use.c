/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows 95's WordPad used as a person uses it, with keys, its menus and its
 * boxes, over Windows 95's own RICHED32.DLL, MFC 3.0's DLLs, Windows 95's
 * OLEDLG.DLL and our OLE (ADR-256), and what it did read back from the files
 * it saved:
 *   /start  its frame up with an untitled document and its RICHEDIT view,
 *           then closed, its process ending with 0.
 * It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long pt_x;
    long pt_y;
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
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define WORDPAD_CLASS "WordPadClass"
#define WORDPAD_TITLE "Document - WordPad"
#define EDITOR_CLASS "RICHEDIT"
#define WM_CLOSE 0x0010
#define PM_REMOVE 0x0001

/* MFC's first pane: WordPad's view, a RICHEDIT window. */
#define PANE_VIEW 59648

#define WAIT_MS 120000UL
#define SETTLE_MS 1500UL

static void *wordpad;
static void *editor;
static unsigned long checks;

/* Its own queue answered while it waits, so nothing sent here waits on it. */
static void pump(unsigned long ms)
{
    unsigned long start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            (void) DispatchMessageA(&message);
        }
        Sleep(20);
    } while (GetTickCount() - start < ms);
}

/* A top-level window of the class, visible, or 0 after a wait. */
static void *wait_window(const char *kind, const char *title, unsigned long ms)
{
    unsigned long start = GetTickCount();

    do {
        void *found = FindWindowA(kind, title);

        if (found != 0 && IsWindowVisible(found)) {
            return found;
        }
        pump(50);
    } while (GetTickCount() - start < ms);

    return 0;
}

static int same(const char *a, const char *b)
{
    for (; *a != 0 && *a == *b; a++, b++) {
    }

    return *a == *b;
}

/* Which role the command line names after the program's own name. */
static int role_is(const char *role)
{
    const char *line = GetCommandLineA();

    for (; *line != 0; line++) {
        const char *at = line;
        const char *want = role;

        while (*want != 0 && *at == *want) {
            at++;
            want++;
        }
        if (*want == 0 && (*at == 0 || *at == ' ')) {
            return 1;
        }
    }

    return 0;
}

/* WordPad up from its folder on C:, untitled, its view a RICHEDIT window. */
static int start(PROCESS_INFORMATION *started)
{
    static char command[] = "\"C:\\Program Files\\Accessories\\WORDPAD.EXE\"";
    STARTUPINFOA startup = {sizeof(startup)};
    char text[64];

    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, started)) {
        return 0;
    }
    wordpad = wait_window(WORDPAD_CLASS, 0, WAIT_MS);
    if (wordpad == 0) {
        return 0;
    }
    checks |= APP_WORDPAD_STARTED;
    pump(SETTLE_MS);
    if (GetWindowTextA(wordpad, text, sizeof(text)) > 0 && same(text, WORDPAD_TITLE)) {
        checks |= APP_WORDPAD_UNTITLED;
    }
    editor = GetDlgItem(wordpad, PANE_VIEW);
    if (editor != 0 && GetClassNameA(editor, text, sizeof(text)) > 0 && same(text, EDITOR_CLASS)) {
        checks |= APP_WORDPAD_EDITOR;
    }

    return 1;
}

/* Closed with nothing to save, the process ends with 0. */
static void close_wordpad(PROCESS_INFORMATION *started)
{
    unsigned long code = 1;

    if (wordpad != 0) {
        (void) PostMessageA(wordpad, WM_CLOSE, 0, 0);
    }
    if (WaitForSingleObject(started->hProcess, WAIT_MS) == 0 &&
        GetExitCodeProcess(started->hProcess, &code) && code == 0) {
        checks |= APP_WORDPAD_CLOSED;
    }
    (void) CloseHandle(started->hThread);
    (void) CloseHandle(started->hProcess);
}

void mainCRTStartup(void)
{
    PROCESS_INFORMATION started;

    if (!start(&started)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (role_is("/start")) {
        pump(SETTLE_MS);
    }
    close_wordpad(&started);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
