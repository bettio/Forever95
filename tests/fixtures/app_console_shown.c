/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shown console program: started on a console it shows, its standard
 * output and error are the console's screen buffer, which it reads its own
 * line back from, and its standard input is the console's, or the bytes the
 * boot gave it when there were some, as a redirected file. What it writes
 * reaches the serial line too, a half line at its end included, which the
 * test reads. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall GetConsoleMode(void *hConsoleHandle, unsigned long *lpMode);
__declspec(dllimport) unsigned long __stdcall GetConsoleTitleA(char *lpConsoleTitle,
                                                               unsigned long nSize);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterA(void *hConsoleOutput,
                                                                char *lpCharacter,
                                                                unsigned long nLength,
                                                                unsigned long dwReadCoord,
                                                                unsigned long *lpRead);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define FILE_TYPE_CHAR 2UL
#define ERROR_INVALID_HANDLE 6

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same(const char *a, const char *b, unsigned long count)
{
    unsigned long i;

    for (i = 0; i < count; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }

    return 1;
}

static int write_text(void *handle, const char *text, unsigned long count)
{
    unsigned long written = 0;
    int ok;

    CALL(ok = WriteFile(handle, text, count, &written, 0));

    return ok && written == count;
}

/* The two outputs are the console's screen buffer, under two values. */
static int outputs_right(void)
{
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    void *err = GetStdHandle(STD_ERROR_HANDLE);
    unsigned long mode = 0;
    unsigned long count = 0;
    unsigned long type;
    char row[12];
    int ok;
    int right;

    CALL(type = GetFileType(out));
    right = type == FILE_TYPE_CHAR && out != err;
    CALL(ok = GetConsoleMode(out, &mode));
    right = right && ok && mode == 3;
    CALL(ok = GetConsoleMode(err, &mode));
    right = right && ok && mode == 3;
    right = right && write_text(out, "SHOWN LINE\r\n", 12) && write_text(err, "ERR\r\n", 5);
    CALL(ok = ReadConsoleOutputCharacterA(out, row, 10, 0, &count));

    return right && ok && count == 10 && same(row, "SHOWN LINE", 10);
}

/* The console's own input, in its first mode. */
static int input_console(void)
{
    unsigned long mode = 0;
    int ok;

    CALL(ok = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode));

    return ok && mode == 0x17;
}

/* The boot's bytes, read as a file is: no console calls on them. */
static int input_file(void)
{
    void *in = GetStdHandle(STD_INPUT_HANDLE);
    unsigned long mode = 9;
    unsigned long count = 0;
    char bytes[8];
    int ok;
    int right;

    CALL(ok = GetConsoleMode(in, &mode));
    right = !ok && GetLastError() == ERROR_INVALID_HANDLE;
    CALL(ok = ReadFile(in, bytes, 5, &count, 0));

    return right && ok && count == 5 && same(bytes, "piped", 5);
}

static int title_right(void)
{
    char title[8];
    unsigned long count;

    CALL(count = GetConsoleTitleA(title, sizeof(title)));

    return count == 3 && same(title, "APP", 4);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (outputs_right()) {
        checks |= APP_SHOWN_OUTPUTS;
    }
    if (input_console()) {
        checks |= APP_SHOWN_INPUT_CONSOLE;
    } else if (input_file()) {
        checks |= APP_SHOWN_INPUT_FILE;
    }
    if (title_right()) {
        checks |= APP_SHOWN_TITLE;
    }
    if (write_text(GetStdHandle(STD_OUTPUT_HANDLE), "HALF", 4)) {
        checks |= APP_SHOWN_HALF;
    }
    if (stack_balanced) {
        checks |= APP_SHOWN_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
