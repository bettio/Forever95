/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The typed console program: shown with its window, it asks for a line and
 * reads it as Q57CON's reader thread did, cooked and echoed, says what it
 * read, and waits to read again, so that the window, holding the echo, can
 * be looked at. The keys are Q57CON's: a, b, c, Backspace, d, Enter.
 */

#include "app_support.h"

__declspec(dllimport) int __stdcall ReadConsoleA(void *hConsoleInput, void *lpBuffer,
                                                unsigned long nNumberOfCharsToRead,
                                                unsigned long *lpNumberOfCharsRead,
                                                void *lpReserved);

/* The second read returned, which nothing typed should make it do. */
#define EXIT_READ_AGAIN 1U

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    void *in = GetStdHandle(STD_INPUT_HANDLE);
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    char line[32];
    unsigned long count = 0;

    app_write_text(out, "Type: ");
    if (!ReadConsoleA(in, line, sizeof(line), &count, 0)) {
        count = 0;
    }
    app_write_text(out, "Read: ");
    app_write(out, line, count);
    ReadConsoleA(in, line, sizeof(line), &count, 0);
    ExitProcess(EXIT_READ_AGAIN);
}
