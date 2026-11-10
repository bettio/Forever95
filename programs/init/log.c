/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The kernel log in init's console: a thread that waits for each new part of
 * the log and writes it there, from the boot's first line on.
 */

#include "init.h"

#define LOG_CHUNK 128

static DWORD WINAPI show_log(void *output)
{
    static char chunk[LOG_CHUNK];

    for (;;) {
        DWORD got = init_log_read(chunk, sizeof(chunk));
        DWORD written;

        if (got != 0) {
            WriteConsoleA(output, chunk, got, &written, 0);
        }
    }
}

void log_view_start(void)
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    DWORD id;

    if (!GetConsoleMode(output, &mode)) {
        return;
    }
    SetConsoleTitleA("Forever95");
    CloseHandle(CreateThread(0, 0, show_log, output, 0, &id));
}
