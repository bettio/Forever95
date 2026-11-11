/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The program gui.notepad_file runs after Windows 95's Notepad: it reads
 * C:\NOTE.TXT, which tests/disks/notepad.txt makes holding "Line one." and
 * which Notepad saved with "ok" typed at its start, and reports what it found
 * in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);

#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)

/* What Notepad wrote: its box's text, the file's line with "ok" before it. */
#define SAVED "okLine one.\r\n"
#define SAVED_LENGTH 13UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int saved_as_typed(void)
{
    char buffer[64];
    unsigned long got = 0;
    void *file;
    int right;

    CALL(file = CreateFileA("C:\\NOTE.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(right = ReadFile(file, buffer, sizeof(buffer), &got, 0));
    CALL(CloseHandle(file));
    return right && got == SAVED_LENGTH && app_bytes_equal(buffer, SAVED, SAVED_LENGTH);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (saved_as_typed()) {
        checks |= APP_NOTE_CHECK_SAVED;
    }
    if (stack_balanced) {
        checks |= APP_NOTE_CHECK_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
