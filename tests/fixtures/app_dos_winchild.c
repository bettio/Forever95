/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WINCHILD: a Win32 console program a DOS program starts (ADR-324). It writes
 * its command line to its standard output, "WINCHILD|line=" and the line,
 * and ends with the number its first word after its own name gives, so its
 * starter can show where its output went and what 4Dh says of its end.
 */

#include "app_support.h"

__declspec(dllimport) char *__stdcall GetCommandLineA(void);

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    const char *word = line;
    unsigned int code = 0;
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);

    (void) app_write_text(out, "WINCHILD|line=");
    (void) app_write_text(out, line);
    (void) app_write(out, "\r\n", 2);
    while (*word != '\0' && *word != ' ') {
        word++;
    }
    while (*word == ' ') {
        word++;
    }
    while (*word >= '0' && *word <= '9') {
        code = code * 10U + (unsigned int) (*word - '0');
        word++;
    }
    ExitProcess(code);
}
