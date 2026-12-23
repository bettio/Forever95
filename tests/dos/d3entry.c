/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3ENTRY: how a DOS program becomes a DPMI client, and what it finds then.
 * What 2Fh 1687h and 1686h answer; every register across the switch; the six
 * segment registers' descriptors; the PSP's bytes, the interrupt vectors and
 * the host's data area compared before and after; the PSP and the disk
 * transfer area as DOS names them from protected mode.
 *
 *   /B:16 or /B:32   the client's width
 *   /N:16 or /N:32   then runs itself as a second client of that width, by
 *                    4Bh, and looks at its own state again
 *   /C:n             the exit code, by 4Ch from protected mode
 */
#include "pm.h"

const char dos_name[] = "D3ENTRY";

#define PSP_SIZE 256
#define VECTORS 256
#define HOST_FILL 0xEEU

static BYTE psp_before[PSP_SIZE];
static WORD vectors_before[VECTORS * 2];
static WORD host_paragraphs;
static WORD real_environment;

static void multiplex(const char *tag, WORD ax)
{
    PmRegs regs;

    pm_regs(&regs, ax);
    pm_int(0x2F, &regs);
    pm_show(tag, &regs);
}

static void keep_before(void)
{
    WORD i;

    for (i = 0; i < PSP_SIZE; i++) {
        psp_before[i] = dos_peek(pm_real_psp, i);
    }
    for (i = 0; i < VECTORS * 2; i++) {
        vectors_before[i] = dos_peekw(0, (WORD) (i * 2));
    }
    for (i = 0; i < host_paragraphs * 16U; i++) {
        dos_poke(pm_host, i, HOST_FILL);
    }
    real_environment = dos_peekw(pm_real_psp, 0x2C);
}

/* Every register but EAX's low half held a value of its own: which came back as they were. */
static void show_registers(void)
{
    const DWORD *before = &pm_before.eax;
    const DWORD *after = &pm_after.eax;
    static const char *names[8] = {"eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp"};
    int i;

    dos_line("kept");
    for (i = 0; i < 7; i++) {
        dos_dec(names[i], before[i] == after[i]);
    }
    dos_hex("sp", (WORD) (after[7] - before[7]), 4);
    dos_hex("esp_high", after[7] >> 16, 4);
    dos_flush();
    for (i = 0; i < 7; i++) {
        if (before[i] != after[i]) {
            dos_line("changed");
            dos_text("of", names[i]);
            dos_hex("from", before[i], 8);
            dos_hex("to", after[i], 8);
            dos_flush();
        }
    }
    dos_line("flags");
    dos_hex("before", pm_before.eflags, 8);
    dos_hex("after", pm_after.eflags, 8);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_registers");
        dos_hex("cs", pm_after.cs, 4);
        dos_hex("ds", pm_after.ds, 4);
        dos_hex("es", pm_after.es, 4);
        dos_hex("fs", pm_after.fs, 4);
        dos_hex("gs", pm_after.gs, 4);
        dos_hex("ss", pm_after.ss, 4);
        dos_hex("esp", pm_after.esp, 8);
        dos_flush();
    }
}

static void show_selectors(const char *tag)
{
    pm_show_selector(tag, "cs", pm_after.cs, (DWORD) pm_real_cs << 4);
    pm_show_selector(tag, "ds", pm_after.ds, (DWORD) pm_real_ds << 4);
    pm_show_selector(tag, "ss", pm_after.ss, (DWORD) pm_real_ds << 4);
    pm_show_selector(tag, "es", pm_after.es, (DWORD) pm_real_psp << 4);
    pm_show_selector(tag, "fs", pm_after.fs, 0);
    pm_show_selector(tag, "gs", pm_after.gs, 0);
}

static void show_psp(void)
{
    WORD environment;
    WORD i;
    WORD first = 0;
    WORD last = 0;
    WORD count = 0;
    PmRegs regs;

    /*
     * A call of DOS's, which changes two words of the PSP: on Windows 95 every
     * line above had made one, being written to a file, where the console's
     * are held to the end.
     */
    pm_regs(&regs, 0x3000);
    pm_int(0x21, &regs);
    for (i = 0; i < PSP_SIZE; i++) {
        if (dos_peek(pm_psp, i) != psp_before[i]) {
            if (count == 0) {
                first = i;
            }
            last = i;
            count++;
        }
    }
    dos_line("psp_changed");
    dos_dec("bytes", count);
    dos_hex("first", first, 2);
    dos_hex("last", last, 2);
    dos_flush();
    environment = dos_peekw(pm_psp, 0x2C);
    pm_show_selector("environment", "psp:2c", environment, (DWORD) real_environment << 4);
}

static void show_vectors(void)
{
    PmRegs regs;
    WORD zero;
    WORD i;
    WORD count = 0;

    pm_regs(&regs, 0);
    if (pm_dpmi(0x0002, &regs)) {
        dos_line("vectors");
        dos_text("segment_0", "refused");
        dos_flush();
        return;
    }
    zero = (WORD) regs.eax;
    for (i = 0; i < VECTORS; i++) {
        WORD offset = dos_peekw(zero, (WORD) (i * 4));
        WORD segment = dos_peekw(zero, (WORD) (i * 4 + 2));

        if (offset != vectors_before[i * 2] || segment != vectors_before[i * 2 + 1]) {
            count++;
            dos_line("vector_changed");
            dos_hex("of", i, 2);
            dos_flush();
        }
    }
    dos_line("vectors");
    dos_dec("changed", count);
    dos_flush();
}

/* What the host wrote into its data area by now: its size, and how much no longer holds the fill. */
static void show_host_area(void)
{
    PmRegs regs;
    WORD area;
    WORD i;
    WORD count = 0;

    if (!pm_raw()) {
        return;
    }
    pm_regs(&regs, 0);
    regs.ebx = pm_host;
    if (host_paragraphs == 0 || pm_dpmi(0x0002, &regs)) {
        return;
    }
    area = (WORD) regs.eax;
    for (i = 0; i < host_paragraphs * 16U; i++) {
        if (dos_peek(area, i) != HOST_FILL) {
            count++;
        }
    }
    dos_line("raw_host_area");
    dos_hex("segment", pm_host, 4);
    dos_hex("paragraphs", host_paragraphs, 4);
    dos_dec("written", count);
    dos_flush();
}

static void show_system(void)
{
    BYTE tables[16];

    if (!pm_raw()) {
        return;
    }
    pm_tables(tables);
    dos_line("raw_system");
    dos_bytes("gdt", dos_ds(), (WORD) tables, 6);
    dos_bytes("idt", dos_ds(), (WORD) (tables + 6), 6);
    dos_bytes("ldt", dos_ds(), (WORD) (tables + 12), 2);
    dos_bytes("tr", dos_ds(), (WORD) (tables + 14), 2);
    dos_hex("msw", pm_msw(), 4);
    dos_flush();
}

/* DOS's own idea of the PSP and the disk transfer area, from protected mode. */
static void show_dos(void)
{
    PmRegs regs;

    pm_regs(&regs, 0x6200);
    pm_int(0x21, &regs);
    dos_line("psp_62h");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("is_es", (WORD) regs.ebx == pm_psp);
    dos_flush();
    pm_regs(&regs, 0x5100);
    pm_int(0x21, &regs);
    dos_line("psp_51h");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("is_es", (WORD) regs.ebx == pm_psp);
    dos_flush();
    pm_regs(&regs, 0x2F00);
    pm_int(0x21, &regs);
    dos_line("dta_2fh");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("is_psp", regs.es == pm_psp);
    dos_hex("ebx", regs.ebx, 8);
    dos_flush();
    pm_show_selector("dta_selector", "2fh's es", regs.es, (DWORD) pm_real_psp << 4);
    pm_regs(&regs, 0x3000);
    pm_int(0x21, &regs);
    dos_line("dos_30h");
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
}

/* The low megabyte's data as many programs reach it: selector 0040h, never asked of the host. */
static void show_fixed_selectors(void)
{
    static const WORD fixed[] = {0x0040, 0x0043, 0x0008, 0x0010, 0x0018, 0x0020, 0x0028, 0x0030, 0x0038};
    char name[5];
    int i;

    for (i = 0; i < (int) (sizeof(fixed) / sizeof(fixed[0])); i++) {
        static const char digits[] = "0123456789ABCDEF";

        if (i >= 2 && !pm_raw()) {
            break;
        }
        name[0] = digits[(fixed[i] >> 12) & 15];
        name[1] = digits[(fixed[i] >> 8) & 15];
        name[2] = digits[(fixed[i] >> 4) & 15];
        name[3] = digits[fixed[i] & 15];
        name[4] = '\0';
        pm_show_selector(i < 2 ? "fixed" : "raw_fixed", name, fixed[i], 0);
    }
}

/* The program run again as a client inside this one, its own lines in a file beside these. */
static void run_inside(const char *width)
{
    static char path[] = "D3ENTRY.EXE";
    static char tail[128];
    static BYTE block[32];
    static BYTE fcb[37];
    const char *output = dos_option('O');
    char kept[100];
    PmRegs regs;
    int length = 0;
    int dot = -1;
    int i;

    for (i = 0; output != 0 && output[i] != '\0' && i < 90; i++) {
        kept[i] = output[i];
        if (output[i] == '.') {
            dot = i;
        }
    }
    kept[i] = '\0';
    tail[1 + length++] = ' ';
    tail[1 + length++] = '/';
    tail[1 + length++] = 'B';
    tail[1 + length++] = ':';
    tail[1 + length++] = width[0];
    tail[1 + length++] = width[1];
    tail[1 + length++] = ' ';
    tail[1 + length++] = '/';
    tail[1 + length++] = 'C';
    tail[1 + length++] = ':';
    tail[1 + length++] = '7';
    if (!pm_raw()) {
        tail[1 + length++] = ' ';
        tail[1 + length++] = '/';
        tail[1 + length++] = 'T';
    }
    if (dot >= 0) {
        tail[1 + length++] = ' ';
        tail[1 + length++] = '/';
        tail[1 + length++] = 'O';
        tail[1 + length++] = ':';
        for (i = 0; kept[i] != '\0'; i++) {
            /* X.TXT's lines come beside in X.IN. */
            if (i == dot + 1) {
                tail[1 + length++] = 'I';
                tail[1 + length++] = 'N';
                break;
            }
            tail[1 + length++] = kept[i];
        }
    }
    tail[0] = (char) length;
    tail[1 + length] = '\r';
    /* The block: an environment word and far pointers for 16-bit clients, 48-bit pointers for 32-bit ones. */
    if (pm_bits == 32) {
        *(DWORD *) (block + 0) = (WORD) tail;
        *(WORD *) (block + 4) = dos_ds();
        *(DWORD *) (block + 6) = (WORD) fcb;
        *(WORD *) (block + 10) = dos_ds();
        *(DWORD *) (block + 12) = (WORD) fcb;
        *(WORD *) (block + 16) = dos_ds();
    } else {
        *(WORD *) (block + 0) = 0;
        *(WORD *) (block + 2) = (WORD) tail;
        *(WORD *) (block + 4) = dos_ds();
        *(WORD *) (block + 6) = (WORD) fcb;
        *(WORD *) (block + 8) = dos_ds();
        *(WORD *) (block + 10) = (WORD) fcb;
        *(WORD *) (block + 12) = dos_ds();
    }
    dos_line("inside_starts");
    dos_text("bits", width);
    dos_flush();
    dos_commit();
    pm_regs(&regs, 0x4B00);
    regs.edx = (WORD) path;
    regs.ebx = (WORD) block;
    pm_int(0x21, &regs);
    dos_line("inside_4b00");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    if ((regs.flags & DOS_CARRY) != 0) {
        dos_hex("ax", (WORD) regs.eax, 4);
    }
    dos_flush();
    pm_regs(&regs, 0x4D00);
    pm_int(0x21, &regs);
    dos_line("inside_4d");
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_flush();
    show_selectors("after_inside");
    pm_show_selector("after_inside", "alias", pm_code, (DWORD) pm_real_cs << 4);
    show_dos();
}

int dos_main(void)
{
    const char *inside = dos_option('N');
    char width[3];
    const char *code;
    BYTE exit_code = 0;
    WORD bits = pm_wanted();
    DosRegs found;
    int nested = inside != 0;

    if (nested) {
        width[0] = inside[0];
        width[1] = inside[1];
        width[2] = '\0';
    }
    code = dos_option('C');
    if (code != 0) {
        exit_code = (BYTE) (code[0] - '0');
    }
    pm_raw();
    pm_real_cs = dos_cs();
    pm_real_ds = dos_ds();
    pm_real_psp = dos_entry[9];
    multiplex("real_1686", 0x1686);
    if (!pm_find(&found)) {
        dos_line("no_host");
        dos_hex("ax", found.ax, 4);
        dos_flush();
        dos_end(0);
        return 1;
    }
    dos_line("real_1687");
    dos_hex("ax", found.ax, 4);
    dos_hex("bx", found.bx, 4);
    dos_hex("cl", found.cx & 0xFFU, 2);
    dos_hex("dx", found.dx, 4);
    dos_flush();
    if (pm_raw()) {
        dos_line("raw_1687");
        dos_hex("cx", found.cx, 4);
        dos_hex("si", found.si, 4);
        dos_hex("es", found.es, 4);
        dos_hex("di", found.di, 4);
        dos_flush();
    }
    host_paragraphs = found.si;
    if (!pm_host_area(found.si)) {
        dos_line("no_memory");
        dos_flush();
        dos_end(0);
        return 1;
    }
    keep_before();
    dos_line("client");
    dos_dec("bits", bits);
    dos_flush();
    dos_commit();
    pm_switch(bits == 32);
    if (pm_failed) {
        dos_line("no_switch");
        dos_hex("ax", (WORD) pm_after.eax, 4);
        dos_flush();
        dos_end(0);
        return 1;
    }
    pm_started(bits);
    show_registers();
    show_selectors("selector");
    dos_line("same");
    dos_dec("ds_ss", pm_after.ds == pm_after.ss);
    dos_dec("cs_writable", pm_verw(pm_after.cs));
    dos_dec("cs_readable", pm_verr(pm_after.cs));
    dos_dec("ds_writable", pm_verw(pm_after.ds));
    dos_flush();
    show_psp();
    show_vectors();
    show_host_area();
    show_system();
    show_fixed_selectors();
    show_dos();
    multiplex("protected_1686", 0x1686);
    multiplex("protected_1687", 0x1687);
    if (nested) {
        run_inside(width);
    }
    dos_line("leaving");
    dos_dec("code", exit_code);
    dos_flush();
    dos_end(0);
    pm_exit(exit_code);

    return 0;
}
