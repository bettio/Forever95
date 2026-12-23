/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3MEM: DPMI's memory. DOS memory by 0100h to 0102h, with its descriptors;
 * the amounts of 0500h; blocks by 0501h to 0503h, their addresses, contents
 * and errors; page locking and the calls about paging, 0600h to 0703h; the
 * page size; physical memory mapped by 0800h; and DOS's own 48h, 49h and 4Ah
 * from protected mode.
 *
 *   /B:16 or /B:32   the client's width
 *   /M               0500h's amounts alone, for runs under a PIF's limits
 */
#include "pm.h"

const char dos_name[] = "D3MEM";

#define AMOUNTS 12
#define PAGE 4096UL
#define BLOCKS 16

static DWORD amounts[AMOUNTS];
static WORD flat;

/* INT 31h with BX:CX and SI:DI, as the memory calls take their sizes and handles. */
static int call(WORD function, DWORD bx_cx, DWORD si_di, PmRegs *regs)
{
    pm_regs(regs, 0);
    regs->ebx = (WORD) (bx_cx >> 16);
    regs->ecx = (WORD) bx_cx;
    regs->esi = (WORD) (si_di >> 16);
    regs->edi = (WORD) si_di;

    return pm_dpmi(function, regs);
}

static void failure(const char *tag, const char *what, const PmRegs *regs)
{
    dos_line(tag);
    dos_text("of", what);
    dos_dec("cf", (regs->flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs->eax, 4);
    dos_flush();
}

/* 0500h: which of its twelve fields it fills, and with what. */
static void show_amounts(const char *when)
{
    static const char *names[AMOUNTS] = {"largest", "pages_unlocked", "pages_locked", "linear_pages",
                                         "unlocked", "free", "physical", "linear_free", "swap",
                                         "r1", "r2", "r3"};
    PmRegs regs;
    int i;

    for (i = 0; i < AMOUNTS; i++) {
        amounts[i] = 0x5A5A5A5AUL;
    }
    pm_regs(&regs, 0);
    regs.edi = (WORD) amounts;
    pm_dpmi(0x0500, &regs);
    dos_line("amounts");
    dos_text("when", when);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    /* Which fields are left at -1, and which not written at all: a bit a field. */
    {
        WORD absent = 0;
        WORD untouched = 0;

        for (i = 0; i < AMOUNTS; i++) {
            if (amounts[i] == 0xFFFFFFFFUL) {
                absent |= (WORD) (1 << i);
            }
            if (amounts[i] == 0x5A5A5A5AUL) {
                untouched |= (WORD) (1 << i);
            }
        }
        dos_hex("minus_1", absent, 4);
        dos_hex("untouched", untouched, 4);
    }
    dos_flush();
    if (pm_raw()) {
        for (i = 0; i < AMOUNTS; i += 3) {
            int k;

            dos_line("raw_amounts");
            dos_text("when", when);
            for (k = i; k < i + 3; k++) {
                dos_hex(names[k], amounts[k], 8);
            }
            dos_flush();
        }
    }
}

/* A block of DOS memory: its segment and every descriptor that comes with it. */
static void dos_block(const char *what, WORD paragraphs)
{
    PmRegs regs;
    WORD selector;
    WORD segment;
    WORD parts = (WORD) ((paragraphs + 0xFFFUL) >> 12);
    WORD i;

    pm_regs(&regs, 0);
    regs.ebx = paragraphs;
    if (pm_dpmi(0x0100, &regs)) {
        dos_line("dos_allocate");
        dos_text("of", what);
        dos_dec("cf", 1);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_dec("bx_given", (WORD) regs.ebx != 0);
        dos_flush();
        if (pm_raw()) {
            dos_line("raw_dos_largest");
            dos_hex("bx", (WORD) regs.ebx, 4);
            dos_flush();
        }
        return;
    }
    segment = (WORD) regs.eax;
    selector = (WORD) regs.edx;
    for (i = 0; i < parts || i == 0; i++) {
        /* One past the last, too: whether a descriptor stands there is the host's business. */
        pm_show_selector("dos_block", what, (WORD) (selector + i * 8), (DWORD) segment << 4);
    }
    /* Resized: smaller, as large again, and too large. */
    pm_regs(&regs, 0);
    regs.ebx = paragraphs / 2 + 1;
    regs.edx = selector;
    pm_dpmi(0x0102, &regs);
    failure("dos_smaller", what, &regs);
    pm_show_selector("dos_smaller_block", what, selector, (DWORD) segment << 4);
    if (parts > 1) {
        pm_show_selector("dos_smaller_block", "second", (WORD) (selector + 8), (DWORD) segment << 4);
    }
    pm_regs(&regs, 0);
    regs.ebx = paragraphs;
    regs.edx = selector;
    pm_dpmi(0x0102, &regs);
    failure("dos_larger", what, &regs);
    pm_show_selector("dos_larger_block", what, selector, (DWORD) segment << 4);
    pm_regs(&regs, 0);
    regs.ebx = 0xFFFF;
    regs.edx = selector;
    pm_dpmi(0x0102, &regs);
    dos_line("dos_too_large");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_dec("bx_given", (WORD) regs.ebx != 0xFFFF);
    dos_flush();
    pm_regs(&regs, 0);
    regs.edx = selector;
    pm_dpmi(0x0101, &regs);
    failure("dos_free", what, &regs);
    pm_show_selector("dos_freed_block", what, selector, (DWORD) segment << 4);
    pm_regs(&regs, 0);
    regs.edx = selector;
    pm_dpmi(0x0101, &regs);
    failure("dos_free_again", what, &regs);
}

static void dos_memory(void)
{
    PmRegs regs;

    dos_block("0001", 0x0001);
    dos_block("0100", 0x0100);
    dos_block("1000", 0x1000);
    dos_block("1001", 0x1001);
    dos_block("2800", 0x2800);
    dos_block("ffff", 0xFFFF);
    pm_regs(&regs, 0);
    pm_dpmi(0x0100, &regs);
    dos_line("dos_allocate_0");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    if ((regs.flags & DOS_CARRY) != 0) {
        dos_hex("ax", (WORD) regs.eax, 4);
    }
    dos_flush();
    if ((regs.flags & DOS_CARRY) == 0) {
        pm_show_selector("dos_block_0", "0000", (WORD) regs.edx, (DWORD) (WORD) regs.eax << 4);
        regs.edx = (WORD) regs.edx;
        pm_dpmi(0x0101, &regs);
    }
    pm_regs(&regs, 0);
    regs.edx = 0;
    pm_dpmi(0x0101, &regs);
    failure("dos_free_bad", "0000", &regs);
    pm_regs(&regs, 0);
    regs.edx = dos_ds();
    pm_dpmi(0x0101, &regs);
    failure("dos_free_bad", "own_ds", &regs);
}

/* A block's address as a selector's base sees it: its first and last bytes, zero or not, writable. */
static void use_block(const char *what, DWORD address, DWORD size)
{
    PmRegs regs;
    DWORD i;
    int zero = 1;
    DWORD step = size > 0x40000UL ? 4093 : 61;

    pm_regs(&regs, 0);
    regs.ebx = flat;
    regs.ecx = (WORD) (address >> 16);
    regs.edx = (WORD) address;
    pm_dpmi(0x0007, &regs);
    pm_regs(&regs, 0);
    regs.ebx = flat;
    size = (size + PAGE - 1) & ~(PAGE - 1);
    regs.ecx = (WORD) ((size - 1) >> 16);
    regs.edx = (WORD) (size - 1);
    pm_dpmi(0x0008, &regs);
    for (i = 0; i < size; i += step) {
        if (pm_peek(flat, i) != 0) {
            zero = 0;
            break;
        }
    }
    pm_poked(flat, 0, 0x12345678UL);
    pm_poked(flat, size - 4, 0x9ABCDEF0UL);
    dos_line("block_used");
    dos_text("of", what);
    dos_dec("zero", zero);
    dos_dec("first", pm_peekd(flat, 0) == 0x12345678UL);
    dos_dec("last", pm_peekd(flat, size - 4) == 0x9ABCDEF0UL);
    dos_flush();
}

static int block(const char *what, DWORD size, DWORD *address, DWORD *handle)
{
    PmRegs regs;

    if (call(0x0501, size, 0, &regs)) {
        failure("block", what, &regs);
        return 0;
    }
    *address = ((DWORD) (WORD) regs.ebx << 16) | (WORD) regs.ecx;
    *handle = ((DWORD) (WORD) regs.esi << 16) | (WORD) regs.edi;
    dos_line("block");
    dos_text("of", what);
    dos_dec("cf", 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("page_offset", *address & 0xFFF, 3);
    dos_dec("handle_is_address", *handle == *address);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_block");
        dos_text("of", what);
        dos_hex("address", *address, 8);
        dos_hex("handle", *handle, 8);
        dos_flush();
    }

    return 1;
}

static void blocks(void)
{
    PmRegs regs;
    DWORD address;
    DWORD handle;
    DWORD moved;
    DWORD again;
    DWORD addresses[BLOCKS];
    DWORD handles[BLOCKS];
    int count;
    int i;

    call(0x0501, 0, 0, &regs);
    failure("block", "0", &regs);
    call(0x0501, 0xFFFFFFFFUL, 0, &regs);
    failure("block", "ffffffff", &regs);
    call(0x0501, 0x40000000UL, 0, &regs);
    failure("block", "40000000", &regs);
    if (block("1", 1, &address, &handle)) {
        use_block("1", address, 1);
        call(0x0502, 0, handle, &regs);
        failure("block_free", "1", &regs);
        call(0x0502, 0, handle, &regs);
        failure("block_free_again", "1", &regs);
    }
    if (block("10000", 0x10000UL, &address, &handle)) {
        use_block("10000", address, 0x10000UL);
        /* Grown to 1 MB, then shrunk: whether it moves, and whether what it held goes with it. */
        call(0x0503, 0x100000UL, handle, &regs);
        moved = ((DWORD) (WORD) regs.ebx << 16) | (WORD) regs.ecx;
        again = ((DWORD) (WORD) regs.esi << 16) | (WORD) regs.edi;
        dos_line("block_grown");
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", (WORD) regs.eax, 4);
        if (pm_raw()) {
            dos_dec("same_address", moved == address);
            dos_dec("same_handle", again == handle);
        }
        dos_flush();
        if ((regs.flags & DOS_CARRY) == 0) {
            pm_regs(&regs, 0);
            regs.ebx = flat;
            regs.ecx = (WORD) (moved >> 16);
            regs.edx = (WORD) moved;
            pm_dpmi(0x0007, &regs);
            pm_regs(&regs, 0);
            regs.ebx = flat;
            regs.ecx = 0x000F;
            regs.edx = 0xFFFF;
            pm_dpmi(0x0008, &regs);
            dos_line("block_grown_holds");
            dos_dec("first", pm_peekd(flat, 0) == 0x12345678UL);
            dos_dec("old_last", pm_peekd(flat, 0xFFFC) == 0x9ABCDEF0UL);
            dos_dec("new_zero", pm_peekd(flat, 0x10000UL) == 0 && pm_peekd(flat, 0xFFFFCUL) == 0);
            dos_flush();
            address = moved;
            handle = again;
        }
        call(0x0503, 0x2000UL, handle, &regs);
        moved = ((DWORD) (WORD) regs.ebx << 16) | (WORD) regs.ecx;
        dos_line("block_shrunk");
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_dec("same_address", moved == address);
        dos_flush();
        handle = ((DWORD) (WORD) regs.esi << 16) | (WORD) regs.edi;
        call(0x0503, 0, handle, &regs);
        failure("block_resize", "0", &regs);
        call(0x0503, 0x40000000UL, handle, &regs);
        failure("block_resize", "40000000", &regs);
        call(0x0502, 0, handle, &regs);
        failure("block_free", "10000", &regs);
    }
    if (block("400000", 0x400000UL, &address, &handle)) {
        use_block("400000", address, 0x400000UL);
        show_amounts("with_4_mb");
        call(0x0502, 0, handle, &regs);
        failure("block_free", "400000", &regs);
    }
    call(0x0502, 0, 0, &regs);
    failure("block_free_bad", "0", &regs);
    call(0x0502, 0, 0x12345678UL, &regs);
    failure("block_free_bad", "12345678", &regs);
    call(0x0503, 0x1000UL, 0x12345678UL, &regs);
    failure("block_resize_bad", "12345678", &regs);
    /* A row of small ones: how far apart they lie. */
    for (count = 0; count < BLOCKS; count++) {
        if (call(0x0501, 0x1000UL, 0, &regs)) {
            break;
        }
        addresses[count] = ((DWORD) (WORD) regs.ebx << 16) | (WORD) regs.ecx;
        handles[count] = ((DWORD) (WORD) regs.esi << 16) | (WORD) regs.edi;
    }
    dos_line("row");
    dos_dec("count", count);
    dos_flush();
    if (pm_raw()) {
        for (i = 0; i < count; i += 4) {
            int k;

            dos_line("raw_row");
            for (k = i; k < i + 4 && k < count; k++) {
                dos_hex("a", addresses[k], 8);
            }
            dos_flush();
        }
    }
    for (i = 0; i < count; i++) {
        call(0x0502, 0, handles[i], &regs);
    }
    /* The largest it names is there to be had. */
    pm_regs(&regs, 0);
    regs.edi = (WORD) amounts;
    pm_dpmi(0x0500, &regs);
    if (pm_raw()) {
        DWORD largest = amounts[0];

        dos_line("raw_largest");
        dos_hex("size", largest, 8);
        dos_dec("cf", call(0x0501, largest, 0, &regs));
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_flush();
        if ((regs.flags & DOS_CARRY) == 0) {
            call(0x0502, 0, ((DWORD) (WORD) regs.esi << 16) | (WORD) regs.edi, &regs);
        }
    }
}

/* 0600h to 0604h and 0700h to 0703h over a block, and over addresses that are nobody's. */
static void paging(void)
{
    static const WORD functions[] = {0x0600, 0x0601, 0x0602, 0x0603, 0x0700, 0x0701, 0x0702, 0x0703};
    static const char *names[] = {"0600", "0601", "0602", "0603", "0700", "0701", "0702", "0703"};
    PmRegs regs;
    DWORD address;
    DWORD handle;
    DWORD own;
    WORD lent;
    int i;

    pm_regs(&regs, 0);
    pm_dpmi(0x0604, &regs);
    dos_line("page_size");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("bx", (WORD) regs.ebx, 4);
    dos_hex("cx", (WORD) regs.ecx, 4);
    dos_flush();
    if (block("8000", 0x8000UL, &address, &handle)) {
        for (i = 0; i < 8; i++) {
            call(functions[i], address, 0x8000UL, &regs);
            failure("paging_block", names[i], &regs);
        }
        /* Locked twice, unlocked twice, and once too often. */
        call(0x0600, address, 0x1000UL, &regs);
        call(0x0600, address, 0x1000UL, &regs);
        call(0x0601, address, 0x1000UL, &regs);
        failure("unlock", "first", &regs);
        call(0x0601, address, 0x1000UL, &regs);
        failure("unlock", "second", &regs);
        call(0x0601, address, 0x1000UL, &regs);
        failure("unlock", "third", &regs);
        call(0x0502, 0, handle, &regs);
    }
    /* A page of DOS memory asked for the purpose: 0703h may throw away what it holds. */
    pm_regs(&regs, 0);
    regs.ebx = 0x200;
    if (pm_dpmi(0x0100, &regs)) {
        failure("paging_dos", "0100", &regs);
        return;
    }
    lent = (WORD) regs.edx;
    own = (((DWORD) (WORD) regs.eax << 4) + PAGE - 1) & ~(PAGE - 1);
    for (i = 0; i < 8; i++) {
        call(functions[i], own, 0x1000UL, &regs);
        failure("paging_dos", names[i], &regs);
    }
    call(0x0600, 0x7F000000UL, 0x1000UL, &regs);
    failure("lock_nothing", "7f000000", &regs);
    call(0x0600, own, 0, &regs);
    failure("lock_nothing", "size_0", &regs);
    pm_regs(&regs, 0);
    regs.edx = lent;
    pm_dpmi(0x0101, &regs);
}

/* 0800h: a physical range as linear memory. The BIOS's own copy below 4 GB is there on any PC. */
static void physical(void)
{
    PmRegs regs;
    DWORD address;

    call(0x0800, 0xFFFF0000UL, 0x10000UL, &regs);
    address = ((DWORD) (WORD) regs.ebx << 16) | (WORD) regs.ecx;
    failure("physical", "ffff0000", &regs);
    if ((regs.flags & DOS_CARRY) == 0) {
        if (pm_raw()) {
            dos_line("raw_physical");
            dos_hex("address", address, 8);
            dos_flush();
        }
        pm_regs(&regs, 0);
        regs.ebx = flat;
        regs.ecx = (WORD) (address >> 16);
        regs.edx = (WORD) address;
        pm_dpmi(0x0007, &regs);
        pm_regs(&regs, 0);
        regs.ebx = flat;
        regs.edx = 0xFFFF;
        pm_dpmi(0x0008, &regs);
        /* The reset vector is a far jump. */
        dos_line("physical_reads");
        dos_hex("fff0", pm_peek(flat, 0xFFF0), 2);
        dos_flush();
        call(0x0801, address, 0, &regs);
        failure("physical_free", "ffff0000", &regs);
    }
    call(0x0800, 0x000A0000UL, 0x10000UL, &regs);
    failure("physical", "000a0000", &regs);
    call(0x0800, 0x00200000UL, 0x1000UL, &regs);
    failure("physical", "00200000", &regs);
    call(0x0800, 0xFFFF0000UL, 0, &regs);
    failure("physical", "size_0", &regs);
}

/* DOS's 48h, 49h and 4Ah from protected mode: what a paragraph count gets, and where it lies. */
static void dos_calls(void)
{
    static const DWORD wanted[] = {0x10UL, 0x1000UL, 0x1800UL};
    static const char *names[] = {"0010", "1000", "1800"};
    PmRegs regs;
    WORD selector;
    int i;

    for (i = 0; i < 3; i++) {
        pm_regs(&regs, 0x4800);
        regs.ebx = wanted[i];
        pm_int(0x21, &regs);
        dos_line("int21_48");
        dos_text("of", names[i]);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        if ((regs.flags & DOS_CARRY) != 0) {
            dos_hex("ax", (WORD) regs.eax, 4);
            dos_hex("ebx", regs.ebx, 8);
        }
        dos_flush();
        if ((regs.flags & DOS_CARRY) != 0) {
            continue;
        }
        selector = (WORD) regs.eax;
        dos_line("int21_48_block");
        dos_text("of", names[i]);
        dos_hex("rights", PM_RIGHTS(pm_lar(selector)), 4);
        dos_hex("limit", pm_lsl(selector), 8);
        dos_dec("above_1_mb", pm_base(selector) >= 0x100000UL);
        dos_flush();
        if (pm_raw()) {
            pm_show_selector("raw_int21_48", names[i], (WORD) (selector + 8), 0);
        }
        pm_regs(&regs, 0x4A00);
        regs.ebx = wanted[i] * 2;
        regs.es = selector;
        pm_int(0x21, &regs);
        dos_line("int21_4a");
        dos_text("of", names[i]);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        if ((regs.flags & DOS_CARRY) != 0) {
            dos_hex("ax", (WORD) regs.eax, 4);
        }
        dos_dec("es_same", regs.es == selector);
        dos_hex("limit", pm_lsl(selector), 8);
        dos_flush();
        pm_regs(&regs, 0x4900);
        regs.es = selector;
        pm_int(0x21, &regs);
        dos_line("int21_49");
        dos_text("of", names[i]);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_dec("es_same", regs.es == selector);
        dos_dec("es_zero", regs.es == 0);
        dos_flush();
    }
    pm_regs(&regs, 0x4800);
    regs.ebx = pm_bits == 32 ? 0xFFFFFFFFUL : 0xFFFFUL;
    pm_int(0x21, &regs);
    dos_line("int21_48_most");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_int21_48_most");
        dos_hex("ebx", regs.ebx, 8);
        dos_flush();
    }
    pm_regs(&regs, 0x4900);
    pm_int(0x21, &regs);
    dos_line("int21_49_bad");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
}

int dos_main(void)
{
    int amounts_only = dos_flag('M');
    PmRegs regs;

    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    show_amounts("at_start");
    if (!amounts_only) {
        pm_regs(&regs, 0);
        regs.ecx = 1;
        pm_dpmi(0x0000, &regs);
        flat = (WORD) regs.eax;
        dos_memory();
        dos_commit();
        blocks();
        dos_commit();
        paging();
        dos_commit();
        physical();
        dos_calls();
        show_amounts("at_end");
    }
    dos_end(0);
    pm_exit(0);

    return 0;
}
