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

/* The class of a console's window (Q57CON), and how long init waits for it. */
#define CONSOLE_WINDOW_CLASS "tty"
#define WINDOW_TRIES 500
#define WINDOW_TRY_MS 10

typedef HWND(WINAPI *FindWindowAProcedure)(const char *lpClassName, const char *lpWindowName);
typedef BOOL(WINAPI *IsWindowVisibleProcedure)(HWND hWnd);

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

/*
 * The console's window comes up in a process of its own, beside init. A
 * shell started before it is shown would end up behind it, and lose the
 * keyboard to it, so init waits until it is. USER32 is loaded only here: a
 * kernel without a window system has none, and no window to wait for.
 */
static HWND console_window;

static void wait_for_window(void)
{
    HINSTANCE user32 = LoadLibraryA("USER32.DLL");

    if (user32 == 0) {
        return;
    }

    FindWindowAProcedure find = (FindWindowAProcedure) GetProcAddress(user32, "FindWindowA");
    IsWindowVisibleProcedure visible =
        (IsWindowVisibleProcedure) GetProcAddress(user32, "IsWindowVisible");

    if (find == 0 || visible == 0) {
        return;
    }
    for (int tries = 0; tries < WINDOW_TRIES; tries++) {
        HWND window = find(CONSOLE_WINDOW_CLASS, 0);

        if (window != 0 && visible(window)) {
            console_window = window;
            return;
        }
        Sleep(WINDOW_TRY_MS);
    }
}

HWND log_view_window(void)
{
    return console_window;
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
    wait_for_window();
}
