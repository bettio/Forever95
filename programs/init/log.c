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
 * the log and writes it there, from the boot's first line on. The console is
 * the one the boot shows when its command line asks for the messages, or one
 * that init opens when they are asked for later (ADR-800).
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

/* Whether the log is written to a console, and that console's window once it is shown. */
static BOOL log_shown;
static HWND console_window;

static void start_log(HANDLE output)
{
    DWORD id;

    SetConsoleTitleA("Forever95");
    CloseHandle(CreateThread(0, 0, show_log, output, 0, &id));
    log_shown = TRUE;
}

/*
 * USER32 is loaded only here: a kernel without a window system has none, and
 * no window to look for.
 */
BOOL log_view_shown(void)
{
    HINSTANCE user32 = log_shown ? LoadLibraryA("USER32.DLL") : 0;

    if (user32 == 0) {
        return FALSE;
    }

    FindWindowAProcedure find = (FindWindowAProcedure) GetProcAddress(user32, "FindWindowA");
    IsWindowVisibleProcedure visible =
        (IsWindowVisibleProcedure) GetProcAddress(user32, "IsWindowVisible");
    HWND window = find != 0 && visible != 0 ? find(CONSOLE_WINDOW_CLASS, 0) : 0;

    console_window = window != 0 && visible(window) ? window : 0;

    return console_window != 0;
}

/*
 * The console's window comes up in a process of its own, beside init. A
 * shell started before it is shown would end up behind it, and lose the
 * keyboard to it, so init waits until it is.
 */
void log_view_wait(void)
{
    if (LoadLibraryA("USER32.DLL") == 0) {
        return;
    }
    for (int tries = 0; tries < WINDOW_TRIES && !log_view_shown(); tries++) {
        Sleep(WINDOW_TRY_MS);
    }
}

HWND log_view_window(void)
{
    return console_window;
}

/*
 * The boot gave init a console it does not show, and one that has a console
 * is refused another. Init keeps the standard handles it was started with, so
 * the new console is not sent to the serial line, where the log goes by itself.
 */
BOOL log_view_open(void)
{
    HANDLE output;

    if (log_shown) {
        return TRUE;
    }
    FreeConsole();
    if (!AllocConsole()) {
        return FALSE;
    }
    output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    if (output == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    start_log(output);

    return TRUE;
}

void log_view_start(void)
{
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;

    if (!GetConsoleMode(output, &mode)) {
        return;
    }
    start_log(output);
    log_view_wait();
}
