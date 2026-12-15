/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CHILD: what a program EXEC starts finds, as D2CHILD measured it on
 * Windows 95: its registers at entry, its PSP, its file control blocks and
 * tail, its environment's block and its own, the handles it inherited. Its
 * tail is /P:pppp, its parent's PSP as the parent saw it, and a letter: A
 * ends with 37h through 4Ch, C stays resident through 31h with 44h,
 * anything else ends with 0. Where a value depends on where things lie in
 * memory, the lines say how it relates to another.
 */
#include "kit.h"

const char dos_name[] = "CHILD";

static WORD hex_of(const char *text)
{
    WORD value = 0;
    int i;

    for (i = 0; i < 4 && text != 0 && text[i] != '\0'; i++) {
        char c = text[i];

        value = (WORD) (value << 4);
        value = (WORD) (value | (WORD) (c >= 'A' ? c - 'A' + 10 : c - '0'));
    }

    return value;
}

static void show_block(const char *tag, WORD segment, WORD psp, WORD bytes)
{
    WORD header = (WORD) (segment - 1);
    WORD paragraphs = dos_peekw(header, 3);

    dos_line(tag);
    dos_hex("type", dos_peek(header, 0), 2);
    dos_dec("owner_is_psp", dos_peekw(header, 1) == psp);
    if (bytes != 0) {
        dos_dec("fits",
                (DWORD) paragraphs * 16U >= bytes && (DWORD) (paragraphs - 1U) * 16U < bytes);
    } else {
        dos_hex("paras", paragraphs, 4);
        dos_bytes("name", header, 8, 8);
    }
    dos_flush();
}

int dos_main(void)
{
    static const char *handles[10] = {"h0", "h1", "h2", "h3", "h4", "h5", "h6", "h7", "h8", "h9"};
    /* Kept now: the kit's options share one buffer. */
    WORD parent = hex_of(dos_option('P'));
    char mode = dos_argument()[0];
    DosRegs regs;
    WORD psp;
    WORD env;
    WORD at = 0;
    int count = 0;
    int i;

    /* DOS's own answer, which the registers at entry are held to. */
    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    psp = regs.bx;
    env = dos_peekw(psp, 0x2C);

    dos_line("entry");
    dos_hex("ax", dos_entry[0], 4);
    dos_hex("bx", dos_entry[1], 4);
    dos_hex("cx", dos_entry[2], 4);
    dos_dec("dx_is_psp", dos_entry[3] == psp);
    dos_hex("si", dos_entry[4], 4);
    dos_dec("di_is_sp", dos_entry[5] == dos_entry[7]);
    dos_hex("bp", dos_entry[6], 4);
    dos_dec("ds_is_psp", dos_entry[8] == psp);
    dos_dec("es_is_psp", dos_entry[9] == psp);
    dos_hex("fl", dos_entry[12], 4);
    dos_flush();

    dos_line("psp");
    dos_hex("mem_top", dos_peekw(psp, 0x02), 4);
    dos_dec("parent_is_caller", dos_peekw(psp, 0x16) == parent);
    dos_dec("env_below", env < psp);
    dos_hex("jft_size", dos_peekw(psp, 0x32), 4);
    dos_hex("jft_off", dos_peekw(psp, 0x34), 4);
    dos_dec("jft_seg_is_psp", dos_peekw(psp, 0x36) == psp);
    dos_flush();

    /* The caller's: its INT 21h's return, and the kit's recorders of ^C and critical errors. */
    dos_line("vectors");
    dos_dec("i22_in_caller", dos_peekw(psp, 0x0C) == parent + 0x10U);
    dos_dec("i23_in_caller", dos_peekw(psp, 0x10) == parent + 0x10U);
    dos_dec("i24_in_caller", dos_peekw(psp, 0x14) == parent + 0x10U);
    dos_flush();

    dos_line("jft");
    dos_bytes("bytes", psp, 0x18, 20);
    dos_flush();
    dos_line("fcb1");
    dos_bytes("bytes", psp, 0x5C, 16);
    dos_flush();
    dos_line("fcb2");
    dos_bytes("bytes", psp, 0x6C, 16);
    dos_flush();
    dos_line("tail");
    dos_dec("len", dos_peek(psp, 0x80));
    dos_ftext("text", psp, 0x81, dos_peek(psp, 0x80));
    dos_hex("end", dos_peek(psp, (WORD) (0x81 + dos_peek(psp, 0x80))), 2);
    dos_flush();

    while (dos_peek(env, at) != 0 && count < 40) {
        if (count < 8) {
            dos_line("env");
            dos_dec("i", count);
            dos_ftext("s", env, at, 90);
            dos_flush();
        }
        count++;
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    at = (WORD) (at == 0 ? 2 : at + 1);
    dos_line("env_end");
    dos_dec("strings", count);
    dos_hex("word", dos_peekw(env, at), 4);
    dos_flush();
    dos_line("env_path");
    dos_ftext("path", env, (WORD) (at + 2), 80);
    dos_flush();
    {
        WORD bytes = (WORD) (at + 2);

        while (dos_peek(env, bytes) != 0) {
            bytes++;
        }
        show_block("own_block", psp, psp, 0);
        show_block("env_block", env, psp, (WORD) (bytes + 1));
    }

    dos_line("handles");
    for (i = 0; i < 10; i++) {
        dos_regs(&regs, 0x4400);
        regs.bx = (WORD) i;
        dos_int(0x21, &regs);
        dos_hex(handles[i], (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : regs.dx, 4);
    }
    dos_flush();
    dos_end(0);

    if (mode == 'C') {
        dos_regs(&regs, 0x3144);
        regs.dx = 0x0010;
        dos_int(0x21, &regs);
    }

    return mode == 'A' ? 0x37 : 0;
}
