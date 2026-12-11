/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ADR-316: the pointer over a console's window, as a DOS host takes it.
 * This program takes its console's raw records, as DOSHOST does, and prints
 * a line for each one that comes, until the pointer's records it is given
 * have all come and a second more: for the pointer, the cell under it, its
 * buttons and whether it moved; for a key, as runtime.console_raw prints it.
 * Then it gives the records back.
 */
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
    short X;
    short Y;
    unsigned long dwButtonState;
    unsigned long dwControlKeyState;
    unsigned long dwEventFlags;
} MOUSE_EVENT_RECORD;

typedef struct
{
    unsigned short EventType;
    union
    {
        KEY_EVENT_RECORD KeyEvent;
        MOUSE_EVENT_RECORD MouseEvent;
    } Event;
} INPUT_RECORD;

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define SYSCALL_CONSOLE_RAW 0xF02EUL
#define SYSCALL_CONSOLE_RAW_READ 0xF031UL
/* The records the test's pointer makes, and how long they may take to come. */
#define EXPECTED 6UL
#define STEP 20UL
#define LIMIT 30000UL
#define SETTLE 1000UL
#define LOCKS 0xE0UL
#define MOUSE_EVENT 2U

void mainCRTStartup(void);

static void *out;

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

static void say_record(const INPUT_RECORD *record)
{
    char hex[9];

    if (record->EventType == MOUSE_EVENT) {
        app_write_text(out, "RAW|mouse|x=");
        app_hex8((unsigned long) record->Event.MouseEvent.X, hex);
        app_write_text(out, &hex[6]);
        app_write_text(out, "|y=");
        app_hex8((unsigned long) record->Event.MouseEvent.Y, hex);
        app_write_text(out, &hex[6]);
        app_write_text(out, "|b=");
        app_hex8(record->Event.MouseEvent.dwButtonState, hex);
        app_write_text(out, &hex[7]);
        app_write_text(out, "|moved=");
        app_hex8(record->Event.MouseEvent.dwEventFlags, hex);
        app_write_text(out, &hex[7]);
        app_write_text(out, "\r\n");
        return;
    }
    app_write_text(out, record->Event.KeyEvent.bKeyDown ? "RAW|down|vk=" : "RAW|up|vk=");
    app_hex8(record->Event.KeyEvent.wVirtualKeyCode, hex);
    app_write_text(out, &hex[6]);
    app_write_text(out, "|sc=");
    app_hex8(record->Event.KeyEvent.wVirtualScanCode, hex);
    app_write_text(out, &hex[6]);
    app_write_text(out, "|ctl=");
    app_hex8(record->Event.KeyEvent.dwControlKeyState & ~LOCKS, hex);
    app_write_text(out, &hex[4]);
    app_write_text(out, "\r\n");
}

/* What comes within @p limit milliseconds, or until @p wanted records have. */
static unsigned long collect(void *input, unsigned long wanted, unsigned long limit)
{
    INPUT_RECORD got[8];
    unsigned long seen = 0;
    unsigned long waited = 0;

    while (seen < wanted && waited < limit) {
        unsigned long count = raw_read(input, got, sizeof(got) / sizeof(got[0]));

        for (unsigned long i = 0; i < count; i++) {
            say_record(&got[i]);
        }
        seen += count;
        if (count == 0) {
            Sleep(STEP);
            waited += STEP;
        }
    }

    return seen;
}

void mainCRTStartup(void)
{
    void *input = GetStdHandle(STD_INPUT_HANDLE);

    out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (private_call(SYSCALL_CONSOLE_RAW, (unsigned long) input, 1) != 1) {
        app_write_text(out, "RAW|refused\r\n");
        ExitProcess(1);
    }
    (void) collect(input, EXPECTED, LIMIT);
    (void) collect(input, ~0UL, SETTLE);
    (void) private_call(SYSCALL_CONSOLE_RAW, (unsigned long) input, 0);
    app_write_text(out, "RAW|END\r\n");
    ExitProcess(0);
}
