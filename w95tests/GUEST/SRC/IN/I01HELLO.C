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

/* Reads a name from standard input and greets it. Self-contained so its only
 * imports are the four stdin/stdout primitives, which makes it the smallest
 * useful ReadFile exercise for a fresh loader. */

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
    char name[128];
    DWORD got = 0;
    DWORD length = 0;
    DWORD written;
    BOOL ok;

    put(out, "Enter your name: ");
    ok = ReadFile(in, name, sizeof(name) - 1, &got, NULL);
    if (ok) {
        while (length < got && name[length] != '\r' && name[length] != '\n') {
            length++;
        }
    }
    name[length] = '\0';

    put(out, "Hello ");
    WriteFile(out, name, length, &written, NULL);
    put(out, " from the '95\r\n");

    put(out, "W95T|I01HELLO|");
    if (ok && length > 0) {
        put(out, "PASS|name=");
        WriteFile(out, name, length, &written, NULL);
        put(out, "\r\n");
        ExitProcess(0);
    }
    put(out, "FAIL|check=1|reason=empty\r\n");
    ExitProcess(1);
}
