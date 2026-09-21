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

/* Reads a line, upper-cases the ASCII letters itself, and writes it back:
 * input transformed, not merely relayed. */

static void put(HANDLE out, const char *text)
{
    DWORD length = 0;
    DWORD written;

    while (text[length] != '\0') {
        length++;
    }
    WriteFile(out, text, length, &written, NULL);
}

void w95t_entry(void)
{
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    char line[256];
    DWORD got = 0;
    DWORD length = 0;
    DWORD index;
    DWORD written;
    BOOL ok;

    ok = ReadFile(in, line, sizeof(line) - 1, &got, NULL);
    if (ok) {
        while (length < got && line[length] != '\r' && line[length] != '\n') {
            length++;
        }
    }
    for (index = 0; index < length; index++) {
        if (line[index] >= 'a' && line[index] <= 'z') {
            line[index] = (char) (line[index] - ('a' - 'A'));
        }
    }
    WriteFile(out, line, length, &written, NULL);
    put(out, "\r\n");
    put(out, "W95T|I03UPPER|");
    if (ok && length > 0) {
        put(out, "PASS|upper=");
        WriteFile(out, line, length, &written, NULL);
        put(out, "\r\n");
        ExitProcess(0);
    }
    put(out, "FAIL|check=1|reason=empty\r\n");
    ExitProcess(1);
}
