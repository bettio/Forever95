/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * How many separate pieces of address space one process may hold, as Windows
 * 95 answers it. This project's kernel keeps 64 regions (reservations) and 128
 * runs of committed pages a process; Paint alone reached 30 and 63. One entry,
 * Q100REGN:
 *
 *   - regions: 64 KiB reservations, one after another, until VirtualAlloc
 *     refuses one, 4,096 are held or 10 s have passed: how many, the error,
 *     the time; the first and the last looked at with VirtualQuery; then each
 *     released;
 *   - runs: one reservation of 8,192 pages, then every other page committed
 *     alone, so that each committed page is a run of its own, until a commit
 *     is refused, 4,096 runs are held or 10 s have passed; the first run and
 *     the gap after it looked at with VirtualQuery; then the whole released.
 *
 * Nothing is touched, so no committed page takes memory. Everything is
 * released before the end, and the counts of what was released are printed.
 */

#include "PROBEPX.H"

#define Q100R_ID "Q100REGN"
#define Q100R_SENTINEL 0x100EUL
#define Q100R_CAP 4096
#define Q100R_REGION (64UL * 1024UL)
#define Q100R_PAGE 4096UL
#define Q100R_SPAN_PAGES 8192UL
#define Q100R_PHASE_MS 10000UL

static void *q100r_regions[Q100R_CAP];

static void q100r_arm(void)
{
    SetLastError(Q100R_SENTINEL);
}

static void q100r_err(const char *key, DWORD error)
{
    if (error == Q100R_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void q100r_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

/* Tenths of a second, rounded: the time a phase took on any clock grid. */
static DWORD q100r_tenths(DWORD ms)
{
    return (ms + 50) / 100;
}

/* What VirtualQuery says of @p address, relative to @p base. */
static void q100r_query(const char *label, const BYTE *address, const BYTE *base)
{
    MEMORY_BASIC_INFORMATION memory;
    DWORD answer;

    probe_zero(&memory, sizeof(memory));
    answer = VirtualQuery(address, &memory, sizeof(memory));
    probe_start("vq");
    probe_str("c", label);
    probe_u32("r", answer);
    probe_hex("state", memory.State);
    probe_hex("prot", memory.Protect);
    probe_hex("size", memory.RegionSize);
    probe_u32("own", (const BYTE *) memory.AllocationBase == base);
    probe_end();
}

static void q100r_regions_phase(void)
{
    DWORD start = GetTickCount();
    DWORD count = 0;
    DWORD error = Q100R_SENTINEL;
    DWORD freed = 0;
    DWORD index;
    int timed_out = 0;

    q100r_phase("regions");
    while (count < Q100R_CAP) {
        if (GetTickCount() - start >= Q100R_PHASE_MS) {
            timed_out = 1;
            break;
        }
        q100r_arm();
        q100r_regions[count] = VirtualAlloc(NULL, Q100R_REGION, MEM_RESERVE, PAGE_NOACCESS);
        if (q100r_regions[count] == NULL) {
            error = GetLastError();
            break;
        }
        count++;
    }
    probe_start("rg");
    probe_u32("n", count);
    probe_u32("capped", count == Q100R_CAP);
    probe_u32("timed", (DWORD) timed_out);
    q100r_err("e", error);
    probe_u32("el", q100r_tenths(GetTickCount() - start));
    probe_end();
    if (count != 0) {
        q100r_query("rg_first", (const BYTE *) q100r_regions[0], (const BYTE *) q100r_regions[0]);
        q100r_query("rg_last", (const BYTE *) q100r_regions[count - 1],
                    (const BYTE *) q100r_regions[count - 1]);
    }
    start = GetTickCount();
    for (index = 0; index < count; index++) {
        if (VirtualFree(q100r_regions[index], 0, MEM_RELEASE)) {
            freed++;
        }
    }
    probe_start("rgf");
    probe_u32("freed", freed);
    probe_u32("el", q100r_tenths(GetTickCount() - start));
    probe_end();
    probe_check(freed == count, "regions released");
}

static void q100r_runs_phase(void)
{
    BYTE *base;
    DWORD start;
    DWORD count = 0;
    DWORD error = Q100R_SENTINEL;
    DWORD reserve_error;
    BOOL released;
    int timed_out = 0;

    q100r_phase("runs");
    q100r_arm();
    base = (BYTE *) VirtualAlloc(NULL, Q100R_SPAN_PAGES * Q100R_PAGE, MEM_RESERVE, PAGE_NOACCESS);
    reserve_error = GetLastError();
    probe_start("rres");
    probe_set("r", base);
    q100r_err("e", reserve_error);
    probe_end();
    probe_check(base != NULL, "span reserved");
    if (base == NULL) {
        return;
    }
    start = GetTickCount();
    while (count < Q100R_CAP && 2 * count < Q100R_SPAN_PAGES) {
        if (GetTickCount() - start >= Q100R_PHASE_MS) {
            timed_out = 1;
            break;
        }
        q100r_arm();
        if (VirtualAlloc(base + 2 * count * Q100R_PAGE, Q100R_PAGE, MEM_COMMIT, PAGE_READWRITE) ==
            NULL) {
            error = GetLastError();
            break;
        }
        count++;
    }
    probe_start("rn");
    probe_u32("n", count);
    probe_u32("capped", count == Q100R_CAP);
    probe_u32("timed", (DWORD) timed_out);
    q100r_err("e", error);
    probe_u32("el", q100r_tenths(GetTickCount() - start));
    probe_end();
    q100r_query("rn_first", base, base);
    q100r_query("rn_gap", base + Q100R_PAGE, base);
    if (count != 0) {
        q100r_query("rn_last", base + 2 * (count - 1) * Q100R_PAGE, base);
    }
    q100r_arm();
    released = VirtualFree(base, 0, MEM_RELEASE);
    error = GetLastError();
    probe_start("rnf");
    probe_s32("r", (long) released);
    q100r_err("e", error);
    probe_end();
    probe_check(released, "span released");
}

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q100R_ID);
    probe_env("start");
    q100r_regions_phase();
    q100r_runs_phase();
    probe_env("end");
    probe_finish();
}
