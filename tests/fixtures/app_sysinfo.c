/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG11 program for GetSystemInfo and GlobalMemoryStatus. The system
 * information is fixed, so it is checked value by value. Memory figures are
 * not, so the program checks that they hang together and move when it
 * allocates, and leaves its last reading behind for the kernel to hold to its
 * own figures after it has exited (ADR-029, ADR-055).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned short wProcessorArchitecture;
    unsigned short wReserved;
    unsigned long dwPageSize;
    void *lpMinimumApplicationAddress;
    void *lpMaximumApplicationAddress;
    unsigned long dwActiveProcessorMask;
    unsigned long dwNumberOfProcessors;
    unsigned long dwProcessorType;
    unsigned long dwAllocationGranularity;
    unsigned short wProcessorLevel;
    unsigned short wProcessorRevision;
} SYSTEM_INFO;

typedef struct
{
    unsigned long dwLength;
    unsigned long dwMemoryLoad;
    unsigned long dwTotalPhys;
    unsigned long dwAvailPhys;
    unsigned long dwTotalPageFile;
    unsigned long dwAvailPageFile;
    unsigned long dwTotalVirtual;
    unsigned long dwAvailVirtual;
} MEMORYSTATUS;

__declspec(dllimport) void __stdcall GetSystemInfo(SYSTEM_INFO *lpSystemInfo);
__declspec(dllimport) void __stdcall GlobalMemoryStatus(MEMORYSTATUS *lpBuffer);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);

#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define MEM_RELEASE 0x00008000
#define PAGE_READWRITE 0x04

#define PAGE 0x1000UL
#define GRANULARITY 0x10000UL

/* The private arena, which is all the virtual memory a program has. */
#define ARENA_BASE 0x00400000UL
#define ARENA_SIZE 0x7FC00000UL

#define PROCESSOR_INTEL_386 386

/* Enough pages that a change in free memory cannot be a coincidence. */
#define TRACKED_PAGES 16UL
#define TRACKED_RESERVATION 0x100000UL

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void check_system_info(void)
{
    SYSTEM_INFO info;

    app_fill(&info, 0xEE, sizeof(info));
    CALL(GetSystemInfo(&info));

    if (info.dwPageSize == PAGE) {
        checks |= APP_SYS_PAGE_SIZE;
    }

    if (info.dwAllocationGranularity == GRANULARITY) {
        checks |= APP_SYS_GRANULARITY;
    }

    if (info.lpMinimumApplicationAddress == (void *) ARENA_BASE &&
        info.lpMaximumApplicationAddress == (void *) (ARENA_BASE + ARENA_SIZE - 1)) {
        checks |= APP_SYS_ADDRESSES;
    }

    if (info.wProcessorArchitecture == 0 && info.wReserved == 0 &&
        info.dwActiveProcessorMask == 1 && info.dwNumberOfProcessors == 1 &&
        info.dwProcessorType == PROCESSOR_INTEL_386 && info.wProcessorLevel == 0 &&
        info.wProcessorRevision == 0) {
        checks |= APP_SYS_PROCESSOR;
    }
}

/* dwLength is the caller's to get wrong; the answer is the whole structure anyway. */
static void read_status(MEMORYSTATUS *status)
{
    app_fill(status, 0xEE, sizeof(*status));
    status->dwLength = 0;
    CALL(GlobalMemoryStatus(status));
}

static int is_consistent(const MEMORYSTATUS *status)
{
    return status->dwMemoryLoad <= 100 && status->dwTotalPhys != 0 &&
           status->dwAvailPhys <= status->dwTotalPhys &&
           status->dwTotalPageFile == status->dwTotalPhys &&
           status->dwAvailPageFile == status->dwAvailPhys &&
           status->dwTotalVirtual == ARENA_SIZE && status->dwAvailVirtual < ARENA_SIZE;
}

/*
 * Committing pages takes at least that many frames, and reserving takes exactly
 * that much of the arena; giving them back returns both.
 */
static int tracks_allocation(const MEMORYSTATUS *before)
{
    MEMORYSTATUS during;
    MEMORYSTATUS after;
    unsigned char *committed;
    unsigned char *reserved;
    int freed_committed;
    int freed_reserved;

    CALL(committed = (unsigned char *) VirtualAlloc(0, TRACKED_PAGES * PAGE,
                                                    MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    CALL(reserved = (unsigned char *) VirtualAlloc(0, TRACKED_RESERVATION, MEM_RESERVE,
                                                   PAGE_READWRITE));

    if (committed == 0 || reserved == 0) {
        return 0;
    }

    read_status(&during);

    CALL(freed_committed = VirtualFree(committed, 0, MEM_RELEASE));
    CALL(freed_reserved = VirtualFree(reserved, 0, MEM_RELEASE));

    read_status(&after);

    /* Sixteen pages are exactly one granularity's worth of the arena. */
    return freed_committed && freed_reserved &&
           before->dwAvailPhys - during.dwAvailPhys >= TRACKED_PAGES * PAGE &&
           before->dwAvailVirtual - during.dwAvailVirtual == GRANULARITY + TRACKED_RESERVATION &&
           after.dwAvailPhys == before->dwAvailPhys &&
           after.dwAvailVirtual == before->dwAvailVirtual &&
           during.dwMemoryLoad >= before->dwMemoryLoad;
}

void mainCRTStartup(void)
{
    void *out;
    char text[9];
    MEMORYSTATUS status;
    MEMORYSTATUS *left;

    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));

    check_system_info();

    /* Taken first, so the last reading below is made with it already there. */
    CALL(left = (MEMORYSTATUS *) VirtualAlloc((void *) APP_SYSINFO_LEFT_BEHIND, PAGE,
                                              MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));

    read_status(&status);

    if (status.dwLength == sizeof(status)) {
        checks |= APP_MEMST_LENGTH;
    }

    if (is_consistent(&status)) {
        checks |= APP_MEMST_CONSISTENT;
    }

    if (tracks_allocation(&status)) {
        checks |= APP_MEMST_TRACKS;
    }

    app_hex8(status.dwTotalVirtual, text);
    app_report(out, "TOTAL_VIRTUAL=", text);

    if (stack_balanced) {
        checks |= APP_SYS_STACK_BALANCE;
    }

    /* The last call the program makes before it exits, so nothing moves after it. */
    if (left != (MEMORYSTATUS *) APP_SYSINFO_LEFT_BEHIND) {
        ExitProcess(0);
    }

    read_status(left);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
