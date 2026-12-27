/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The opener (ADR-190): it starts itself again through ShellExecuteA, with
 * parameters and a directory; finds the registry's command for a text
 * document, makes it start itself again with the document, and opens a
 * document that way; and is told no for a program that is not there, a
 * document that is not there, a file no class takes, and a verb a program
 * has not, each with the last error Q79SHEX saw; a copy is given its own
 * path in quotes, and one asked to start in a directory that is not there
 * starts in C:\. A copy in C:\WINDOWS starts by its name alone, with no
 * extension, as Run starts "regedit", and a name alone that no folder has
 * is not found. Two of its threads ask for different files at once, and each
 * is told of its own. A shortcut opens the program or the document it names.
 * Started with /child, it is one of those copies: a window
 * titled with what it was started with, or its whole command line for
 * /child whole, and where, waiting to be closed. It reports in its exit
 * status (ADR-029).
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nBufferLength,
                                                                  char *lpBuffer);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpSecurity,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall lstrcpyA(char *lpString1, const char *lpString2);
__declspec(dllimport) char *__stdcall lstrcatA(char *lpString1, const char *lpString2);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                               unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                 unsigned long dwType, const char *lpData,
                                                 unsigned long cbData);
__declspec(dllimport) long __stdcall RegQueryValueA(void *hKey, const char *lpSubKey,
                                                   char *lpValue, long *lpcbValue);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize, void *lpStartAddress,
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall lstrcmpiA(const char *lpString1, const char *lpString2);
__declspec(dllimport) void *__stdcall FindExecutableA(const char *lpFile, const char *lpDirectory,
                                                     char *lpResult);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_DESTROY 0x0002U
#define WM_CLOSE 0x0010U
#define REG_SZ 1UL
#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define SW_SHOWNORMAL 1
#define SE_ERR_FNF 2UL
#define SE_ERR_NOASSOC 31UL
#define STARTED_ABOVE 32UL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_NO_ASSOCIATION 1155UL
#define KEPT 0x5151UL

#define TEXT_COMMAND "txtfile\\shell\\open\\command"
#define CHILD_COMMAND "APP.EXE /child %1"
#define DOCUMENT "C:\\SHELL\\START.TXT"
#define UNTAKEN "C:\\SHELL\\NOBODY.ZZZ"
#define EMPTY_LINK "C:\\SHELL\\EMPTY.LNK"

#define STEP_MS 20UL
#define FOUND_MS 5000UL
#define ASKED_TIMES 40
#define ASKED_MS 20000UL
#define FOUND_PROGRAM 42UL

void mainCRTStartup(void);

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* What follows the program's own name on its command line. */
static const char *arguments(void)
{
    const char *line = GetCommandLineA();

    while (*line != '\0' && *line != ' ') {
        line++;
    }
    while (*line == ' ') {
        line++;
    }

    return line;
}

static int starts_with(const char *text, const char *start)
{
    while (*start != '\0') {
        if (*text++ != *start++) {
            return 0;
        }
    }

    return 1;
}

/* A copy's title: what it was started with, a bar, and the directory it started in. */
static void title_of(const char *started_with, const char *directory, char *out)
{
    lstrcpyA(out, started_with);
    lstrcatA(out, "|");
    lstrcatA(out, directory);
}

static void run_child(void)
{
    static char directory[260];
    static char title[600];
    MSG message;

    GetCurrentDirectoryA(sizeof(directory), directory);
    title_of(starts_with(arguments(), "/child whole") ? GetCommandLineA() : arguments(), directory,
             title);
    CreateWindowExA(0, "Opened", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 100, 0, 0,
                    GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}

/* The copy with this title, found once it shows, then closed. */
static int came_and_closed(const char *title)
{
    for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
        void *window = FindWindowA("Opened", title);

        if (window != 0 && IsWindowVisible(window)) {
            PostMessageA(window, WM_CLOSE, 0, 0);
            for (; waited < FOUND_MS && FindWindowA("Opened", title) != 0; waited += STEP_MS) {
                Sleep(STEP_MS);
            }
            return 1;
        }
        Sleep(STEP_MS);
    }

    return 0;
}

static unsigned long answer(const char *verb, const char *file, const char *parameters,
                            const char *directory)
{
    return (unsigned long) ShellExecuteA(0, verb, file, parameters, directory, SW_SHOWNORMAL);
}

/* The last error a refusal leaves. */
static int error_after(const char *verb, const char *file, unsigned long error)
{
    SetLastError(KEPT);
    answer(verb, file, 0, 0);

    return GetLastError() == error;
}

/* The files another thread asks for, over and over: each answer must be its own file's. */
static unsigned long __stdcall other_thread(void *wrong)
{
    static char result[260];

    for (int asked = 0; asked < ASKED_TIMES; asked++) {
        if (answer("open", UNTAKEN, 0, 0) != SE_ERR_NOASSOC ||
            (unsigned long) FindExecutableA("C:\\SHELL\\NONE.TXT", 0, result) != SE_ERR_FNF) {
            ++*(int *) wrong;
        }
    }

    return 0;
}

static int threads_apart(void)
{
    static char result[260];
    static int others;
    int wrong = 0;
    unsigned long tid;
    void *thread = CreateThread(0, 0, (void *) other_thread, &others, 0, &tid);

    if (thread == 0) {
        return 0;
    }
    for (int asked = 0; asked < ASKED_TIMES; asked++) {
        if (answer("open", "C:\\SHELL\\NONE.TXT", 0, 0) != SE_ERR_FNF ||
            (unsigned long) FindExecutableA(DOCUMENT, 0, result) != FOUND_PROGRAM ||
            lstrcmpiA(result, "APP.EXE") != 0) {
            wrong++;
        }
    }

    int ended = WaitForSingleObject(thread, ASKED_MS) == 0;

    CloseHandle(thread);

    return ended && wrong == 0 && others == 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "Opened"};
    static char directory[260];
    static char expected[600];
    static char command[64];
    long size = sizeof(command);
    unsigned long checks = 0;

    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);
    if (starts_with(arguments(), "/child")) {
        run_child();
    }
    GetCurrentDirectoryA(sizeof(directory), directory);

    title_of("/child one", "C:\\SHELL", expected);
    if (answer("open", "APP.EXE", "/child one", "C:\\SHELL") > STARTED_ABOVE &&
        came_and_closed(expected)) {
        checks |= APP_SHELLEXEC_PROGRAM;
    }

    /* Notepad opens a text document, as the defaults say; here this program does instead. */
    title_of("/child " DOCUMENT, directory, expected);
    if (RegQueryValueA(HKEY_CLASSES_ROOT, TEXT_COMMAND, command, &size) == 0 &&
        starts_with(command, "notepad.exe %1") &&
        RegSetValueA(HKEY_CLASSES_ROOT, TEXT_COMMAND, REG_SZ, CHILD_COMMAND,
                     sizeof(CHILD_COMMAND)) == 0 &&
        answer(0, DOCUMENT, 0, 0) > STARTED_ABOVE && came_and_closed(expected)) {
        checks |= APP_SHELLEXEC_DOCUMENT;
    }

    void *untaken = CreateFileA(UNTAKEN, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (untaken != INVALID_HANDLE_VALUE) {
        CloseHandle(untaken);
    }
    if (answer("open", "NOWHERE.EXE", 0, 0) == SE_ERR_FNF &&
        answer("open", "C:\\SHELL\\NONE.TXT", 0, 0) == SE_ERR_FNF &&
        answer("open", UNTAKEN, 0, 0) == SE_ERR_NOASSOC &&
        answer("print", "APP.EXE", 0, 0) == SE_ERR_NOASSOC) {
        checks |= APP_SHELLEXEC_REFUSED;
    }

    /* A name alone, as Run gives it: the copy in C:\WINDOWS, its .exe added. */
    title_of("/child bare", directory, expected);
    if (answer("open", "shellkid", "/child bare", 0) > STARTED_ABOVE &&
        came_and_closed(expected) && answer("open", "nosuchkid", 0, 0) == SE_ERR_FNF) {
        checks |= APP_SHELLEXEC_BARE;
    }

    /* Q79SHEX exe: the program's own path in quotes, then the parameters, and 0 left. */
    lstrcpyA(expected, "\"C:\\APP.EXE\" /child whole|C:\\SHELL");
    SetLastError(KEPT);
    if (answer("open", "APP.EXE", "/child whole", "C:\\SHELL") > STARTED_ABOVE &&
        GetLastError() == 0 && came_and_closed(expected)) {
        checks |= APP_SHELLEXEC_QUOTED;
    }

    /* Q79SHEX nodir: a directory that is not there starts the program in C:\. */
    title_of("/child nodir", "C:\\", expected);
    if (answer("open", "APP.EXE", "/child nodir", "C:\\SHELL\\NODIR") > STARTED_ABOVE &&
        came_and_closed(expected)) {
        checks |= APP_SHELLEXEC_NO_DIRECTORY;
    }

    /* Q79SHEX missing_file, missing_doc, noclass, noverb: what the last error says. */
    if (error_after("open", "NOWHERE.EXE", ERROR_FILE_NOT_FOUND) &&
        error_after("open", "C:\\SHELL\\NONE.TXT", ERROR_FILE_NOT_FOUND) &&
        error_after("open", UNTAKEN, ERROR_NO_ASSOCIATION) &&
        error_after("print", "APP.EXE", ERROR_NO_ASSOCIATION)) {
        checks |= APP_SHELLEXEC_ERRORS;
    }

    /* A shortcut opens what it names, in the folder it says; one of no sense is nobody's. */
    title_of("/child link", "C:\\WINDOWS", expected);
    if (answer("open", "C:\\SHELL\\Kid.lnk", "/child link", "C:\\SHELL") > STARTED_ABOVE &&
        came_and_closed(expected)) {
        title_of("/child " DOCUMENT, "C:\\SHELL", expected);
        untaken = CreateFileA(EMPTY_LINK, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
        if (untaken != INVALID_HANDLE_VALUE && CloseHandle(untaken) &&
            answer(0, "C:\\SHELL\\Text.lnk", 0, 0) > STARTED_ABOVE && came_and_closed(expected) &&
            answer("open", EMPTY_LINK, 0, 0) == SE_ERR_NOASSOC) {
            checks |= APP_SHELLEXEC_SHORTCUT;
        }
    }

    if (threads_apart()) {
        checks |= APP_SHELLEXEC_APART;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
