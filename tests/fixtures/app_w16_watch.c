/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The watcher of gui.w16_watch's tests: an installer run from C: as a person
 * would watch it. STDIN.TXT's lines are its command, its directory, the file
 * it unpacks and a reference copy to compare it with, the id of its dialog's
 * progress control, and the length and byte sum of the text of the box it
 * ends with. The watcher finds the installer's windows by its process, asks
 * the progress control its place (a message of the control's own, 492h),
 * compares the unpacked file, reads the box's text, presses its OK and waits
 * for the installer's end; it reports each step in its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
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
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall EnumWindows(WNDENUMPROC lpEnumFunc, long lParam);
__declspec(dllimport) int __stdcall EnumChildWindows(void *hWndParent, WNDENUMPROC lpEnumFunc,
                                                     long lParam);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                         unsigned int wParam, long lParam,
                                                         unsigned int fuFlags,
                                                         unsigned int uTimeout,
                                                         unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define WAIT_OBJECT_0 0UL
#define SMTO_ABORTIFHUNG 0x0002U
#define WM_COMMAND 0x0111U
/* The number of a lone OK. */
#define IDCANCEL 2
#define PROGRESS_POSITION 0x0492U
#define WATCH_TIME 90000UL
#define END_WAIT 30000UL
#define POLL 50UL
#define LINES 7
#define TEXT_ROOM 512

void mainCRTStartup(void);

typedef struct
{
    unsigned long process;
    void *skip;
    void *found;
} Search;

static int __stdcall find_dialog(void *hwnd, long lparam)
{
    Search *search = (Search *) lparam;
    unsigned long process = 0;
    char name[8];

    (void) GetWindowThreadProcessId(hwnd, &process);
    if (process == search->process && hwnd != search->skip &&
        GetClassNameA(hwnd, name, sizeof(name)) != 0 && app_text_equal(name, "#32770")) {
        search->found = hwnd;
        return 0;
    }

    return 1;
}

/* A dialog of the installer's process other than @p skip; 0 for none yet. */
static void *dialog_of(unsigned long process, void *skip)
{
    Search search = {process, skip, 0};

    (void) EnumWindows(find_dialog, (long) &search);

    return search.found;
}

typedef struct
{
    unsigned long length;
    unsigned long sum;
    int matched;
} TextWanted;

static int __stdcall find_text(void *hwnd, long lparam)
{
    TextWanted *wanted = (TextWanted *) lparam;
    static char text[TEXT_ROOM];
    unsigned long length = (unsigned long) GetWindowTextA(hwnd, text, sizeof(text));
    unsigned long sum = 0;

    for (unsigned long at = 0; at < length; at++) {
        sum = (sum + (unsigned char) text[at]) & 0xFFFFUL;
    }
    if (length == wanted->length && sum == wanted->sum) {
        wanted->matched = 1;
        return 0;
    }

    return 1;
}

/* Whether the two files hold the same bytes. */
static int same_files(const char *one, const char *other)
{
    static unsigned char a[4096];
    static unsigned char b[4096];
    void *first = CreateFileA(one, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    void *second = CreateFileA(other, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    int same = first != INVALID_HANDLE && second != INVALID_HANDLE;

    while (same) {
        unsigned long got_a = 0;
        unsigned long got_b = 0;

        if (!ReadFile(first, a, sizeof(a), &got_a, 0) || !ReadFile(second, b, sizeof(b), &got_b, 0) ||
            got_a != got_b || !app_bytes_equal(a, b, got_a)) {
            same = 0;
        } else if (got_a == 0) {
            break;
        }
    }
    if (first != INVALID_HANDLE) {
        CloseHandle(first);
    }
    if (second != INVALID_HANDLE) {
        CloseHandle(second);
    }

    return same;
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

/* The installer watched to its box and its end: the APP_W16_WATCH_ bits seen. */
static unsigned long watch(char **lines, const PROCESS_INFORMATION *process)
{
    unsigned long checks = APP_W16_WATCH_STARTED;
    unsigned long start = GetTickCount();
    TextWanted wanted = {number(lines[5]), number(lines[6]), 0};
    void *dialog = 0;

    while (GetTickCount() - start < WATCH_TIME) {
        if (dialog == 0) {
            dialog = dialog_of(process->dwProcessId, 0);
            if (dialog != 0) {
                checks |= APP_W16_WATCH_DIALOG;
            }
        }
        if (dialog != 0 && (checks & APP_W16_WATCH_PROGRESS) == 0) {
            /* The dialog is listed as soon as it is made, before its controls are. */
            void *control = GetDlgItem(dialog, (int) number(lines[4]));
            unsigned long place = 0;

            if (control != 0 &&
                SendMessageTimeoutA(control, PROGRESS_POSITION, 0, 0, SMTO_ABORTIFHUNG, 5000,
                                    &place) != 0) {
                checks |= APP_W16_WATCH_PROGRESS;
            }
        }
        if (dialog != 0) {
            void *box = dialog_of(process->dwProcessId, dialog);

            if (box != 0) {
                Sleep(500);
                (void) EnumChildWindows(box, find_text, (long) &wanted);
                if (wanted.matched) {
                    checks |= APP_W16_WATCH_BOX;
                }
                if (same_files(lines[2], lines[3])) {
                    checks |= APP_W16_WATCH_UNPACKED;
                }
                if (PostMessageA(box, WM_COMMAND, IDCANCEL, (long) GetDlgItem(box, IDCANCEL))) {
                    checks |= APP_W16_WATCH_ANSWERED;
                }
                return checks;
            }
        }
        Sleep(POLL);
    }

    return checks;
}

void mainCRTStartup(void)
{
    static char text[TEXT_ROOM];
    char *lines[LINES];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;

    if (read_lines(text, sizeof(text), lines)) {
        app_fill(&startup, 0, sizeof(startup));
        startup.cb = sizeof(startup);
        if (CreateProcessA(0, lines[0], 0, 0, 0, 0, 0, lines[1], &startup, &process)) {
            checks = watch(lines, &process);
            if (WaitForSingleObject(process.hProcess, END_WAIT) == WAIT_OBJECT_0) {
                checks |= APP_W16_WATCH_ENDED;
            }
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
