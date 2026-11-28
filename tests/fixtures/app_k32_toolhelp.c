/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Toolhelp's process snapshot (ADR-232), as SHOTS reads it (SHOTSV5's procs):
 * the program finds itself, with its one thread and its file; a child it
 * starts, with this program as its parent; and, in a snapshot taken after a
 * second thread starts, two threads, while the snapshot taken before still
 * holds one program of one thread. An entry is copied as far as its dwSize
 * asks, the whole entry at most, or only the fixed part when that is all
 * dwSize names, and anything else is refused; past the last program the
 * entry is cleared and the walk ends. A snapshot of no processes ends at
 * once, and a closed one names nothing. It reports what it found in its exit
 * status (ADR-029).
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
    unsigned long dwSize;
    unsigned long cntUsage;
    unsigned long th32ProcessID;
    unsigned long th32DefaultHeapID;
    unsigned long th32ModuleID;
    unsigned long cntThreads;
    unsigned long th32ParentProcessID;
    long pcPriClassBase;
    unsigned long dwFlags;
    char szExeFile[260];
} PROCESSENTRY32;

__declspec(dllimport) void *__stdcall CreateToolhelp32Snapshot(unsigned long dwFlags,
                                                              unsigned long th32ProcessID);
__declspec(dllimport) int __stdcall Process32First(void *hSnapshot, PROCESSENTRY32 *lppe);
__declspec(dllimport) int __stdcall Process32Next(void *hSnapshot, PROCESSENTRY32 *lppe);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                unsigned long nSize);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define TH32CS_SNAPPROCESS 0x00000002UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define INFINITE 0xFFFFFFFFUL
#define ERROR_INVALID_HANDLE 6
#define ERROR_NO_MORE_FILES 18
#define ERROR_INVALID_PARAMETER 87
#define ENTRY_FIXED 36UL
#define GO_EVENT "K32TOOLHELP_GO"

static PROCESSENTRY32 entry;
static void *go;

static int same(const char *a, const char *b)
{
    for (; *a != '\0' && *a == *b; a++, b++) {
    }

    return *a == *b;
}

/* The entry this snapshot has for @p pid, left in entry; 0 when it has none. */
static int find(void *snapshot, unsigned long pid)
{
    int more;

    entry.dwSize = sizeof(entry);
    for (more = Process32First(snapshot, &entry); more; more = Process32Next(snapshot, &entry)) {
        if (entry.th32ProcessID == pid) {
            return 1;
        }
        entry.dwSize = sizeof(entry);
    }

    return 0;
}

static unsigned long count(void *snapshot)
{
    unsigned long programs = 0;
    int more;

    entry.dwSize = sizeof(entry);
    for (more = Process32First(snapshot, &entry); more; more = Process32Next(snapshot, &entry)) {
        programs++;
        entry.dwSize = sizeof(entry);
    }

    return programs;
}

static unsigned long __stdcall waiter(void *parameter)
{
    (void) parameter;
    WaitForSingleObject(go, INFINITE);

    return 0;
}

/* Sizes: the fixed part alone, more than the entry, and less than it. */
static int sizes_right(void *snapshot)
{
    unsigned long i;
    int fixed;
    int more_than;
    int less;

    for (i = 0; i < sizeof(entry.szExeFile); i++) {
        entry.szExeFile[i] = 'Z';
    }
    entry.dwSize = ENTRY_FIXED;
    fixed = Process32First(snapshot, &entry) && entry.dwSize == ENTRY_FIXED &&
            entry.th32ProcessID != 0 && entry.szExeFile[0] == 'Z';
    entry.dwSize = sizeof(entry) + 104;
    more_than = Process32First(snapshot, &entry) && entry.dwSize == sizeof(entry);
    entry.dwSize = sizeof(entry) - 1;
    SetLastError(0);
    less = !Process32First(snapshot, &entry) && GetLastError() == ERROR_INVALID_PARAMETER;
    SetLastError(0);
    less = less && !Process32First(snapshot, 0) && GetLastError() == ERROR_INVALID_PARAMETER;

    return fixed && more_than && less;
}

/* Past the last program: the entry after dwSize cleared, no more files. */
static int end_right(void *snapshot)
{
    unsigned long programs = count(snapshot);
    unsigned long i;
    int cleared = 1;

    entry.cntThreads = 7;
    entry.szExeFile[0] = 'Z';
    entry.dwSize = sizeof(entry);
    SetLastError(0);
    if (Process32Next(snapshot, &entry) || GetLastError() != ERROR_NO_MORE_FILES) {
        return 0;
    }
    for (i = sizeof(entry.dwSize); i < sizeof(entry); i++) {
        cleared = cleared && ((const char *) &entry)[i] == 0;
    }

    return programs >= 2 && cleared && entry.dwSize == sizeof(entry);
}

void mainCRTStartup(void)
{
    static char command[] = "APP.EXE /child";
    unsigned long checks = 0;
    unsigned long self = GetCurrentProcessId();
    char path[260];
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION child;
    void *before;
    void *after;
    void *thread;
    void *none;

    go = CreateEventA(0, 1, 0, GO_EVENT);
    for (const char *line = GetCommandLineA(); *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c' && line[2] == 'h') {
            WaitForSingleObject(go, INFINITE);
            ExitProcess(0);
        }
    }

    /* Itself, with its one thread and its file. */
    GetModuleFileNameA(0, path, sizeof(path));
    before = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (before != INVALID_HANDLE_VALUE && find(before, self) && entry.cntThreads == 1 &&
        same(entry.szExeFile, path) && entry.cntUsage == 1 && entry.pcPriClassBase == 8 &&
        count(before) == 1) {
        checks |= APP_K32_TOOLHELP_SELF;
    }

    /* A child it started, its parent this program; a second thread of its own. */
    startup.cb = sizeof(startup);
    if (!CreateProcessA("C:\\APP.EXE", command, 0, 0, 0, 0, 0, 0, &startup, &child)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    thread = CreateThread(0, 0, waiter, 0, 0, 0);
    after = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (after != INVALID_HANDLE_VALUE && find(after, child.dwProcessId) &&
        entry.th32ParentProcessID == self && entry.cntThreads == 1 && same(entry.szExeFile, path)) {
        checks |= APP_K32_TOOLHELP_CHILD;
    }

    /* The later snapshot sees two threads; the earlier one is as it was. */
    if (find(after, self) && entry.cntThreads == 2 && find(before, self) &&
        entry.cntThreads == 1 && !find(before, child.dwProcessId)) {
        checks |= APP_K32_TOOLHELP_FROZEN;
    }

    if (sizes_right(after)) {
        checks |= APP_K32_TOOLHELP_SIZES;
    }
    if (end_right(after)) {
        checks |= APP_K32_TOOLHELP_END;
    }

    /* No processes asked for, none to walk; a closed snapshot names nothing. */
    none = CreateToolhelp32Snapshot(0, 0);
    entry.dwSize = sizeof(entry);
    SetLastError(0);
    int empty = none != INVALID_HANDLE_VALUE && !Process32First(none, &entry) &&
                GetLastError() == ERROR_NO_MORE_FILES;

    CloseHandle(none);
    CloseHandle(after);
    entry.dwSize = sizeof(entry);
    SetLastError(0);
    if (empty && CloseHandle(before) && !Process32First(before, &entry) &&
        GetLastError() == ERROR_INVALID_HANDLE) {
        checks |= APP_K32_TOOLHELP_CLOSED;
    }

    SetEvent(go);
    WaitForSingleObject(child.hProcess, INFINITE);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    CloseHandle(thread);
    CloseHandle(go);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
