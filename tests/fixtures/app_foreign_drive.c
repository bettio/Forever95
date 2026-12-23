/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-269: a DOS program on C: started with CreateProcessA runs in the DOS
 * host, here the stand-in DOSHOST.EXE, each in a console of its own: a .COM
 * with a 600-byte command line, an MZ program, and the MZ stub of an LE one.
 * While each runs, Toolhelp shows its program's path and its file can be
 * opened for writing, since nothing holds it; then the host's own checks come
 * back in its exit code. With NO_HOST there is no DOSHOST.EXE anywhere, and
 * the start answers 193 as before, and with NO_HOST=2 a 16-bit Windows program
 * answers it in a kernel with no window system. With CATALOG the .COM is one
 * of the boot's modules, with no drive: the host has no file to compare its
 * program with. With NE_CASE a 16-bit Windows program runs in the stand-in
 * W16HOST.EXE, and its file is held while it runs; and ShellExecuteA runs a
 * .COM as it runs an .EXE. Each check is a bit of the exit code (ADR-029).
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

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
#ifdef NE_CASE
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
#endif
#ifndef NO_HOST
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall ResetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) void *__stdcall CreateToolhelp32Snapshot(unsigned long dwFlags,
                                                               unsigned long th32ProcessID);
__declspec(dllimport) int __stdcall Process32First(void *hSnapshot, PROCESSENTRY32 *lppe);
__declspec(dllimport) int __stdcall Process32Next(void *hSnapshot, PROCESSENTRY32 *lppe);
#endif

#define CREATE_NEW_CONSOLE 0x10UL
#define ERROR_BAD_EXE_FORMAT 193UL
#define INFINITE 0xFFFFFFFFUL
#define GENERIC_WRITE 0x40000000UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define TH32CS_SNAPPROCESS 0x2UL
#define LONG_LINE 600UL
#define ERROR_INVALID_PARAMETER 87UL
#define SE_ERR_ACCESSDENIED 5UL

/* The host's checks, all passed, and the kinds 0xF029 answers. */
#define HOST_ALL 0x3FUL
#define HOST_BYTES 0x02UL
#define HOST_COMMAND_LINE 0x10UL
#define KIND_DOS 1UL
#define KIND_COM 2UL
#define KIND_NE 3UL

#if defined(NO_HOST) && NO_HOST == 2
#define NO_HOST_PROGRAM "C:\\FOREIGN\\HELLO16.EXE"
#else
#define NO_HOST_PROGRAM "C:\\FOREIGN\\HELLO.COM"
#endif

static char line[LONG_LINE + 1];

static int start(const char *program, int long_tail, PROCESS_INFORMATION *information)
{
    STARTUPINFOA startup;
    unsigned long length = app_strlen(program);

    app_fill(line, 0, sizeof(line));
    for (unsigned long at = 0; at < length; at++) {
        line[at] = program[at];
    }
    if (long_tail) {
        line[length] = ' ';
        app_fill(line + length + 1, 'a', LONG_LINE - 3UL - length - 1UL);
        line[LONG_LINE - 3] = 'E';
        line[LONG_LINE - 2] = 'N';
        line[LONG_LINE - 1] = 'D';
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);

    return CreateProcessA(0, line, 0, 0, 0, CREATE_NEW_CONSOLE, 0, 0, &startup, information);
}

#ifdef NE_CASE
/* The program's name, a blank and 'a's: a line @p total characters long. */
static void line_of(const char *program, unsigned long total)
{
    unsigned long length = app_strlen(program);

    app_fill(line, 0, sizeof(line));
    for (unsigned long at = 0; at < length; at++) {
        line[at] = program[at];
    }
    line[length] = ' ';
    app_fill(line + length + 1, 'a', total - length - 1);
}

/*
 * W3: a 16-bit program WinExec'd from 32-bit code with a 167-character line
 * is refused, and one with 70 starts. CreateProcessA says 87 here, and
 * ShellExecuteA SE_ERR_ACCESSDENIED, as for every error it has no answer of
 * its own for (ADR-664). The stand-in host knows only its own two lines, so
 * the 70 leave its command-line bit unset.
 */
static int ne_tail_right(void *go)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION information;
    unsigned long code = 0;
    int refused;
    int started;
    unsigned long shell;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    line_of("C:\\FOREIGN\\HELLO16.EXE", 167);
    refused = !CreateProcessA(0, line, 0, 0, 0, CREATE_NEW_CONSOLE, 0, 0, &startup, &information) &&
              GetLastError() == ERROR_INVALID_PARAMETER;
    shell = (unsigned long) ShellExecuteA(0, "open", "C:\\FOREIGN\\HELLO16.EXE", line + 23, 0, 1);
    line_of("C:\\FOREIGN\\HELLO16.EXE", 70);
    started = CreateProcessA(0, line, 0, 0, 0, CREATE_NEW_CONSOLE, 0, 0, &startup, &information);
    if (started) {
        SetEvent(go);
        WaitForSingleObject(information.hProcess, INFINITE);
        GetExitCodeProcess(information.hProcess, &code);
        ResetEvent(go);
        CloseHandle(information.hThread);
        CloseHandle(information.hProcess);
    }

    return refused && shell == SE_ERR_ACCESSDENIED && started &&
           code == ((KIND_NE << 8) | (HOST_ALL & ~HOST_COMMAND_LINE));
}
#endif

#ifndef NO_HOST
static int listed(unsigned long pid, const char *program)
{
    PROCESSENTRY32 entry;
    void *snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    int found = 0;

    if (snapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    entry.dwSize = sizeof(entry);
    for (int more = Process32First(snapshot, &entry); more; more = Process32Next(snapshot, &entry)) {
        if (entry.th32ProcessID == pid) {
            found = app_text_equal(entry.szExeFile, program);
        }
    }
    CloseHandle(snapshot);

    return found;
}

#ifndef CATALOG
static int writable(const char *program)
{
    void *file = CreateFileA(program, GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CloseHandle(file);

    return 1;
}
#endif

/* The host's exit code, once Toolhelp and the file were looked at while it ran; 0 on any miss. */
static unsigned long run(void *go, const char *program, int long_tail, int *seen)
{
    PROCESS_INFORMATION information;
    unsigned long code = 0;

    if (!start(program, long_tail, &information)) {
        *seen = 0;
        return 0;
    }
#if defined(CATALOG)
    *seen = *seen && listed(information.dwProcessId, program);
#elif defined(NE_CASE)
    *seen = *seen && listed(information.dwProcessId, program) && !writable(program);
#else
    *seen = *seen && listed(information.dwProcessId, program) && writable(program);
#endif
    SetEvent(go);
    WaitForSingleObject(information.hProcess, INFINITE);
    GetExitCodeProcess(information.hProcess, &code);
    ResetEvent(go);
    CloseHandle(information.hThread);
    CloseHandle(information.hProcess);

    return code;
}
#endif

void mainCRTStartup(void)
{
    unsigned long checks = 0;

#ifdef NO_HOST
    PROCESS_INFORMATION information;

    if (!start(NO_HOST_PROGRAM, 0, &information) && GetLastError() == ERROR_BAD_EXE_FORMAT) {
        checks |= APP_FDRV_NO_HOST;
    }
#elif defined(NE_CASE)
    int seen = 1;
    void *go = CreateEventA(0, 1, 0, "FOREIGN_GO");

    if (run(go, "C:\\FOREIGN\\HELLO16.EXE", 0, &seen) == ((KIND_NE << 8) | HOST_ALL) && seen) {
        checks |= APP_FDRV_NE;
    }
    if (ne_tail_right(go)) {
        checks |= APP_FDRV_NE_TAIL;
    }
    /* The host waits for FOREIGN_GO, then ends by itself. */
    SetEvent(go);
    if ((unsigned long) ShellExecuteA(0, "open", "C:\\FOREIGN\\HELLO.COM", 0, 0, 1) > 32UL) {
        checks |= APP_FDRV_SHELL_COM;
    }
    Sleep(200);
    CloseHandle(go);
#elif defined(CATALOG)
    int seen = 1;
    void *go = CreateEventA(0, 1, 0, "FOREIGN_GO");

    if (run(go, "C:\\HELLO.COM", 0, &seen) == ((KIND_COM << 8) | (HOST_ALL & ~HOST_BYTES)) &&
        seen) {
        checks |= APP_FDRV_CATALOG;
    }
    CloseHandle(go);
#else
    int seen = 1;
    void *go = CreateEventA(0, 1, 0, "FOREIGN_GO");

    if (run(go, "C:\\FOREIGN\\HELLO.COM", 1, &seen) == ((KIND_COM << 8) | HOST_ALL)) {
        checks |= APP_FDRV_COM;
    }
    if (run(go, "C:\\FOREIGN\\HELLO.EXE", 0, &seen) == ((KIND_DOS << 8) | HOST_ALL)) {
        checks |= APP_FDRV_MZ;
    }
    if (run(go, "C:\\FOREIGN\\LE.EXE", 0, &seen) == ((KIND_DOS << 8) | HOST_ALL)) {
        checks |= APP_FDRV_LE;
    }
    if (seen) {
        checks |= APP_FDRV_SEEN;
    }
    CloseHandle(go);
#endif

    ExitProcess(APP_CHECKS_STATUS(checks));
}
