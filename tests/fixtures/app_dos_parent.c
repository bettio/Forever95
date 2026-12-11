/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A console program that starts the DOS programs on C:, as Windows 95's
 * Q101DCOC did: each runs in the DOS host from C:\WINDOWS\SYSTEM, in this
 * program's own console, whose title it leaves alone, and its exit code
 * comes back, 7 for HELLO.COM and 8 for HELLO.EXE (W1 §8; ADR-273), and
 * whole past 7Fh: 80h and FFh. A program's form decides how it runs, not its
 * name: HELLO.EXE's bytes named HELLOM.COM, given a file as its output,
 * write HELLO's line into it as an MZ program does, where a .COM would keep
 * to its console, and HELLO.COM's named HELLOC.EXE do not start,
 * CreateProcessA failing with 193, as D1 measured (ADR-307). It reports in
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

typedef struct
{
    unsigned long nLength;
    void *lpSecurityDescriptor;
    int bInheritHandle;
} SECURITY_ATTRIBUTES;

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
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  SECURITY_ATTRIBUTES *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead, void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall GetConsoleTitleA(char *lpConsoleTitle,
                                                               unsigned long nSize);

#define WAIT_OBJECT_0 0UL
#define CHILD_WAIT 30000UL
#define CHILD_FAILED 0xFFFFFFFFUL
#define ERROR_BAD_EXE_FORMAT 193UL
#define STARTF_USESTDHANDLES 0x100UL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_BOTH 3UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) (-1))
#define HELLO_TEXT "Hello, world!\r\n"
#define MZ_NAMED_COM_OUTPUT "C:\\HELLOM.TXT"

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned long start_error;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The program on C: run to its end; its exit code. */
static unsigned long run(const char *command)
{
    static char line[64];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    unsigned long at = 0;
    int ok;

    while (command[at] != '\0' && at + 1 < sizeof(line)) {
        line[at] = command[at];
        at++;
    }
    line[at] = '\0';
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        CALL(start_error = GetLastError());
        return CHILD_FAILED;
    }
    CALL(ok = WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0);
    if (ok) {
        CALL(GetExitCodeProcess(process.hProcess, &code));
    }
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return code;
}

/* HELLOM.COM given a file as its output: what it wrote there, and that it ended with HELLO.EXE's 8. */
static int mz_named_com_redirects(void)
{
    static char line[] = "C:\\DOS\\HELLOM.COM";
    SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, 1};
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    unsigned long got = 0;
    char text[32];
    void *file;
    int ok;

    CALL(file = CreateFileA(MZ_NAMED_COM_OUTPUT, GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, &inherited,
                            CREATE_ALWAYS, 0, 0));
    if (file == INVALID_HANDLE) {
        return 0;
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = file;
    startup.hStdError = file;
    CALL(ok = CreateProcessA(0, line, 0, 0, 1, 0, 0, 0, &startup, &process));
    if (ok) {
        CALL(ok = WaitForSingleObject(process.hProcess, CHILD_WAIT) == WAIT_OBJECT_0);
        CALL(ok = ok && GetExitCodeProcess(process.hProcess, &code) && code == 8);
        CALL(CloseHandle(process.hThread));
        CALL(CloseHandle(process.hProcess));
    }
    CALL(CloseHandle(file));
    CALL(file = CreateFileA(MZ_NAMED_COM_OUTPUT, GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0));
    if (file == INVALID_HANDLE) {
        return 0;
    }
    app_fill(text, 0, sizeof(text));
    CALL(ReadFile(file, text, sizeof(text) - 1, &got, 0));
    CALL(CloseHandle(file));

    return ok && got == sizeof(HELLO_TEXT) - 1 && app_text_equal(text, HELLO_TEXT);
}

void mainCRTStartup(void)
{
    char before[32];
    char after[32];
    unsigned long checks = 0;

    /* GetConsoleTitleA leaves no room for a terminator: one is kept back. */
    app_fill(before, 0, sizeof(before));
    app_fill(after, 0, sizeof(after));
    CALL(GetConsoleTitleA(before, sizeof(before) - 1));
    if (run("C:\\DOS\\HELLO.COM") == 7) {
        checks |= APP_DOS_PARENT_COM;
    }
    if (run("C:\\DOS\\HELLO.EXE") == 8) {
        checks |= APP_DOS_PARENT_MZ;
    }
    if (run("C:\\DOS\\EX80.COM") == 0x80 && run("C:\\DOS\\EXFF.COM") == 0xFF) {
        checks |= APP_DOS_PARENT_HIGH_CODES;
    }
    if (mz_named_com_redirects()) {
        checks |= APP_DOS_PARENT_MZ_NAMED_COM;
    }
    if (run("C:\\DOS\\HELLOC.EXE") == CHILD_FAILED && start_error == ERROR_BAD_EXE_FORMAT) {
        checks |= APP_DOS_PARENT_COM_NAMED_EXE;
    }
    CALL(GetConsoleTitleA(after, sizeof(after) - 1));
    if (app_text_equal(after, before) && app_text_equal(after, "APP")) {
        checks |= APP_DOS_PARENT_TITLE;
    }
    if (stack_balanced) {
        checks |= APP_DOS_PARENT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
