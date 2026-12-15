/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W3's Q103FLT, one fault a run, chosen by the command line's first
 * character, and what each leaves (ADR-293): 1 a write at DGROUP's limit
 * plus one, 2 a divide by zero, 3 an invalid opcode, 4 a write through a
 * null ES, 5 a bad selector loaded into ES, 6 HLT, 7 a read at the limit plus
 * one, 8 a write far past the limit; and W2's Q102CSW as 9, a write through
 * CS read back through CS and through an alias. The bytes past the limit are
 * read through a selector of a larger limit, as the probe read them.
 */
#include "kit.h"

const char w16_name[] = "W16FLT";

UINT WINAPI AllocSelector(UINT sel);
UINT WINAPI AllocCStoDSAlias(UINT sel);
UINT WINAPI SetSelectorLimit(UINT sel, DWORD limit);

/* limits.asm's: a selector's limit, FFFFh for none. */
WORD gmem_limit(WORD selector);
WORD flt_cs(void);
#pragma aux flt_cs = "mov ax, cs" value[ax];
WORD flt_divide(WORD dividend, WORD divisor);
#pragma aux flt_divide = "xor dx, dx" "div bx" parm[ax][bx] value[ax] modify[dx];
void flt_invalid(void);
#pragma aux flt_invalid = 0x0F 0x0B;
void flt_null_write(void);
#pragma aux flt_null_write = "push es" "xor ax, ax" "mov es, ax" "mov byte ptr es:[0], 55h" "pop es" \
    modify[ax];
void flt_bad_load(void);
#pragma aux flt_bad_load = "push es" "mov ax, 0FFF7h" "mov es, ax" "pop es" modify[ax];
void flt_halt(void);
#pragma aux flt_halt = "hlt";
void flt_cs_write(WORD value);
#pragma aux flt_cs_write = "mov word ptr cs:[0], ax" parm[ax];
WORD flt_cs_read(void);
#pragma aux flt_cs_read = "mov ax, word ptr cs:[0]" value[ax];

/* A case's bytes past the limit and the quotient, as the probe printed them. */
static void after_line(int which, WORD dsel, WORD lim, WORD big, BYTE readback, WORD quotient)
{
    w16_line("after");
    w16_dec("case", which);
    w16_hex("limit_now", gmem_limit(dsel), 4);
    w16_hex("limit_same", gmem_limit(dsel) == lim, 1);
    w16_hex("byte", big ? *(BYTE FAR *) MAKELP(big, lim + 1) : 0, 2);
    w16_hex("read", readback, 2);
    w16_hex("quotient", quotient, 4);
    w16_flush();
}

/* Q102CSW: a word written through CS, read back through CS and through a data alias. */
static void cs_case(void)
{
    WORD csel = flt_cs();
    WORD alias = AllocCStoDSAlias(csel);
    WORD before = *(WORD FAR *) MAKELP(alias, 0);

    flt_cs_write(0x1234);
    w16_line("cs");
    w16_dec("changed", before != 0x1234);
    w16_hex("cs0", flt_cs_read(), 4);
    w16_hex("alias0", *(WORD FAR *) MAKELP(alias, 0), 4);
    w16_flush();
    FreeSelector(alias);
}

int w16_main(void)
{
    const char FAR *tail = (const char FAR *) MAKELP(w16_init[6], w16_init[1]);
    WORD dsel = w16_ds();
    WORD lim = gmem_limit(dsel);
    WORD big = AllocSelector(dsel);
    WORD quotient = 0;
    BYTE readback = 0x99;
    int which;

    while (*tail == ' ') {
        tail++;
    }
    which = *tail - '0';
    if (big) {
        SetSelectorLimit(big, (DWORD) lim + 0x200);
    }
    w16_line("before");
    w16_dec("case", which);
    w16_hex("byte", big ? *(BYTE FAR *) MAKELP(big, lim + 1) : 0, 2);
    w16_flush();
    switch (which) {
    case 1:
        *(BYTE FAR *) MAKELP(dsel, lim + 1) = 0x55;
        break;
    case 2:
        quotient = flt_divide(5, 0);
        break;
    case 3:
        flt_invalid();
        break;
    case 4:
        flt_null_write();
        break;
    case 5:
        flt_bad_load();
        break;
    case 6:
        flt_halt();
        break;
    case 7:
        readback = *(BYTE FAR *) MAKELP(dsel, lim + 1);
        break;
    case 8:
        *(WORD FAR *) MAKELP(dsel, 0xFFF0) = 0x1234;
        break;
    case 9:
        cs_case();
        break;
    default:
        break;
    }
    after_line(which, dsel, lim, big, readback, quotient);
    if (big) {
        FreeSelector(big);
    }
    return 20 + which;
}
