/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our shell's ways into Display Properties (ADR-409), driven from another
 * process: the desktop's Properties command opens the sheet; the Control
 * Panel, opened as SHELL32 hands the shell a folder, lists the one applet
 * C: holds, still after Refresh (the applet and COMCTL32 loaded and let go
 * of twice), opens it, and goes Up to My Computer; the applet's file holds
 * the icon its CPL_INQUIRE names. It reports what it found in its exit status
 * (ADR-029).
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

typedef struct
{
    unsigned long dwData;
    unsigned long cbData;
    void *lpData;
} COPYDATASTRUCT;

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
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                               unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall LoadLibraryExA(const char *lpLibFileName, void *hFile,
                                                    unsigned long dwFlags);
__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) void *__stdcall FindResourceA(void *hModule, const char *lpName,
                                                   const char *lpType);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);

#define WM_CLOSE 0x0010U
#define WM_QUIT 0x0012U
#define WM_COMMAND 0x0111U
#define WM_COPYDATA 0x004AU
#define WM_USER 0x0400U
#define LVM_GETITEMCOUNT 0x1004U
#define PSM_PRESSBUTTON (WM_USER + 113)
#define PSBTN_CANCEL 5
#define SW_SHOWNORMAL 1UL
#define WAIT_MS 30000UL
#define POLL_MS 50UL
/* SHELL32's word to the shell: a folder to open, the show command before its path (ADR-228). */
#define COPYDATA_OPEN_FOLDER 2UL
/* The desktop's Properties, the shell's own command number (programs/shell/desktop.c). */
#define DESKTOP_PROPERTIES 14U
/* A folder window's File > Open, Refresh and Up, Explorer's command numbers. */
#define FILE_OPEN 30787U
#define VIEW_REFRESH 41061U
#define GO_UP 40994U
#define LOAD_LIBRARY_AS_DATAFILE 0x00000002UL
/* RT_GROUP_ICON, and the icon DESK.CPL's CPL_INQUIRE names. */
#define GROUP_ICON ((const char *) 14)
#define APPLET_ICON ((const char *) 1)

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *shown(const char *class_name, const char *title)
{
    unsigned long waited;

    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window;

        CALL(window = FindWindowA(class_name, title));
        if (window != 0) {
            return window;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

static int gone(void *window)
{
    unsigned long waited;

    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        int there;

        CALL(there = IsWindow(window));
        if (!there) {
            return 1;
        }
        CALL(Sleep(POLL_MS));
    }

    return 0;
}

/* Display Properties comes, and goes again at Cancel. */
static int sheet_comes(void)
{
    void *sheet = shown("#32770", "Display Properties");

    if (sheet == 0) {
        return 0;
    }
    CALL(PostMessageA(sheet, PSM_PRESSBUTTON, PSBTN_CANCEL, 0));

    return gone(sheet);
}

static long items_in(void *folder)
{
    void *view;
    void *list;
    long count;

    CALL(view = FindWindowExA(folder, 0, "SHELLDLL_DefView", 0));
    CALL(list = FindWindowExA(view, 0, "SysListView32", 0));
    CALL(count = SendMessageA(list, LVM_GETITEMCOUNT, 0, 0));

    return list != 0 ? count : -1;
}

/* The count, given as long as a busy machine needs to have @p wanted. */
static long items_awaited(void *folder, long wanted)
{
    unsigned long waited;
    long count = -1;

    for (waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        count = items_in(folder);
        if (count == wanted) {
            break;
        }
        CALL(Sleep(POLL_MS));
    }

    return count;
}

/* The count once the window has read its folder again, which it is given two seconds to begin. */
static long items_after_refresh(void *folder, long wanted)
{
    unsigned long waited;

    CALL(PostMessageA(folder, WM_COMMAND, VIEW_REFRESH, 0));
    for (waited = 0; waited < 2000UL; waited += POLL_MS) {
        CALL(Sleep(POLL_MS));
    }

    return items_awaited(folder, wanted);
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    static STARTUPINFOA startup;
    static struct
    {
        unsigned long show;
        char path[16];
    } request = {SW_SHOWNORMAL, "::CONTROLS"};
    PROCESS_INFORMATION shell;
    unsigned long checks = 0;
    int started;
    unsigned long ended;

    startup.cb = sizeof(startup);
    CALL(started = CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell));
    if (!started) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    CALL(WaitForInputIdle(shell.hProcess, WAIT_MS));
    if (shown("Shell_TrayWnd", 0) != 0 && shown("Progman", 0) != 0) {
        void *desktop = FindWindowA("Progman", 0);
        void *view = FindWindowExA(desktop, 0, "SHELLDLL_DefView", 0);
        COPYDATASTRUCT copy = {COPYDATA_OPEN_FOLDER, sizeof(request), &request};
        void *folder;

        checks |= APP_CPANEL_STARTED;
        CALL(PostMessageA(view, WM_COMMAND, DESKTOP_PROPERTIES, 0));
        if (sheet_comes()) {
            checks |= APP_CPANEL_DESKTOP;
        }

        CALL(SendMessageA(desktop, WM_COPYDATA, 0, (long) &copy));
        folder = shown("CabinetWClass", "Control Panel");
        if (folder != 0 && items_awaited(folder, 1) == 1) {
            checks |= APP_CPANEL_FOLDER;
        }
        if (folder != 0 && items_after_refresh(folder, 1) == 1) {
            checks |= APP_CPANEL_AGAIN;
        }
        if (folder != 0) {
            CALL(PostMessageA(folder, WM_COMMAND, FILE_OPEN, 0));
            if (sheet_comes()) {
                checks |= APP_CPANEL_OPENED;
            }
            CALL(PostMessageA(folder, WM_COMMAND, GO_UP, 0));
            if (shown("CabinetWClass", "My Computer") != 0) {
                checks |= APP_CPANEL_UP;
            }
        }
    }

    {
        void *applet;

        CALL(applet = LoadLibraryExA("C:\\WINDOWS\\SYSTEM\\DESK.CPL", 0, LOAD_LIBRARY_AS_DATAFILE));
        if (applet != 0 && FindResourceA(applet, APPLET_ICON, GROUP_ICON) != 0) {
            checks |= APP_CPANEL_ICON;
        }
        if (applet != 0) {
            CALL(FreeLibrary(applet));
        }
    }

    CALL(PostMessageA(FindWindowA("Shell_TrayWnd", 0), WM_QUIT, 0, 0));
    CALL(ended = WaitForSingleObject(shell.hProcess, WAIT_MS));
    if (ended == 0) {
        checks |= APP_CPANEL_ENDED;
    } else {
        CALL(TerminateProcess(shell.hProcess, 0));
        CALL(WaitForSingleObject(shell.hProcess, WAIT_MS));
    }
    CALL(CloseHandle(shell.hThread));
    CALL(CloseHandle(shell.hProcess));
    if (stack_balanced) {
        checks |= APP_CPANEL_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
