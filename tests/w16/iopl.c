/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a 16-bit Windows program's own instructions meet (W1: Q101IOPL,
 * Q101VERS, Q101FLT3): the interrupt flag, ports, HLT and INT 3, INT 2Fh's
 * multiplex functions and a raw INT 21h, and handlers of its own set with
 * INT 21h's 25h, one chaining to the vector it replaced.
 */
#include "kit.h"

const char w16_name[] = "W16IOPL";

void iopl_flags(WORD near *out);
WORD iopl_in61(void);
WORD iopl_in21(void);
void iopl_out80(void);
void iopl_hlt(void);
void iopl_int3(void);
void iopl_hook(int which);
DWORD iopl_vector(int vector);
void iopl_int60(void);
WORD iopl_count60(void);
WORD iopl_count21(void);

/* A call from a fresh register block, its answers printed but ES, which is DS going in. */
static void call(const char *tag, WORD ax, int how)
{
    W16Regs r;
    unsigned at;

    for (at = 0; at < sizeof(r) / sizeof(WORD); at++) {
        ((WORD *) &r)[at] = 0;
    }
    r.ax = ax;
    r.ds = w16_ds();
    r.es = w16_ds();
    w16_dos(&r, how);
    w16_line(tag);
    w16_hex("ax", r.ax, 4);
    w16_hex("bx", r.bx, 4);
    w16_hex("cx", r.cx, 4);
    if (ax != 0x4A33) {
        w16_hex("dx", r.dx, 4);
        w16_hex("si", r.si, 4);
    }
    w16_hex("di", r.di, 4);
    w16_dec("es_is_ds", r.es == w16_ds());
    w16_dec("cf", r.flags & 1);
    w16_flush();
}

int w16_main(void)
{
    WORD flags[3];
    DWORD before;
    DWORD after;

    iopl_flags(flags);
    w16_line("flags");
    w16_dec("if_start", (flags[0] >> 9) & 1);
    w16_dec("if_after_sti", (flags[1] >> 9) & 1);
    w16_dec("if_after_popf_if0", (flags[2] >> 9) & 1);
    w16_flush();

    w16_line("in");
    w16_hex("port61", iopl_in61(), 2);
    w16_hex("port21", iopl_in21(), 2);
    w16_flush();
    iopl_out80();
    w16_line("out80");
    w16_dec("done", 1);
    w16_flush();
    iopl_hlt();
    w16_line("hlt");
    w16_dec("done", 1);
    w16_flush();
    iopl_int3();
    w16_line("int3");
    w16_dec("done", 1);
    w16_flush();

    call("int21_30", 0x3000, W16_INT21);
    call("int2f_1600", 0x1600, W16_INT2F);
    call("int2f_160a", 0x160A, W16_INT2F);
    call("int2f_1683", 0x1683, W16_INT2F);
    call("int2f_1687", 0x1687, W16_INT2F);
    call("int2f_4300", 0x4300, W16_INT2F);
    call("int2f_4a33", 0x4A33, W16_INT2F);

    iopl_hook(0);
    iopl_int60();
    iopl_int60();
    w16_line("vector60");
    w16_dec("calls", iopl_count60());
    w16_flush();

    /* The 35h and 25h that read and put back INT 21h pass through the handler too, while it is set. */
    before = iopl_vector(0x21);
    iopl_hook(1);
    after = iopl_vector(0x21);
    call("int21_30_hooked", 0x3000, W16_INT21);
    iopl_hook(2);
    w16_line("vector21");
    w16_dec("hooked", after != before);
    w16_dec("calls", iopl_count21());
    w16_dec("restored", iopl_vector(0x21) == before);
    w16_flush();
    return 17;
}
