/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pm.h"

WORD pm_bits;
WORD pm_real_cs;
WORD pm_real_ds;
WORD pm_code;
WORD pm_bios_data;
WORD pm_real_psp;
WORD pm_psp;

void pm_regs(PmRegs *regs, WORD ax)
{
    regs->eax = ax;
    regs->ebx = 0;
    regs->ecx = 0;
    regs->edx = 0;
    regs->esi = 0;
    regs->edi = 0;
    regs->ebp = 0;
    regs->ds = dos_ds();
    regs->es = dos_ds();
    regs->fs = 0;
    regs->gs = 0;
    regs->flags_in = 0;
    regs->flags = 0;
}

int pm_dpmi(WORD function, PmRegs *regs)
{
    regs->eax = (regs->eax & 0xFFFF0000UL) | function;
    pm_int(0x31, regs);

    return (regs->flags & DOS_CARRY) != 0;
}

DWORD pm_base(WORD selector)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ebx = selector;
    if (pm_dpmi(0x0006, &regs)) {
        return PM_REFUSED;
    }

    return ((DWORD) (WORD) regs.ecx << 16) | (WORD) regs.edx;
}

void pm_code_word(WORD offset, WORD value)
{
    dos_pokew(pm_bits != 0 ? pm_code : dos_cs(), offset, value);
}

int pm_find(DosRegs *found)
{
    dos_regs(found, 0x1687);
    dos_int(0x2F, found);
    pm_entry = ((DWORD) found->es << 16) | found->di;

    return found->ax == 0;
}

int pm_host_area(WORD paragraphs)
{
    DosRegs regs;

    pm_host = 0;
    if (paragraphs == 0) {
        return 1;
    }
    dos_regs(&regs, 0x4800);
    regs.bx = paragraphs;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return 0;
    }
    pm_host = regs.ax;

    return 1;
}

void pm_started(WORD bits)
{
    PmRegs regs;

    pm_bits = bits;
    pm_psp = pm_after.es;
    pm_regs(&regs, 0);
    regs.ebx = dos_cs();
    if (!pm_dpmi(0x000A, &regs)) {
        pm_code = (WORD) regs.eax;
    }
    pm_regs(&regs, 0);
    regs.ebx = 0x0040;
    if (!pm_dpmi(0x0002, &regs)) {
        pm_bios_data = (WORD) regs.eax;
        dos_bios = pm_bios_data;
    }
    if (pm_code != 0) {
        pm_code_word(PM_CODE(pm_ds), dos_ds());
        pm_code_word(PM_CODE(pm_bios), pm_bios_data);
        pm_code_word(PM_CODE(pm_wide), bits == 32);
    }
}

WORD pm_wanted(void)
{
    const char *bits = dos_option('B');

    return bits != 0 && bits[0] == '3' ? 32 : 16;
}

int pm_enter(void)
{
    WORD bits = pm_wanted();
    DosRegs found;

    /* The command tail is read while its segment still means something. */
    pm_raw();
    pm_real_cs = dos_cs();
    pm_real_ds = dos_ds();
    pm_real_psp = dos_entry[9];
    pm_code_word(PM_CODE(rm_ds), dos_ds());
    if (!pm_find(&found)) {
        dos_line("no_host");
        dos_hex("ax", found.ax, 4);
        dos_flush();
        return 0;
    }
    if (!pm_host_area(found.si)) {
        dos_line("no_memory");
        dos_hex("si", found.si, 4);
        dos_flush();
        return 0;
    }
    dos_line("client");
    dos_dec("bits", bits);
    dos_flush();
    pm_switch(bits == 32);
    if (pm_failed) {
        dos_line("no_switch");
        dos_hex("ax", (WORD) pm_after.eax, 4);
        dos_flush();
        return 0;
    }
    pm_started(bits);

    return 1;
}

void pm_exit(BYTE code)
{
    PmRegs regs;

    pm_regs(&regs, (WORD) (0x4C00U | code));
    pm_int(0x21, &regs);
}

int pm_raw(void)
{
    static int known;
    static int raw;

    if (!known) {
        const char *tail = dos_tail();
        int i;

        known = 1;
        raw = 1;
        for (i = 0; tail[i] != '\0'; i++) {
            if (tail[i] == '/' && (tail[i + 1] == 'T' || tail[i + 1] == 't') && tail[i + 2] != ':') {
                raw = 0;
            }
        }
    }

    return raw;
}

void pm_show(const char *tag, const PmRegs *regs)
{
    dos_line(tag);
    dos_dec("cf", (regs->flags & DOS_CARRY) != 0);
    dos_hex("eax", regs->eax, 8);
    dos_hex("ebx", regs->ebx, 8);
    dos_hex("ecx", regs->ecx, 8);
    dos_hex("edx", regs->edx, 8);
    dos_hex("esi", regs->esi, 8);
    dos_hex("edi", regs->edi, 8);
    dos_flush();
}

void pm_show_selector(const char *tag, const char *which, WORD selector, DWORD origin)
{
    DWORD rights;
    DWORD base;

    dos_line(tag);
    dos_text("of", which);
    if ((selector & 0xFFFCU) == 0) {
        dos_text("null", "1");
        dos_flush();
        return;
    }
    dos_dec("ldt", (selector >> 2) & 1);
    dos_dec("rpl", selector & 3);
    rights = pm_lar(selector);
    if (rights == PM_REFUSED) {
        dos_text("lar", "refused");
        dos_flush();
        return;
    }
    dos_hex("rights", PM_RIGHTS(rights), 4);
    dos_hex("limit", pm_lsl(selector), 8);
    base = pm_base(selector);
    if (base == PM_REFUSED) {
        dos_text("base", "refused");
    } else {
        dos_signed("base", base - origin);
    }
    dos_flush();
}

void pm_real_regs(PmReal *regs)
{
    BYTE *at = (BYTE *) regs;
    int i;

    for (i = 0; i < (int) sizeof(*regs); i++) {
        at[i] = 0;
    }
}

int pm_call_real(WORD function, BYTE vector, PmReal *regs, WORD *error)
{
    PmRegs call;
    int failed;

    pm_regs(&call, 0);
    call.ebx = vector;
    call.edi = (WORD) regs;
    failed = pm_dpmi(function, &call);
    *error = (WORD) call.eax;

    return failed;
}
