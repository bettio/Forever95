/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A shell INIT.EXE starts, a console program, which has a console of its own
 * and reads back what init shows in its (ADR-174): the kernel log from the
 * boot's first line, and the line init logged as it started this program, once
 * its log thread has caught up. It reads it through a copy of the handle that
 * init itself writes to. Init's window is already shown as it starts, since
 * init waits for it, so that the shell's own window comes up in front, and no
 * boot window is beside it. It reports what it found in its exit status
 * (ADR-029), which init logs: 0 when all held.
 *
 * Built with AFTER_ESC, for a boot that shows its window and no messages
 * (ADR-800), it is a windowed program, which has no console of its own and
 * which init waits for. The console it looks for is the one Esc opens there.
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
#define FAIL_SHARED 0x10UL
#define FAIL_BOOT_WINDOW 0x20UL

#define PROCESS_DUP_HANDLE 0x0040UL
#define DUPLICATE_SAME_ACCESS 0x0002UL
#define TH32CS_SNAPPROCESS 0x0002UL

/* A handle's place in its table, and how often that place was taken before, as KERNEL32 has them. */
#define HANDLES 128UL
#define GENERATIONS 4UL
#define HANDLE_VALUE(generation, place) ((generation) << 12 | (0x104UL + 4UL * (place)))

#define BOOT_LINE "BOOT: entered"
#define START_LINE "INIT: starting INITSHOW.EXE"

typedef struct
{
    short X;
    short Y;
} COORD;

typedef struct
{
    unsigned long dwSize;
    unsigned long cntUsage;
    unsigned long th32ProcessID;
    unsigned long th32DefaultHeapID;
    unsigned long th32ModuleID;
    unsigned long cntThreads;
    unsigned long th32ParentProcessID;
    long pcPriClassBase;
    unsigned long dwFlags;
    char szExeFile[260];
} PROCESSENTRY32;

__declspec(dllimport) void *__stdcall CreateFileA(const char *, unsigned long, unsigned long,
                                                  void *, unsigned long, unsigned long, void *);
__declspec(dllimport) int __stdcall ReadConsoleOutputCharacterA(void *, char *, unsigned long,
                                                                COORD, unsigned long *);
__declspec(dllimport) void *__stdcall CreateToolhelp32Snapshot(unsigned long, unsigned long);
__declspec(dllimport) int __stdcall Process32First(void *, PROCESSENTRY32 *);
__declspec(dllimport) int __stdcall Process32Next(void *, PROCESSENTRY32 *);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) void *__stdcall OpenProcess(unsigned long, int, unsigned long);
__declspec(dllimport) int __stdcall DuplicateHandle(void *, void *, void *, void **, unsigned long,
                                                    int, unsigned long);
__declspec(dllimport) int __stdcall CloseHandle(void *);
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

/* Who started this program: init. */
static void *open_init(void)
{
    static PROCESSENTRY32 entry;
    void *snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    unsigned long parent = 0;

    entry.dwSize = sizeof(entry);
    for (int more = Process32First(snapshot, &entry); more; more = Process32Next(snapshot, &entry)) {
        if (entry.th32ProcessID == GetCurrentProcessId()) {
            parent = entry.th32ParentProcessID;
        }
    }
    CloseHandle(snapshot);

    return OpenProcess(PROCESS_DUP_HANDLE, 0, parent);
}

/* A copy of the handle by which init writes to its console, whose first row is the log's. */
static void *init_console(void)
{
    void *init = open_init();

    for (unsigned long i = 0; i < GENERATIONS * HANDLES; i++) {
        void *copy;

        if (!DuplicateHandle(init, (void *) HANDLE_VALUE(i / HANDLES, i % HANDLES),
                             GetCurrentProcess(), &copy, 0, 0, DUPLICATE_SAME_ACCESS)) {
            continue;
        }
        if (row_is(copy, 0, BOOT_LINE)) {
            return copy;
        }
        CloseHandle(copy);
    }

    return INVALID_HANDLE;
}

#ifdef AFTER_ESC
/* The messages come up while this runs, and the boot window goes once they are there. */
static void wait_for_messages(void)
{
    for (unsigned long tries = 0; tries < TRIES; tries++) {
        void *window = FindWindowA("tty", "Forever95");

        if (window != 0 && IsWindowVisible(window) && FindWindowA("Forever95Boot", 0) == 0) {
            break;
        }
        Sleep(TRY_MS);
    }
}
#endif

void mainCRTStartup(void)
{
#ifdef AFTER_ESC
    wait_for_messages();
#endif

    void *own = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    void *window = FindWindowA("tty", "Forever95");
    unsigned long failures = 0;
    unsigned long tries = 0;

    if (window == 0 || !IsWindowVisible(window)) {
        failures |= FAIL_NO_WINDOW;
    }
    if (FindWindowA("Forever95Boot", 0) != 0) {
        failures |= FAIL_BOOT_WINDOW;
    }

    void *output = init_console();

    /*
     * Init's log thread writes when the scheduler lets it, perhaps after its
     * window is up, and perhaps after this starts.
     */
    while (output == INVALID_HANDLE && tries < TRIES) {
        Sleep(TRY_MS);
        tries++;
        output = init_console();
    }
    if (output == INVALID_HANDLE) {
        ExitProcess(failures | FAIL_NO_CONSOLE);
    }
#ifndef AFTER_ESC
    if (own == INVALID_HANDLE || row_is(own, 0, BOOT_LINE)) {
        failures |= FAIL_SHARED;
    }
#else
    if (own != INVALID_HANDLE) {
        failures |= FAIL_SHARED;
    }
#endif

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
