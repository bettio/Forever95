/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A shell INIT.EXE starts, which shares init's console and reads back what
 * init shows there (ADR-174): the kernel log from the boot's first line, and
 * the line init logged as it started this program, once its log thread has
 * caught up. The console's window is already shown as it starts, since init
 * waits for it, so that the shell's own window comes up in front. It reports
 * what it found in its exit status (ADR-029), which init logs: 0 when all
 * held.
 */

#include "app_support.h"

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define FILE_SHARE_WRITE 0x00000002UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)

#define COLUMNS 80UL
#define ROWS 25UL
#define TRIES 50UL
#define TRY_MS 100UL

#define FAIL_NO_CONSOLE 0x01UL
#define FAIL_BOOT_LINE 0x02UL
#define FAIL_START_LINE 0x04UL
#define FAIL_NO_WINDOW 0x08UL

#define BOOT_LINE "BOOT: entered"
#define START_LINE "INIT: starting INITSHOW.EXE"

typedef struct
{
    short X;
    short Y;
} COORD;

__declspec(dllimport) void *__stdcall CreateFileA(const char *, unsigned long, unsigned long,
                                                  void *, unsigned long, unsigned long, void *);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterA(void *, char *, unsigned long,
                                                                COORD, unsigned long *);
__declspec(dllimport) void __stdcall Sleep(unsigned long);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int);
__declspec(dllimport) void *__stdcall FindWindowA(const char *, const char *);
__declspec(dllimport) int __stdcall IsWindowVisible(void *);

static int row_is(void *output, unsigned long row, const char *text)
{
    char line[COLUMNS];
    unsigned long got = 0;
    COORD at = {0, (short) row};
    unsigned long length = app_strlen(text);

    return ReadConsoleOutputCharacterA(output, line, length, at, &got) && got == length &&
           app_bytes_equal(line, text, length);
}

static int any_row_is(void *output, const char *text)
{
    for (unsigned long row = 0; row < ROWS; row++) {
        if (row_is(output, row, text)) {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    void *output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    void *window = FindWindowA("tty", 0);
    unsigned long failures = 0;
    unsigned long tries = 0;

    if (window == 0 || !IsWindowVisible(window)) {
        failures |= FAIL_NO_WINDOW;
    }
    if (output == INVALID_HANDLE) {
        ExitProcess(failures | FAIL_NO_CONSOLE);
    }

    /* Init's log thread writes when the scheduler lets it, perhaps after this starts. */
    while (!any_row_is(output, START_LINE) && tries < TRIES) {
        Sleep(TRY_MS);
        tries++;
    }
    if (!row_is(output, 0, BOOT_LINE)) {
        failures |= FAIL_BOOT_LINE;
    }
    if (!any_row_is(output, START_LINE)) {
        failures |= FAIL_START_LINE;
    }

    ExitProcess(failures);
}
