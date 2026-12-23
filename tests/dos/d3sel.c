/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3SEL: DPMI's descriptor services, INT 31h 0000h to 000Dh. What each
 * answers for good and bad selectors, bases, limits and access rights, and
 * what the descriptor then holds (000Bh's eight bytes). Every one of the 256
 * access bytes is tried through 0009h and 000Ch; which are taken goes out as
 * a map of 256 bits, byte 0's lowest bit first.
 *
 *   /B:16 or /B:32   the client's width
 */
#include "pm.h"

const char dos_name[] = "D3SEL";

#define SELECTORS 8192

static WORD taken[SELECTORS];
static WORD increment;

/* INT 31h with BX, CX and DX; AX goes in as the function alone. */
static int call(WORD function, WORD bx, WORD cx, WORD dx, PmRegs *regs)
{
    pm_regs(regs, 0);
    regs->ebx = bx;
    regs->ecx = cx;
    regs->edx = dx;

    return pm_dpmi(function, regs);
}

/* A call that answers no value: its carry, and AX as it came back. */
static void plain(const char *tag, const char *what, WORD function, WORD bx, WORD cx, WORD dx)
{
    PmRegs regs;
    int failed = call(function, bx, cx, dx, &regs);

    dos_line(tag);
    dos_text("of", what);
    dos_dec("cf", failed);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
}

static WORD allocate(WORD count)
{
    PmRegs regs;

    return call(0x0000, 0, count, 0, &regs) ? 0 : (WORD) regs.eax;
}

static int release(WORD selector)
{
    PmRegs regs;

    return call(0x0001, selector, 0, 0, &regs);
}

/* 000Bh's eight bytes, or its failure. */
static int descriptor(WORD selector, BYTE *bytes, WORD *error)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = selector;
    regs.edi = (WORD) bytes;
    if (pm_dpmi(0x000B, &regs)) {
        *error = (WORD) regs.eax;
        return 0;
    }

    return 1;
}

static void show_descriptor(const char *tag, const char *what, WORD selector)
{
    static BYTE bytes[8];
    WORD error;

    dos_line(tag);
    dos_text("of", what);
    if (descriptor(selector, bytes, &error)) {
        dos_bytes("bytes", dos_ds(), (WORD) bytes, 8);
    } else {
        dos_dec("cf", 1);
        dos_hex("ax", error, 4);
    }
    dos_flush();
}

static int set_descriptor(WORD selector, const BYTE *bytes, WORD *answer)
{
    PmRegs regs;
    int failed;

    pm_regs(&regs, 0);
    regs.ebx = selector;
    regs.edi = (WORD) bytes;
    failed = pm_dpmi(0x000C, &regs);
    *answer = (WORD) regs.eax;

    return failed;
}

static void show_map(const char *tag, WORD high, const BYTE *map)
{
    dos_line(tag);
    dos_hex("ch", high, 2);
    dos_bytes("map", dos_ds(), (WORD) map, 32);
    dos_flush();
}

/* Selectors that name nothing a program may touch: null, the GDT's, one never allocated. */
static void bad_selectors(const char *tag, WORD function, WORD spare, WORD cx, WORD dx)
{
    plain(tag, "0000", function, 0x0000, cx, dx);
    plain(tag, "0003", function, 0x0003, cx, dx);
    plain(tag, "0008", function, 0x0008, cx, dx);
    plain(tag, "0028", function, 0x0028, cx, dx);
    plain(tag, "free", function, spare, cx, dx);
    plain(tag, "fff7", function, 0xFFF7, cx, dx);
}

static void allocation(void)
{
    WORD s[6];
    WORD again[2];
    WORD three;
    PmRegs regs;
    int i;

    call(0x0003, 0, 0, 0, &regs);
    increment = (WORD) regs.eax;
    dos_line("increment");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("ax", increment, 4);
    dos_flush();
    dos_line("allocate_0");
    dos_dec("cf", call(0x0000, 0, 0, 0, &regs));
    if ((regs.flags & DOS_CARRY) != 0) {
        dos_hex("ax", (WORD) regs.eax, 4);
    }
    dos_flush();
    plain("allocate_many", "ffff", 0x0000, 0, 0xFFFF, 0);
    plain("allocate_many", "2000", 0x0000, 0, 0x2000, 0);
    three = allocate(3);
    dos_line("allocate_3");
    dos_dec("ldt", (three >> 2) & 1);
    dos_dec("rpl", three & 3);
    dos_flush();
    show_descriptor("new", "first", three);
    show_descriptor("new", "second", three + increment);
    show_descriptor("new", "third", three + 2 * increment);
    pm_show_selector("new_seen", "first", three, 0);
    plain("free_middle", "second", 0x0001, three + increment, 0, 0);
    show_descriptor("after_free", "first", three);
    show_descriptor("after_free", "second", three + increment);
    show_descriptor("after_free", "third", three + 2 * increment);
    plain("free_again", "second", 0x0001, three + increment, 0, 0);
    release(three);
    release(three + 2 * increment);
    for (i = 0; i < 6; i++) {
        s[i] = allocate(1);
    }
    dos_line("order");
    for (i = 1; i < 6; i++) {
        static const char *keys[6] = {"", "s1", "s2", "s3", "s4", "s5"};

        dos_dec(keys[i], (long) (int) (s[i] - s[i - 1]));
    }
    dos_flush();
    release(s[1]);
    release(s[3]);
    again[0] = allocate(1);
    again[1] = allocate(1);
    dos_line("reuse");
    dos_dec("first_is_s1", again[0] == s[1]);
    dos_dec("second_is_s3", again[1] == s[3]);
    dos_dec("first_is_s3", again[0] == s[3]);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_selectors");
        for (i = 0; i < 6; i++) {
            static const char *keys[6] = {"s0", "s1", "s2", "s3", "s4", "s5"};

            dos_hex(keys[i], s[i], 4);
        }
        dos_hex("a0", again[0], 4);
        dos_hex("a1", again[1], 4);
        dos_flush();
    }
    release(s[0]);
    release(s[2]);
    release(s[4]);
    release(s[5]);
    release(again[0]);
    release(again[1]);
}

/* Freed while ES, FS and GS hold it: what they hold when INT 31h comes back. */
static void free_loaded(void)
{
    WORD selector = allocate(1);
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = selector;
    regs.es = selector;
    regs.fs = selector;
    regs.gs = selector;
    pm_dpmi(0x0001, &regs);
    dos_line("free_loaded");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("es_zero", regs.es == 0);
    dos_dec("fs_zero", regs.fs == 0);
    dos_dec("gs_zero", regs.gs == 0);
    dos_dec("es_kept", regs.es == selector);
    dos_flush();
}

static void segments(void)
{
    static const WORD wanted[] = {0x0000, 0x0040, 0xA000, 0xB800, 0xF000, 0xFFFF};
    static const char *names[] = {"0000", "0040", "a000", "b800", "f000", "ffff"};
    PmRegs regs;
    WORD first;
    int i;

    for (i = 0; i < 6; i++) {
        int failed = call(0x0002, wanted[i], 0, 0, &regs);

        if (failed) {
            dos_line("segment");
            dos_text("of", names[i]);
            dos_dec("cf", 1);
            dos_hex("ax", (WORD) regs.eax, 4);
            dos_flush();
            continue;
        }
        first = (WORD) regs.eax;
        pm_show_selector("segment", names[i], first, (DWORD) wanted[i] << 4);
        call(0x0002, wanted[i], 0, 0, &regs);
        dos_line("segment_again");
        dos_text("of", names[i]);
        dos_dec("same", (WORD) regs.eax == first);
        dos_flush();
    }
    call(0x0002, 0xB000, 0, 0, &regs);
    first = (WORD) regs.eax;
    show_descriptor("segment_bytes", "b000", first);
    plain("segment_free", "b000", 0x0001, first, 0, 0);
    call(0x0002, 0xB000, 0, 0, &regs);
    dos_line("segment_after_free");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("same", (WORD) regs.eax == first);
    dos_flush();
    pm_show_selector("segment_after_free", "b000", (WORD) regs.eax, 0xB0000UL);
}

static void bases(WORD selector, WORD spare)
{
    static const DWORD wanted[] = {0x00000000UL, 0x000FFFF0UL, 0x00100000UL, 0x12345678UL,
                                   0x80000000UL, 0xC0000000UL, 0xFFFFFFFFUL};
    int i;

    bad_selectors("base_get", 0x0006, spare, 0, 0);
    bad_selectors("base_set", 0x0007, spare, 0, 0);
    /* The same descriptor by selectors of another privilege: RPL 0. */
    plain("base_get", "rpl_0", 0x0006, selector & 0xFFFC, 0, 0);
    for (i = 0; i < 7; i++) {
        PmRegs regs;
        int failed = call(0x0007, selector, (WORD) (wanted[i] >> 16), (WORD) wanted[i], &regs);

        dos_line("base");
        dos_hex("to", wanted[i], 8);
        dos_dec("cf", failed);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_hex("now", pm_base(selector), 8);
        dos_flush();
    }
    {
        PmRegs regs;

        call(0x0007, selector, 0, 0, &regs);
    }
}

static void limits(WORD selector, WORD spare)
{
    static const DWORD wanted[] = {0x00000000UL, 0x00000001UL, 0x0000FFFFUL, 0x00010000UL,
                                   0x000FFFFFUL, 0x00100000UL, 0x00100FFFUL, 0x001FFFFEUL,
                                   0x001FFFFFUL, 0x7FFFFFFFUL, 0xFFFFFFFFUL};
    static BYTE bytes[8];
    WORD error;
    int i;

    bad_selectors("limit_set", 0x0008, spare, 0, 0);
    for (i = 0; i < 11; i++) {
        PmRegs regs;
        int failed = call(0x0008, selector, (WORD) (wanted[i] >> 16), (WORD) wanted[i], &regs);

        dos_line("limit");
        dos_hex("to", wanted[i], 8);
        dos_dec("cf", failed);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_hex("lsl", pm_lsl(selector), 8);
        if (descriptor(selector, bytes, &error)) {
            dos_hex("byte6", bytes[6], 2);
        }
        dos_flush();
    }
    {
        PmRegs regs;

        call(0x0008, selector, 0, 0xFFFF, &regs);
    }
}

/* Every access byte through 0009h, with each of these in CH. */
static void rights(WORD selector, WORD spare)
{
    static const BYTE highs[] = {0x00, 0x10, 0x20, 0x40, 0x80, 0xC0, 0x0F};
    static const WORD shown[] = {0x00F2, 0x00FA, 0x40F2, 0x00F0, 0x00F6, 0x00F4, 0x00FE, 0x00F8,
                                 0x0072, 0x0092, 0x00B2, 0x00D2, 0x00E2, 0x20F2, 0x10F2, 0x4FF2,
                                 0xC0F2, 0x80F2, 0x00F3};
    static BYTE map[32];
    static BYTE bytes[8];
    WORD error;
    int h;
    int i;

    bad_selectors("rights_set", 0x0009, spare, 0x00F2, 0);
    for (i = 0; i < (int) (sizeof(shown) / sizeof(shown[0])); i++) {
        PmRegs regs;
        int failed = call(0x0009, selector, shown[i], 0, &regs);

        dos_line("rights");
        dos_hex("cx", shown[i], 4);
        dos_dec("cf", failed);
        dos_hex("ax", (WORD) regs.eax, 4);
        if (descriptor(selector, bytes, &error)) {
            dos_bytes("bytes", dos_ds(), (WORD) bytes, 8);
        } else {
            dos_hex("then", error, 4);
        }
        dos_flush();
    }
    for (h = 0; h < 7; h++) {
        for (i = 0; i < 32; i++) {
            map[i] = 0;
        }
        for (i = 0; i < 256; i++) {
            PmRegs regs;

            if (!call(0x0009, selector, (WORD) (((WORD) highs[h] << 8) | i), 0, &regs)) {
                map[i >> 3] |= (BYTE) (1 << (i & 7));
            }
        }
        show_map("rights_map", highs[h], map);
    }
    {
        PmRegs regs;

        call(0x0009, selector, 0x00F2, 0, &regs);
    }
}

static void aliases(WORD selector, WORD spare)
{
    PmRegs regs;
    WORD alias;

    bad_selectors("alias", 0x000A, spare, 0, 0);
    plain("alias", "data", 0x000A, selector, 0, 0);
    if (call(0x000A, dos_cs(), 0, 0, &regs)) {
        dos_line("alias_cs");
        dos_dec("cf", 1);
        dos_hex("ax", (WORD) regs.eax, 4);
        dos_flush();
        return;
    }
    alias = (WORD) regs.eax;
    pm_show_selector("alias_cs", "new", alias, (DWORD) pm_real_cs << 4);
    dos_line("alias_twice");
    call(0x000A, dos_cs(), 0, 0, &regs);
    dos_dec("same", (WORD) regs.eax == alias);
    dos_flush();
    if ((WORD) regs.eax != alias) {
        release((WORD) regs.eax);
    }
    release(alias);
    /* A code segment of our own, 4660 bytes at 12340h: what its alias takes from it. */
    call(0x0007, selector, 0x0001, 0x2340, &regs);
    call(0x0008, selector, 0, 0x1233, &regs);
    call(0x0009, selector, 0x40FA, 0, &regs);
    show_descriptor("code_32", "itself", selector);
    if (!call(0x000A, selector, 0, 0, &regs)) {
        alias = (WORD) regs.eax;
        show_descriptor("code_32", "alias", alias);
        release(alias);
    }
    /* Not present, which 0009h may or may not allow. */
    call(0x0009, selector, 0x007A, 0, &regs);
    plain("alias", "absent_code", 0x000A, selector, 0, 0);
    call(0x0009, selector, 0x00F2, 0, &regs);
}

/* 000Ch: what it takes, whole descriptors, then every access byte. */
static void whole(WORD selector, WORD spare)
{
    static const BYTE shown[][8] = {
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0xF2, 0x00, 0x00}, /* data, 64 KB */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0xF2, 0xCF, 0x00}, /* data, 4 GB, 32-bit */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0xFA, 0xCF, 0x00}, /* code, 4 GB, 32-bit */
        {0xFF, 0xFF, 0x45, 0x23, 0x01, 0xF3, 0x0F, 0x80}, /* data, 1 MB, high base */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0xF2, 0x20, 0x00}, /* the bit that must be 0 */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0xF2, 0x10, 0x00}, /* the one left to the program */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0x72, 0x00, 0x00}, /* not present */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, /* nothing */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0x92, 0x00, 0x00}, /* the system's privilege */
        {0x00, 0x00, 0x08, 0x00, 0x00, 0xEC, 0x00, 0x00}, /* a call gate */
        {0xFF, 0xFF, 0x00, 0x00, 0x00, 0xFE, 0x00, 0x00}, /* code, conforming */
        {0xFF, 0x0F, 0x00, 0x00, 0x00, 0xF6, 0x40, 0x00}, /* data, growing down, 32-bit */
    };
    static BYTE now[8];
    static BYTE map[32];
    static BYTE bytes[8];
    PmRegs regs;
    static const WORD bad[] = {0x0000, 0x0008, 0xFFF7};
    WORD answer;
    WORD error;
    int i;
    int h;

    for (i = 0; i < 3; i++) {
        dos_line("set_bad");
        dos_hex("bx", bad[i], 4);
        dos_dec("cf", set_descriptor(bad[i], shown[0], &answer));
        dos_hex("ax", answer, 4);
        dos_flush();
    }
    dos_line("set_bad");
    dos_text("bx", "free");
    dos_dec("cf", set_descriptor(spare, shown[0], &answer));
    dos_hex("ax", answer, 4);
    dos_flush();
    show_descriptor("get_bad", "0000", 0x0000);
    show_descriptor("get_bad", "0008", 0x0008);
    show_descriptor("get_bad", "free", spare);
    show_descriptor("get_bad", "rpl_0", selector & 0xFFFC);
    for (i = 0; i < (int) (sizeof(shown) / 8); i++) {
        dos_line("set");
        dos_bytes("to", dos_ds(), (WORD) shown[i], 8);
        dos_dec("cf", set_descriptor(selector, shown[i], &answer));
        dos_hex("ax", answer, 4);
        if (descriptor(selector, now, &error)) {
            dos_bytes("now", dos_ds(), (WORD) now, 8);
        } else {
            dos_hex("then", error, 4);
        }
        dos_flush();
        set_descriptor(selector, shown[0], &answer);
    }
    for (h = 0; h < 2; h++) {
        for (i = 0; i < 32; i++) {
            map[i] = 0;
        }
        for (i = 0; i < 8; i++) {
            bytes[i] = shown[0][i];
        }
        bytes[6] = h == 0 ? 0x00 : 0x40;
        for (i = 0; i < 256; i++) {
            bytes[5] = (BYTE) i;
            if (!set_descriptor(selector, bytes, &answer)) {
                map[i >> 3] |= (BYTE) (1 << (i & 7));
            }
        }
        show_map("set_map", bytes[6], map);
    }
    call(0x0009, selector, 0x00F2, 0, &regs);
    call(0x0007, selector, 0, 0, &regs);
    call(0x0008, selector, 0, 0xFFFF, &regs);
}

/* 000Dh: the sixteen descriptors kept for it, then others. */
static void specific(WORD spare)
{
    PmRegs regs;
    WORD map = 0;
    WORD again = 0;
    WORD error = 0;
    WORD i;

    for (i = 0; i < 16; i++) {
        if (!call(0x000D, (WORD) (i * 8 + 7), 0, 0, &regs)) {
            map |= (WORD) (1 << i);
        } else {
            error = (WORD) regs.eax;
        }
    }
    dos_line("specific");
    dos_hex("taken", map, 4);
    dos_hex("ax", error, 4);
    dos_flush();
    show_descriptor("specific_new", "0057", 0x0057);
    for (i = 0; i < 16; i++) {
        if (!call(0x000D, (WORD) (i * 8 + 7), 0, 0, &regs)) {
            again |= (WORD) (1 << i);
        } else {
            error = (WORD) regs.eax;
        }
    }
    dos_line("specific_again");
    dos_hex("taken", again, 4);
    dos_hex("ax", error, 4);
    dos_flush();
    for (i = 0; i < 16; i++) {
        if ((map & (1 << i)) != 0) {
            release((WORD) (i * 8 + 7));
        }
    }
    plain("specific_other", "0000", 0x000D, 0x0000, 0, 0);
    plain("specific_other", "0008", 0x000D, 0x0008, 0, 0);
    plain("specific_other", "0054", 0x000D, 0x0054, 0, 0);
    release(0x0054);
    plain("specific_other", "0055", 0x000D, 0x0055, 0, 0);
    release(0x0055);
    plain("specific_other", "in_use", 0x000D, dos_ds(), 0, 0);
    plain("specific_other", "free", 0x000D, spare, 0, 0);
    release(spare);
}

/* How many there are, one at a time, and where the last ones lie. */
static void all(void)
{
    WORD count = 0;
    PmRegs regs;
    WORD i;
    WORD backward = 0;
    WORD lowest = 0xFFFF;
    WORD highest = 0;

    while (count < SELECTORS && !call(0x0000, 0, 1, 0, &regs)) {
        taken[count++] = (WORD) regs.eax;
    }
    for (i = 0; i < count; i++) {
        if (i != 0 && taken[i] < taken[i - 1]) {
            backward++;
        }
        if (taken[i] < lowest) {
            lowest = taken[i];
        }
        if (taken[i] > highest) {
            highest = taken[i];
        }
    }
    dos_line("none_left");
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_all");
        dos_dec("count", count);
        dos_hex("first", taken[0], 4);
        dos_hex("last", taken[count - 1], 4);
        dos_hex("lowest", lowest, 4);
        dos_hex("highest", highest, 4);
        dos_dec("backward", backward);
        dos_flush();
    }
    for (i = 0; i < count; i++) {
        release(taken[i]);
    }
    count = 0;
    while (count < 4 && !call(0x0000, 0, 1, 0, &regs)) {
        count++;
    }
    dos_line("after_all");
    dos_dec("four_more", count == 4);
    dos_flush();
}

int dos_main(void)
{
    WORD selector;
    WORD spare;

    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    allocation();
    free_loaded();
    segments();
    selector = allocate(1);
    /* A selector that was allocated and is free again: near those in use, naming nothing. */
    spare = allocate(1);
    release(spare);
    bad_selectors("free", 0x0001, spare, 0, 0);
    plain("reserved", "0004", 0x0004, selector, 0, 0);
    plain("reserved", "0005", 0x0005, selector, 0, 0);
    bases(selector, spare);
    limits(selector, spare);
    rights(selector, spare);
    aliases(selector, spare);
    whole(selector, spare);
    release(selector);
    specific(spare);
    dos_commit();
    all();
    dos_end(0);
    pm_exit(0);

    return 0;
}
