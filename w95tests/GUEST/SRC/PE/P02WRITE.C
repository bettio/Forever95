/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

static const char message[] = "HELLO-WIN32\r\n";
static const char pass_line[] = "W95T|P02WRITE|PASS|bytes=13\r\n";
static const char fail_line[] = "W95T|P02WRITE|FAIL|check=1|reason=bytes\r\n";

void w95t_entry(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written = 0;
    const char *line;
    DWORD length = 0;

    WriteFile(out, message, sizeof(message) - 1, &written, NULL);
    if (written == sizeof(message) - 1) {
        line = pass_line;
    } else {
        line = fail_line;
    }
    while (line[length] != '\0') {
        length++;
    }
    WriteFile(out, line, length, &written, NULL);
    ExitProcess(written == length && line == pass_line ? 0 : 1);
}
