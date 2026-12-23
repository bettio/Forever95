/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3INFO: what a DOS extender asks before and after it becomes a DPMI
 * client. The host's version, its vendor's entry points, the watchpoints'
 * calls; the functions of DPMI 1.0, which a 0.9 host refuses; and the
 * multiplex, BIOS, EMS and VCPI calls extenders make, in both modes.
 *
 *   /B:16 or /B:32   the client's width
 */
#include "pm.h"

const char dos_name[] = "D3INFO";

/* INT 15h C0h's answer in real mode. */
static WORD c0_segment;
static WORD c0_offset;

#define WATCHES 6

extern WORD info_where[3];
#pragma aux info_where "info_where_"
WORD info_call(WORD ax, WORD wide, WORD *carry);

/* 0D00h's block: a size, what was given, a handle, an address, a name's far address. */
typedef struct
{
    DWORD wanted;
    DWORD given;
    DWORD handle;
    DWORD address;
    DWORD name;
    WORD name_selector;
    WORD reserved;
    DWORD zero;
} SharedBlock;

static SharedBlock shared;
static char shared_name[] = "D3SHARED";
static BYTE watched[4];

/* An interrupt's answers in the four registers that hold numbers; a raw line has the pointer's. */
static void ask(const char *mode, const char *what, BYTE vector, WORD ax, WORD bx, WORD dx)
{
    PmRegs regs;

    pm_regs(&regs, ax);
    regs.ebx = bx;
    regs.edx = dx;
    pm_int(vector, &regs);
    dos_line(mode);
    dos_text("of", what);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("bx", (WORD) regs.ebx, 4);
    dos_hex("cx", (WORD) regs.ecx, 4);
    dos_hex("dx", (WORD) regs.edx, 4);
    dos_flush();
    if (pm_raw() && (regs.es != dos_ds() || (WORD) regs.edi != 0)) {
        dos_line("raw_pointer");
        dos_text("of", what);
        dos_hex("es", regs.es, 4);
        dos_hex("edi", regs.edi, 8);
        dos_flush();
    }
}

/* A device that is not there has no entry point, which a null pointer says. */
static void no_entry(const char *mode)
{
    PmRegs regs;

    pm_regs(&regs, 0x1684);
    regs.ebx = 0x7FE0;
    regs.edi = 0x1234;
    pm_int(0x2F, &regs);
    dos_line(mode);
    dos_text("of", "2f_1684_none");
    dos_dec("null", regs.es == 0 && (WORD) regs.edi == 0);
    dos_flush();
}

static void both_modes(const char *mode)
{
    ask(mode, "2f_1600", 0x2F, 0x1600, 0, 0);
    ask(mode, "2f_160a", 0x2F, 0x160A, 0, 0);
    ask(mode, "2f_1680", 0x2F, 0x1680, 0, 0);
    ask(mode, "2f_1683", 0x2F, 0x1683, 0, 0);
    ask(mode, "2f_1684_vmm", 0x2F, 0x1684, 0x0001, 0);
    ask(mode, "2f_1684_none", 0x2F, 0x1684, 0x7FE0, 0);
    no_entry(mode);
    ask(mode, "2f_1686", 0x2F, 0x1686, 0, 0);
    ask(mode, "2f_1687", 0x2F, 0x1687, 0, 0);
    ask(mode, "2f_168f_query", 0x2F, 0x168F, 0, 0x0100);
    ask(mode, "2f_4300", 0x2F, 0x4300, 0, 0);
    ask(mode, "2f_4310", 0x2F, 0x4310, 0, 0);
    /* A critical section, left at once. */
    ask(mode, "2f_1681", 0x2F, 0x1681, 0, 0);
    ask(mode, "2f_1682", 0x2F, 0x1682, 0, 0);
    ask(mode, "15_88", 0x15, 0x8800, 0, 0);
    ask(mode, "15_e801", 0x15, 0xE801, 0, 0);
}

/* What only real mode can look at first: whether anything stands behind INT 67h and INT 4Bh. */
static void real_only(void)
{
    static const BYTE name[8] = {'E', 'M', 'M', 'X', 'X', 'X', 'X', '0'};
    WORD offset = dos_peekw(0, 0x67 * 4);
    WORD segment = dos_peekw(0, 0x67 * 4 + 2);
    WORD i;
    int is_ems = segment != 0;
    DosRegs regs;

    for (i = 0; i < 8 && is_ems; i++) {
        is_ems = dos_peek(segment, (WORD) (10 + i)) == name[i];
    }
    dos_line("int_67");
    dos_dec("vector", (segment | offset) != 0);
    dos_dec("ems_name", is_ems);
    dos_flush();
    if (segment != 0) {
        ask("real", "67_40", 0x67, 0x4000, 0, 0);
        ask("real", "67_de00", 0x67, 0xDE00, 0, 0);
    }
    dos_line("int_4b");
    dos_dec("vds_bit", (dos_peek(0x40, 0x7B) & 0x20) != 0);
    dos_dec("vector", dos_peekw(0, 0x4B * 4 + 2) != 0);
    dos_flush();
    if (dos_peekw(0, 0x4B * 4 + 2) != 0) {
        ask("real", "4b_8102", 0x4B, 0x8102, 0, 0);
    }
    dos_regs(&regs, 0xC000);
    dos_int(0x15, &regs);
    dos_line("real_15_c0");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ah", regs.ax >> 8, 2);
    if ((regs.flags & DOS_CARRY) == 0) {
        dos_bytes("table", regs.es, regs.bx, 10);
        c0_segment = regs.es;
        c0_offset = regs.bx;
    }
    dos_flush();
}

/* INT 15h C0h answers ES:BX: whether a client gets a selector it can read, or the segment. */
static void protected_c0(void)
{
    PmRegs regs;
    DWORD at;

    pm_regs(&regs, 0xC000);
    pm_int(0x15, &regs);
    dos_line("protected_15_c0");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ah", (BYTE) (regs.eax >> 8), 2);
    dos_dec("es_changed", regs.es != dos_ds());
    dos_dec("readable", pm_verr(regs.es));
    /* A 32-bit client is given a whole linear address in EBX, over a selector whose base is 0. */
    at = pm_bits == 32 ? regs.ebx : (WORD) regs.ebx;
    if (regs.es != dos_ds() && pm_verr(regs.es) && pm_lsl(regs.es) >= at + 10UL) {
        BYTE table[10];
        int i;

        for (i = 0; i < 10; i++) {
            table[i] = pm_peek(regs.es, at + i);
        }
        dos_bytes("table", dos_ds(), (WORD) table, 10);
        dos_dec("same_linear",
                pm_base(regs.es) + at == ((DWORD) c0_segment << 4) + c0_offset);
    }
    dos_flush();
    /* Where that pointer leads, beside the one real mode was given. */
    if (pm_raw()) {
        dos_line("raw_protected_15_c0");
        dos_hex("es", regs.es, 4);
        dos_hex("ebx", regs.ebx, 8);
        dos_hex("real_es", c0_segment, 4);
        dos_hex("real_bx", c0_offset, 4);
        dos_flush();
        pm_show_selector("raw_protected_15_c0_es", "es", regs.es, 0);
    }
}

static void version(void)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    pm_dpmi(0x0400, &regs);
    dos_line("version_0400");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("bx", (WORD) regs.ebx, 4);
    dos_hex("cl", (BYTE) regs.ecx, 2);
    dos_hex("dx", (WORD) regs.edx, 4);
    dos_flush();
}

/* An entry point named by its vendor's string, by 0A00h or 2Fh 168Ah; "MS-DOS" answers the LDT. */
static void vendor(const char *name)
{
    static const char *calls[2] = {"0a00", "168a"};
    int i;

    for (i = 0; i < 2; i++) {
        PmRegs regs;
        int found;

        pm_regs(&regs, 0x168A);
        regs.esi = (WORD) name;
        if (i == 0) {
            found = !pm_dpmi(0x0A00, &regs);
        } else {
            pm_int(0x2F, &regs);
            found = (BYTE) regs.eax == 0;
        }
        dos_line("vendor");
        dos_text("by", calls[i]);
        dos_text("name", name);
        dos_dec("found", found);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_flush();
        if (found) {
            WORD carry = 0;
            WORD ldt;

            if (pm_bits == 32) {
                info_where[0] = (WORD) regs.edi;
                info_where[1] = (WORD) (regs.edi >> 16);
                info_where[2] = regs.es;
            } else {
                info_where[0] = (WORD) regs.edi;
                info_where[1] = regs.es;
            }
            dos_line("vendor_calls");
            dos_text("by", calls[i]);
            dos_flush();
            dos_commit();
            ldt = info_call(0x0100, pm_bits == 32, &carry);
            dos_line("vendor_0100");
            dos_text("by", calls[i]);
            dos_dec("cf", carry);
            dos_dec("readable", pm_verr(ldt));
            dos_dec("writable", pm_verw(ldt));
            dos_flush();
            if (pm_raw()) {
                pm_show_selector("raw_ldt", calls[i], ldt, 0);
            }
        }
    }
}

/* Watchpoints set and cleared, none of them hit: D3EXC has the hit. */
static void watchpoints(void)
{
    DWORD at = ((DWORD) pm_real_ds << 4) + (WORD) watched;
    WORD kept[WATCHES];
    PmRegs regs;
    int count = 0;
    int i;

    while (count < WATCHES) {
        pm_regs(&regs, 0);
        regs.ebx = (WORD) (at >> 16);
        regs.ecx = (WORD) at;
        regs.edx = 0x0101;
        if (pm_dpmi(0x0B00, &regs)) {
            break;
        }
        kept[count++] = (WORD) regs.ebx;
    }
    dos_line("watch_set");
    dos_dec("count", count);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    for (i = 0; i < count; i++) {
        if (i == 0) {
            pm_regs(&regs, 0);
            regs.ebx = kept[0];
            pm_dpmi(0x0B02, &regs);
            dos_line("watch_state");
            dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
            dos_hex("ax", (WORD) regs.eax, 4);
            dos_flush();
            pm_regs(&regs, 0);
            regs.ebx = kept[0];
            pm_dpmi(0x0B03, &regs);
            dos_line("watch_reset");
            dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
            dos_flush();
        }
        pm_regs(&regs, 0);
        regs.ebx = kept[i];
        pm_dpmi(0x0B01, &regs);
    }
    for (i = 0; i < 3; i++) {
        static const WORD functions[3] = {0x0B01, 0x0B02, 0x0B03};

        pm_regs(&regs, 0);
        regs.ebx = 0x7777;
        pm_dpmi(functions[i], &regs);
        dos_line("watch_bad_handle");
        dos_hex("fn", functions[i], 4);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_flush();
    }
    for (i = 0; i < 2; i++) {
        static const WORD kinds[2] = {0x0103, 0x0301};

        pm_regs(&regs, 0);
        regs.ebx = (WORD) (at >> 16);
        regs.ecx = (WORD) at;
        regs.edx = kinds[i];
        pm_dpmi(0x0B00, &regs);
        dos_line("watch_bad_kind");
        dos_hex("dx", kinds[i], 4);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_flush();
        if ((regs.flags & DOS_CARRY) == 0) {
            pm_dpmi(0x0B01, &regs);
        }
    }
}

/* DPMI 1.0's functions and ones nobody defined, each with empty registers. */
static void unsupported(void)
{
    static const WORD functions[] = {0x000E, 0x000F, 0x0010, 0x0103, 0x0206, 0x0210, 0x0211, 0x0212,
                                     0x0213, 0x0307, 0x0401, 0x0504, 0x0505, 0x0506, 0x0507, 0x0508,
                                     0x0509, 0x050A, 0x050B, 0x0605, 0x0704, 0x0801, 0x0802, 0x0903,
                                     0x0A01, 0x0B04, 0x0D01, 0x0D02, 0x0D03, 0x0E00, 0x0E01, 0x0F00,
                                     0x1000, 0x2500, 0xEEFF, 0xFFFF};
    PmRegs regs;
    int i;

    for (i = 0; i < (int) (sizeof(functions) / sizeof(functions[0])); i++) {
        pm_regs(&regs, 0);
        pm_dpmi(functions[i], &regs);
        dos_line("function");
        dos_hex("fn", functions[i], 4);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_flush();
    }
    shared.wanted = 0x1000;
    shared.name = (WORD) shared_name;
    shared.name_selector = dos_ds();
    pm_regs(&regs, 0);
    regs.edi = (WORD) &shared;
    pm_dpmi(0x0D00, &regs);
    dos_line("shared_0d00");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("given", shared.given, 8);
    dos_dec("address", shared.address != 0);
    dos_flush();
}

/*
 * The two calls about staying resident. A host that has them would end the
 * program at the second, so they are the last thing it does.
 */
static void resident(void)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    pm_dpmi(0x0C00, &regs);
    dos_line("function");
    dos_hex("fn", 0x0C00, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    dos_line("before_0c01");
    dos_flush();
    dos_commit();
    pm_regs(&regs, 0);
    pm_dpmi(0x0C01, &regs);
    dos_line("function");
    dos_hex("fn", 0x0C01, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
}

int dos_main(void)
{
    pm_raw();
    both_modes("real");
    real_only();
    dos_commit();
    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    both_modes("protected");
    protected_c0();
    version();
    vendor("MS-DOS");
    vendor("D3 NOBODY");
    watchpoints();
    dos_commit();
    unsupported();
    resident();
    dos_end(0);
    pm_exit(0);

    return 0;
}
