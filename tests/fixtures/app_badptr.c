/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The pointer-check program: IsBadReadPtr, IsBadWritePtr and IsBadCodePtr on
 * the addresses Q42SYS asked Windows 95 about, with its answers: its own
 * data, a read-only page, a page with no access, NULL with and without a
 * length, the shared arena, system memory, the top page, and a range that
 * runs from a read-only page into one with no access. It reports what it
 * found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualProtect(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flNewProtect,
                                                   unsigned long *lpflOldProtect);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *lp, unsigned long ucb);
__declspec(dllimport) int __stdcall IsBadWritePtr(void *lp, unsigned long ucb);
__declspec(dllimport) int __stdcall IsBadCodePtr(void *lpfn);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define MEM_COMMIT 0x00001000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE 0x1000UL

typedef struct
{
    unsigned long address;
    unsigned long length;
    int read_bad;
    int write_bad;
} Case;

static unsigned long before_call;
static int stack_balanced = 1;
static unsigned char own[16];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long old = 0;
    unsigned char *pages = VirtualAlloc(0, 2 * PAGE, MEM_COMMIT, PAGE_READWRITE);
    unsigned long index;
    int reads_right = 1;
    int writes_right = 1;
    int answer;
    Case cases[9];

    VirtualProtect(pages, PAGE, PAGE_READONLY, &old);
    VirtualProtect(pages + PAGE, PAGE, PAGE_NOACCESS, &old);

    /* Q42SYS bad: good, readonly, noaccess, null, null0, shared, system, top, span. */
    cases[0] = (Case){(unsigned long) own, 4, 0, 0};
    cases[1] = (Case){(unsigned long) pages, 4, 0, 1};
    cases[2] = (Case){(unsigned long) (pages + PAGE), 4, 1, 1};
    cases[3] = (Case){0, 4, 1, 1};
    cases[4] = (Case){0, 0, 0, 0};
    cases[5] = (Case){0x80000000UL, 4, 1, 1};
    cases[6] = (Case){0xC0000000UL, 4, 1, 1};
    cases[7] = (Case){0xFFFFF000UL, 4, 1, 1};
    cases[8] = (Case){(unsigned long) (pages + PAGE - 2), 8, 1, 1};

    for (index = 0; index < 9; index++) {
        CALL(answer = IsBadReadPtr((const void *) cases[index].address, cases[index].length));
        reads_right = reads_right && (answer != 0) == cases[index].read_bad;
        CALL(answer = IsBadWritePtr((void *) cases[index].address, cases[index].length));
        writes_right = writes_right && (answer != 0) == cases[index].write_bad;
    }
    if (reads_right) {
        checks |= APP_BADPTR_READ;
    }
    if (writes_right) {
        checks |= APP_BADPTR_WRITE;
    }

    /* Q42SYS code: a function of the program's own is good, NULL is not. */
    {
        int good;
        int null;

        CALL(good = IsBadCodePtr((void *) mainCRTStartup));
        CALL(null = IsBadCodePtr(0));
        if (!good && null) {
            checks |= APP_BADPTR_CODE;
        }
    }
    if (stack_balanced) {
        checks |= APP_BADPTR_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
