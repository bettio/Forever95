/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL.EXE's folder windows and desktop keeping up with the disk (ADR-227;
 * run 11's Q98NOT1-4): a file made, renamed and deleted by another program
 * shows in FOLD's window after about two seconds, not at once; a file grown
 * keeps the size shown until F5 reads the folder again, or until
 * SHChangeNotify's SHCNE_UPDATEITEM names it; a file made hidden goes once
 * SHCNE_ATTRIBUTES names it; a window whose folder is renamed under it
 * closes; and a file made in the desktop folder appears on the desktop.
 * Meanwhile the window answers another program's sends at once, its thread
 * waiting in GetMessage: fifty within a quarter of a second, where a thread
 * looking once a tick would take half a second. It reports what it found in
 * its exit status (ADR-029).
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

__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                        unsigned long flProtect,
                                                        unsigned long dwMaximumSizeHigh,
                                                        unsigned long dwMaximumSizeLow,
                                                        const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                   unsigned long dwDesiredAccess,
                                                   unsigned long dwFileOffsetHigh,
                                                   unsigned long dwFileOffsetLow,
                                                   unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall UnmapViewOfFile(void *lpBaseAddress);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                            long *lpDistanceToMoveHigh,
                                                            unsigned long dwMoveMethod);
__declspec(dllimport) int __stdcall MoveFileA(const char *lpExistingFileName,
                                              const char *lpNewFileName);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall SetFileAttributesA(const char *lpFileName,
                                                       unsigned long dwFileAttributes);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);
__declspec(dllimport) void __stdcall SHChangeNotify(long wEventId, unsigned int uFlags,
                                                   const void *dwItem1, const void *dwItem2);

#define SW_SHOWNORMAL 1
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define VK_F5 0x74
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define OPEN_EXISTING 3UL
#define FILE_END 2UL
#define FILE_ATTRIBUTE_HIDDEN 0x0002UL
#define FILE_ATTRIBUTE_ARCHIVE 0x0020UL
#define SHCNE_ATTRIBUTES 0x00000800L
#define SHCNE_UPDATEITEM 0x00002000L
#define SHCNF_PATH 0x0001U
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETITEMTEXTA 0x102DU
#define COMMAND_DETAILS 28716U
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"

static unsigned long *page;

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static void *shown(const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = FindWindowA(CABINET, caption);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void *list_of(void *window)
{
    void *view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;

    return view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
}

static const char *item_text(void *list, unsigned long item, unsigned long sub)
{
    char *text = (char *) (page + 64);

    page[0] = 0;
    page[1] = item;
    page[2] = sub;
    page[5] = (unsigned long) text;
    page[6] = 128;
    text[0] = '\0';
    SendMessageA(list, LVM_GETITEMTEXTA, item, (long) page);

    return text;
}

static long index_of(void *list, const char *name)
{
    long count = SendMessageA(list, LVM_GETITEMCOUNT, 0, 0);

    for (long index = 0; index < count; index++) {
        if (same(item_text(list, (unsigned long) index, 0), name)) {
            return index;
        }
    }

    return -1;
}

/* How long, in ms, until the list has @p name (@p wanted) or not; past @p most, -1. */
static long until(void *list, const char *name, int wanted, unsigned long most)
{
    unsigned long started = GetTickCount();

    for (;;) {
        unsigned long waited = GetTickCount() - started;

        if ((index_of(list, name) >= 0) == wanted) {
            return (long) waited;
        }
        if (waited > most) {
            return -1;
        }
        Sleep(POLL_MS);
    }
}

static int make_file(const char *path, unsigned long bytes)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
    char block[64];
    unsigned long written;

    for (int at = 0; at < 64; at++) {
        block[at] = 'x';
    }
    if (file == (void *) -1) {
        return 0;
    }
    while (bytes > 0) {
        unsigned long now = bytes < 64 ? bytes : 64;

        WriteFile(file, block, now, &written, 0);
        bytes -= now;
    }
    CloseHandle(file);

    return 1;
}

static int grow(const char *path, unsigned long bytes)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
    char block[64];
    unsigned long written;

    for (int at = 0; at < 64; at++) {
        block[at] = 'y';
    }
    if (file == (void *) -1) {
        return 0;
    }
    SetFilePointer(file, 0, 0, FILE_END);
    while (bytes > 0) {
        unsigned long now = bytes < 64 ? bytes : 64;

        WriteFile(file, block, now, &written, 0);
        bytes -= now;
    }
    CloseHandle(file);

    return 1;
}

/* The Size column's text, its value a while from now unchanged or changed. */
static int size_stays(void *list, const char *name, const char *size, unsigned long wait)
{
    Sleep(wait);

    long index = index_of(list, name);

    return index >= 0 && same(item_text(list, (unsigned long) index, 1), size);
}

static int size_becomes(void *list, const char *name, const char *size)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        long index = index_of(list, name);

        if (index >= 0 && same(item_text(list, (unsigned long) index, 1), size)) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    void *window;
    void *list;

    page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;
    startup.cb = sizeof(startup);
    if (page == 0 || !CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }
    ShellExecuteA(0, "open", "C:\\FOLD", 0, 0, SW_SHOWNORMAL);
    window = shown("Fold");
    list = list_of(window);
    if (list == 0) {
        TerminateProcess(shell.hProcess, 0);
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);

    /* Fifty sends answered within 250 ms: a tick each would be 500 (ADR-227). */
    unsigned long asked = GetTickCount();
    int answered = 0;

    for (int send = 0; send < 50; send++) {
        answered += SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 4;
    }
    if (answered == 50 && GetTickCount() - asked < 250) {
        checks |= APP_FOLDER_REFRESH_PROMPT;
    }

    /* Made, renamed, deleted: each shown after about two seconds, never at once (98N1:10-15). */
    long made = make_file("C:\\FOLD\\MADE.TXT", 100) ? until(list, "Made", 1, 6000) : -1;
    long renamed = MoveFileA("C:\\FOLD\\MADE.TXT", "C:\\FOLD\\MOVED.TXT")
                       ? until(list, "Moved", 1, 6000)
                       : -1;
    long gone = DeleteFileA("C:\\FOLD\\MOVED.TXT") ? until(list, "Moved", 0, 6000) : -1;

    if (made >= 1000 && renamed >= 1000 && gone >= 1000 && index_of(list, "Made") < 0) {
        checks |= APP_FOLDER_REFRESH_NAMES;
    }

    /* Grown: the size shown stays (98N1:11), until F5 (98N1:18). */
    long readme = index_of(list, "Readme");
    int kept = readme >= 0 && same(item_text(list, (unsigned long) readme, 1), "1KB") &&
               grow("C:\\FOLD\\README.TXT", 3000) && size_stays(list, "Readme", "1KB", 3000);

    PostMessageA(list, WM_KEYDOWN, VK_F5, 0);
    if (kept && size_becomes(list, "Readme", "4KB")) {
        checks |= APP_FOLDER_REFRESH_KEYED;
    }

    /* SHChangeNotify's UPDATEITEM shows a new size; ATTRIBUTES drops a hidden file (98N2:10-15). */
    int updated = grow("C:\\FOLD\\README.TXT", 2100);

    SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATH, "C:\\FOLD\\README.TXT", 0);
    updated = updated && size_becomes(list, "Readme", "6KB");
    SetFileAttributesA("C:\\FOLD\\BIG.TXT", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE);
    SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_PATH, "C:\\FOLD\\BIG.TXT", 0);
    if (updated && until(list, "Big", 0, 6000) >= 0) {
        checks |= APP_FOLDER_REFRESH_NOTIFIED;
    }

    /* A window whose folder is renamed under it closes (98N4:11-13). */
    ShellExecuteA(0, "open", "C:\\FOLD\\Sub Folder", 0, 0, SW_SHOWNORMAL);

    void *sub = shown("Sub Folder");
    int closed = 0;

    if (sub != 0 && MoveFileA("C:\\FOLD\\Sub Folder", "C:\\FOLD\\Moved Folder")) {
        for (unsigned long waited = 0; waited < WAIT_MS && !closed; waited += POLL_MS) {
            closed = FindWindowA(CABINET, "Sub Folder") == 0;
            Sleep(POLL_MS);
        }
    }
    if (closed) {
        checks |= APP_FOLDER_REFRESH_FOLDER_GONE;
    }

    /* The desktop follows its folder too. */
    void *desktop = list_of(FindWindowA("Progman", 0));

    if (desktop != 0 && make_file("C:\\WINDOWS\\Desktop\\DESK.TXT", 10) &&
        until(desktop, "Desk", 1, 6000) >= 0) {
        checks |= APP_FOLDER_REFRESH_DESKTOP;
    }

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
