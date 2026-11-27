/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What SHELL32 tells a shell's desktop (ADR-228), told here to a window of
 * class Progman of the program's own: ShellExecuteA on a folder, spelt three
 * ways and as a drive's root, sends WM_COPYDATA of kind 2 with the show
 * command and the full path, and answers 33 at once with the last error 0; a
 * desktop that does not take it, and no desktop at all, leave a folder
 * answered as before, 31 with the error 1155. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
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

typedef struct
{
    unsigned long dwData;
    unsigned long cbData;
    void *lpData;
} COPYDATASTRUCT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);

#define WM_COPYDATA 0x004AU
#define WS_POPUP 0x80000000UL
#define SW_SHOWNORMAL 1
#define SW_SHOWMINIMIZED 2
#define SHELL_OPEN_FOLDER 2UL
#define SE_ERR_NOASSOC 31UL
#define ERROR_NO_ASSOCIATION 1155UL
#define SENTINEL 0x5A5AUL

static volatile long taken = 1;
static volatile int told;
static volatile unsigned long told_kind;
static volatile unsigned long told_show;
static char told_path[256];

static long __stdcall desktop_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                   long lparam)
{
    if (message == WM_COPYDATA) {
        const COPYDATASTRUCT *data = (const COPYDATASTRUCT *) lparam;
        const unsigned char *bytes = data->lpData;

        told++;
        told_kind = data->dwData;
        told_show = data->cbData >= 4 ? *(const unsigned long *) bytes : 0;
        for (unsigned long index = 0; index + 4 < data->cbData && index < sizeof(told_path) - 1;
             index++) {
            told_path[index] = (char) bytes[4 + index];
            told_path[index + 1] = '\0';
        }
        return taken;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int same(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}

/* A folder sent: 33, the error 0, one notice of kind 2 with the show command and the path. */
static int sent(const char *verb, const char *file, int show, const char *path)
{
    unsigned long answer;

    told = 0;
    told_path[0] = '\0';
    SetLastError(SENTINEL);
    answer = (unsigned long) ShellExecuteA(0, verb, file, 0, 0, show);

    return answer == 33 && GetLastError() == 0 && told == 1 && told_kind == SHELL_OPEN_FOLDER &&
           told_show == (unsigned long) show && same(told_path, path);
}

/* A folder answered as before: 31, the error 1155. */
static int as_before(const char *file)
{
    unsigned long answer;

    SetLastError(SENTINEL);
    answer = (unsigned long) ShellExecuteA(0, "open", file, 0, 0, SW_SHOWNORMAL);

    return answer == SE_ERR_NOASSOC && GetLastError() == ERROR_NO_ASSOCIATION;
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    unsigned long checks = 0;
    void *desktop;

    wc.lpfnWndProc = desktop_proc;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "Progman";
    RegisterClassA(&wc);
    desktop = CreateWindowExA(0, "Progman", "Program Manager", WS_POPUP, 0, 0, 10, 10, 0, 0,
                              GetModuleHandleA(0), 0);

    if (sent("open", "C:\\SHELL", SW_SHOWNORMAL, "C:\\SHELL") &&
        sent(0, "c:\\shell", SW_SHOWMINIMIZED, "c:\\shell") &&
        sent("open", "C:\\SHELL\\", SW_SHOWNORMAL, "C:\\SHELL\\") &&
        sent("open", "C:\\", SW_SHOWNORMAL, "C:\\")) {
        checks |= APP_SHELL_FOLDERS_SENT;
    }

    /* A desktop that does not take the folder, then none at all: answered as before. */
    taken = 0;
    told = 0;

    int refused = as_before("C:\\SHELL") && told == 1;

    DestroyWindow(desktop);
    told = 0;
    if (refused && as_before("C:\\SHELL") && told == 0) {
        checks |= APP_SHELL_FOLDERS_REFUSED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
