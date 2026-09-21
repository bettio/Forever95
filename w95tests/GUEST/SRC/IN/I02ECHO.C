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

/* Copies standard input to standard output until end of input, then reports.
 * This mirrors the clone's redirected-input contract: a final read returns
 * TRUE with zero bytes. */

static void put(HANDLE out, const char *text)
{
    DWORD length = 0;
    DWORD written;

    while (text[length] != '\0') {
        length++;
    }
    WriteFile(out, text, length, &written, NULL);
}

static void put_u32(HANDLE out, DWORD value)
{
    char digits[10];
    int count = 0;
    DWORD written;

    if (value == 0) {
        put(out, "0");
        return;
    }
    while (value != 0) {
        digits[count++] = (char) ('0' + (value % 10));
        value /= 10;
    }
    while (count > 0) {
        char one = digits[--count];

        WriteFile(out, &one, 1, &written, NULL);
    }
}

void w95t_entry(void)
{
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    char buffer[512];
    DWORD got;
    DWORD written;
    DWORD total = 0;
    BOOL ok;

    for (;;) {
        ok = ReadFile(in, buffer, sizeof(buffer), &got, NULL);
        if (!ok || got == 0) {
            break;
        }
        WriteFile(out, buffer, got, &written, NULL);
        total += got;
    }
    put(out, "\r\nW95T|I02ECHO|");
    if (ok) {
        put(out, "PASS|bytes=");
        put_u32(out, total);
        put(out, "\r\n");
        ExitProcess(0);
    }
    put(out, "FAIL|check=1|reason=read\r\n");
    ExitProcess(1);
}
