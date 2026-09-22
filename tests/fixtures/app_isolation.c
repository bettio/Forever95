/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG15 isolation program (spec section 18.6). Two builds of it, with
 * different sentinels, run as two processes alive at the same time. Each puts
 * its sentinel in a page at the same address, then hands the CPU back to the
 * test controller several times, and after each time checks that the page
 * still holds its own sentinel and its own count, that the registers the gate
 * preserves came back, and that its DLL, at the same address in both, still
 * counts only its own calls. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"

__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall InstanceBump(void);

#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define PAGE_READWRITE 0x04

/* The private call that parks the thread until the controller resumes it. */
#define CONTROLLER_YIELD 0xF004UL

#define PRESERVED_EBX 0x0B0B0B0BUL
#define PRESERVED_ESI 0x51515151UL
#define PRESERVED_EDI 0xD1D1D1D1UL

static int yield_preserves_registers(void)
{
    unsigned long id = CONTROLLER_YIELD;
    unsigned long ebx = PRESERVED_EBX;
    unsigned long esi = PRESERVED_ESI;
    unsigned long edi = PRESERVED_EDI;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+b"(ebx), "+S"(esi), "+D"(edi)
                         :
                         : "ecx", "edx", "memory", "cc");

    return ebx == PRESERVED_EBX && esi == PRESERVED_ESI && edi == PRESERVED_EDI;
}

void mainCRTStartup(void)
{
    volatile unsigned long *page;
    unsigned long checks = 0;
    unsigned long round;
    int sentinel_kept = 1;
    int count_kept = 1;
    int registers_kept = 1;
    int instance_kept = 1;

    page = VirtualAlloc((void *) APP_ISOLATION_ADDRESS, 4096, MEM_RESERVE | MEM_COMMIT,
                        PAGE_READWRITE);

    if (page == (volatile unsigned long *) APP_ISOLATION_ADDRESS) {
        checks |= APP_ISOLATION_ALLOCATED;
        page[0] = SENTINEL;
        page[1] = 0;
    }

    instance_kept = InstanceBump() == 1;

    for (round = 1; round <= APP_ISOLATION_ROUNDS; round++) {
        registers_kept = yield_preserves_registers() && registers_kept;

        if (page == (volatile unsigned long *) APP_ISOLATION_ADDRESS) {
            sentinel_kept = sentinel_kept && page[0] == SENTINEL;
            count_kept = count_kept && page[1] == round - 1;
            page[1] = round;
        }

        instance_kept = InstanceBump() == round + 1 && instance_kept;
    }

    if ((checks & APP_ISOLATION_ALLOCATED) != 0 && sentinel_kept) {
        checks |= APP_ISOLATION_SENTINEL;
    }
    if ((checks & APP_ISOLATION_ALLOCATED) != 0 && count_kept) {
        checks |= APP_ISOLATION_COUNT;
    }
    if (registers_kept) {
        checks |= APP_ISOLATION_REGISTERS;
    }
    if (instance_kept) {
        checks |= APP_ISOLATION_DLL_INSTANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
