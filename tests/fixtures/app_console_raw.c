/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-308: a console's raw keys, which a DOS host takes, kept apart from the
 * console's input. This program makes a console and takes its raw keys, as
 * DOSHOST does. A handle to the console's output is no input to take them
 * through. Only the console's viewer may offer a key, which this program is
 * not, so it can neither offer one nor learn whether keys are taken. A record
 * written into the console's input stays there, read back as before, and
 * none reaches the raw keys. The keys go back once, and are read no more.
 *
 * ADR-320: the word a DOS host leaves for its console's window. A program
 * of the console leaves it through the console's input, and through no
 * other handle; only the console's viewer reads it, so each call here is a
 * word left. It reports in its exit status (ADR-029).
 */
#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    int bKeyDown;
    unsigned short wRepeatCount;
    unsigned short wVirtualKeyCode;
    unsigned short wVirtualScanCode;
    unsigned short UnicodeChar;
    unsigned long dwControlKeyState;
} KEY_EVENT_RECORD;

typedef struct
{
    unsigned short EventType;
    KEY_EVENT_RECORD KeyEvent;
} INPUT_RECORD;

__declspec(dllimport) int __stdcall AllocConsole(void);
__declspec(dllimport) int __stdcall FreeConsole(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteConsoleInputA(void *hConsoleInput,
                                                       const INPUT_RECORD *lpBuffer,
                                                       unsigned long nLength,
                                                       unsigned long *lpNumberOfEventsWritten);
__declspec(dllimport) int __stdcall ReadConsoleInputA(void *hConsoleInput, INPUT_RECORD *lpBuffer,
                                                      unsigned long nLength,
                                                      unsigned long *lpNumberOfEventsRead);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_BOTH 3UL
#define OPEN_EXISTING 3UL
#define KEY_EVENT 1U
#define SCAN_A 0x1EU
#define SYSCALL_CONSOLE_RAW 0xF02EUL
#define SYSCALL_CONSOLE_RAW_KEY 0xF02FUL
#define SYSCALL_CONSOLE_RAW_READ 0xF031UL
#define SYSCALL_CONSOLE_HOST 0xF032UL

void mainCRTStartup(void);

static unsigned long private_call(unsigned long id, unsigned long ecx, unsigned long edx)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(ecx), "+d"(edx) : : "memory", "cc");

    return id;
}

static unsigned long raw_read(void *input, INPUT_RECORD *records, unsigned long count)
{
    unsigned long block[3] = {(unsigned long) input, (unsigned long) records, count};

    return private_call(SYSCALL_CONSOLE_RAW_READ, (unsigned long) block, 0);
}

void mainCRTStartup(void)
{
    INPUT_RECORD key;
    INPUT_RECORD got[4];
    unsigned long count = 0;
    unsigned long checks = 0;
    void *input;
    void *output;

    AllocConsole();
    input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);
    output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, SHARE_BOTH, 0, OPEN_EXISTING, 0, 0);
    app_fill(&key, 0, sizeof(key));
    key.EventType = KEY_EVENT;
    key.KeyEvent.bKeyDown = 1;
    key.KeyEvent.wRepeatCount = 1;
    key.KeyEvent.wVirtualKeyCode = 'A';
    key.KeyEvent.wVirtualScanCode = SCAN_A;
    key.KeyEvent.UnicodeChar = 'a';

    if (private_call(SYSCALL_CONSOLE_RAW, (unsigned long) output, 1) == 0) {
        checks |= APP_CONSOLE_RAW_NOT_INPUT;
    }
    if (private_call(SYSCALL_CONSOLE_RAW, (unsigned long) input, 1) == 1) {
        checks |= APP_CONSOLE_RAW_TAKEN;
    }
    if (private_call(SYSCALL_CONSOLE_RAW_KEY, (unsigned long) input, (unsigned long) &key) == 0 &&
        private_call(SYSCALL_CONSOLE_RAW_KEY, (unsigned long) input, 0) == 0) {
        checks |= APP_CONSOLE_RAW_VIEWER_ONLY;
    }
    if (WriteConsoleInputA(input, &key, 1, &count) && count == 1 && raw_read(input, got, 4) == 0 &&
        ReadConsoleInputA(input, got, 4, &count) && count == 1 &&
        got[0].KeyEvent.wVirtualScanCode == SCAN_A) {
        checks |= APP_CONSOLE_RAW_APART;
    }
    if (private_call(SYSCALL_CONSOLE_RAW, (unsigned long) input, 0) == 1 &&
        private_call(SYSCALL_CONSOLE_RAW, (unsigned long) input, 0) == 0 &&
        raw_read(input, got, 4) == 0) {
        checks |= APP_CONSOLE_RAW_GIVEN_BACK;
    }
    if (private_call(SYSCALL_CONSOLE_HOST, (unsigned long) output, 3) == 0 &&
        private_call(SYSCALL_CONSOLE_HOST, 0, 3) == 0 &&
        private_call(SYSCALL_CONSOLE_HOST, (unsigned long) input, 3) == 1 &&
        private_call(SYSCALL_CONSOLE_HOST, (unsigned long) input, 0) == 1) {
        checks |= APP_CONSOLE_RAW_HOST_WORD;
    }
    /* Having left the console, this program still holds its handle, but leaves it no word. */
    if (FreeConsole() && private_call(SYSCALL_CONSOLE_HOST, (unsigned long) input, 3) == 0) {
        checks |= APP_CONSOLE_RAW_HOST_LEFT;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
