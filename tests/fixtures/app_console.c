/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console program: a console program has a console of its own, which
 * its standard handles do not reach (they went where TSTRUN's redirections
 * took them on Windows 95), and which CONIN$ and CONOUT$ open. Their type,
 * the modes as Q57CON set and read them, text written onto the screen
 * buffer by WriteConsoleA and WriteFile, each handle refused the other
 * way, and a closed handle refused. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall GetConsoleMode(void *hConsoleHandle, unsigned long *lpMode);
__declspec(dllimport) int __stdcall SetConsoleMode(void *hConsoleHandle, unsigned long dwMode);
__declspec(dllimport) int __stdcall WriteConsoleA(void *hConsoleOutput, const void *lpBuffer,
                                                  unsigned long nNumberOfCharsToWrite,
                                                  unsigned long *lpNumberOfCharsWritten,
                                                  void *lpReserved);
__declspec(dllimport) int __stdcall GetNumberOfConsoleInputEvents(void *hConsoleInput,
                                                                  unsigned long *lpNumber);
__declspec(dllimport) int __stdcall PeekConsoleInputA(void *hConsoleInput, void *lpBuffer,
                                                      unsigned long nLength,
                                                      unsigned long *lpNumberOfEventsRead);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 1UL
#define FILE_SHARE_WRITE 2UL
#define OPEN_EXISTING 3UL
#define FILE_TYPE_CHAR 2UL
#define INVALID_HANDLE ((void *) -1)
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87
/* A last error no call here sets, to tell "kept" from "set". */
#define KEPT 0xF00DUL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;
static void *console_in = INVALID_HANDLE;
static void *console_out = INVALID_HANDLE;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int failed_with(int answer, unsigned long error)
{
    return !answer && GetLastError() == error;
}

static void *open_console(const char *name)
{
    void *handle;

    CALL(handle = CreateFileA(name, GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0));

    return handle;
}

/* Q57CON open: both names open, the last error kept, as character files. */
static int open_right(void)
{
    unsigned long type;
    void *again;
    int right;

    SetLastError(KEPT);
    console_out = open_console("CONOUT$");
    right = console_out != INVALID_HANDLE && GetLastError() == KEPT;
    console_in = open_console("CONIN$");
    right = right && console_in != INVALID_HANDLE && GetLastError() == KEPT;
    CALL(type = GetFileType(console_out));
    right = right && type == FILE_TYPE_CHAR;
    CALL(type = GetFileType(console_in));
    right = right && type == FILE_TYPE_CHAR;
    again = open_console("conout$");
    right = right && again != INVALID_HANDLE && again != console_out;
    CALL(right = right && CloseHandle(again));

    return right;
}

static int mode_set(void *handle, unsigned long mode, int answer, unsigned long error,
                    unsigned long back)
{
    unsigned long read_back = 0xFFFF;
    int ok;

    SetLastError(KEPT);
    CALL(ok = SetConsoleMode(handle, mode));
    if (ok != answer || GetLastError() != error) {
        return 0;
    }
    CALL(ok = GetConsoleMode(handle, &read_back));

    return ok && read_back == back;
}

/* Q57CON mode and setmode, case by case. */
static int modes_right(void)
{
    unsigned long mode = 0;
    unsigned long events = 9;
    int ok;
    int right;

    CALL(ok = GetConsoleMode(console_in, &mode));
    right = ok && mode == 0x17;
    CALL(ok = GetConsoleMode(console_out, &mode));
    right = right && ok && mode == 0x3;
    CALL(ok = GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    right = right && mode_set(console_in, 0x0, 1, ERROR_INVALID_HANDLE, 0x0);
    right = right && mode_set(console_in, 0x2, 1, ERROR_INVALID_HANDLE, 0x2);
    right = right && mode_set(console_in, 0x4, 0, ERROR_INVALID_PARAMETER, 0x2);
    right = right && mode_set(console_in, 0x80, 0, ERROR_INVALID_PARAMETER, 0x2);
    right = right && mode_set(console_in, 0x17, 1, ERROR_INVALID_HANDLE, 0x17);
    right = right && mode_set(console_out, 0x0, 1, KEPT, 0x0);
    right = right && mode_set(console_out, 0x3, 1, KEPT, 0x3);
    right = right && mode_set(console_out, 0x4, 0, ERROR_INVALID_PARAMETER, 0x3);
    CALL(ok = GetNumberOfConsoleInputEvents(console_in, &events));
    right = right && ok && events == 0;
    events = 9;
    CALL(ok = PeekConsoleInputA(console_in, &mode, 1, &events));

    return right && ok && events == 0;
}

/* Q57CON wcon and wfile: every byte taken, the last error kept; each handle refuses the other way. */
static int write_right(void)
{
    static const char text1[] = "Hello\r\nTab\there\a!\bX\r\n";
    static const char text2[] = "Written by WriteFile\nLF only\r\n";
    unsigned long count = 0;
    char byte;
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = WriteConsoleA(console_out, text1, sizeof(text1) - 1, &count, 0));
    right = ok && count == sizeof(text1) - 1 && GetLastError() == KEPT;
    count = 0;
    CALL(ok = WriteFile(console_out, text2, sizeof(text2) - 1, &count, 0));
    right = right && ok && count == sizeof(text2) - 1 && GetLastError() == KEPT;
    CALL(ok = WriteConsoleA(console_in, "x", 1, &count, 0));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = WriteFile(console_in, "x", 1, &count, 0));
    right = right && failed_with(ok, ERROR_ACCESS_DENIED);
    CALL(ok = ReadFile(console_out, &byte, 1, &count, 0));

    return right && failed_with(ok, ERROR_ACCESS_DENIED);
}

/* A closed handle names nothing, the last error kept by the close. */
static int close_right(void)
{
    unsigned long count = 0;
    int ok;
    int right;

    SetLastError(KEPT);
    CALL(ok = CloseHandle(console_out));
    right = ok && GetLastError() == KEPT;
    CALL(ok = WriteConsoleA(console_out, "x", 1, &count, 0));
    right = right && failed_with(ok, ERROR_INVALID_HANDLE);
    CALL(ok = CloseHandle(console_in));

    return right && ok;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (open_right()) {
        checks |= APP_CONSOLE_OPEN;
    }
    if (modes_right()) {
        checks |= APP_CONSOLE_MODES;
    }
    if (write_right()) {
        checks |= APP_CONSOLE_WRITE;
    }
    if (close_right()) {
        checks |= APP_CONSOLE_CLOSE;
    }
    if (stack_balanced) {
        checks |= APP_CONSOLE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
