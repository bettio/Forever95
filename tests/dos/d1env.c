/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1ENV: an MZ program's start as DOS gives it. The registers, the PSP's
 * fields, the command tail, the environment and the path after it, the
 * versions 30h and 3306h answer with the carry set and clear going in, and
 * 51h and 62h. Segments and the environment's strings, which differ from one
 * DOS box to another, are shown as what they relate to: the PSP, the
 * program's path, the tail. With /H:1 it also shows the registers' 32-bit
 * halves, which Windows 95 left as the program before it had them.
 */
#include "kit.h"

const char dos_name[] = "D1ENV";

static WORD psp;

static void show_entry(void)
{
    static const char *highs[8] = {"eaxh", "ebxh", "ecxh", "edxh", "esih", "edih", "ebph", "esph"};
    int i;

    dos_line("entry");
    dos_hex("ax", dos_entry[0], 4);
    dos_hex("bx", dos_entry[1], 4);
    dos_hex("cx", dos_entry[2], 4);
    dos_dec("dx_is_psp", dos_entry[3] == psp);
    dos_hex("si", dos_entry[4], 4);
    dos_hex("di", dos_entry[5], 4);
    dos_hex("bp", dos_entry[6], 4);
    dos_hex("sp", dos_entry[7], 4);
    dos_hex("fl", dos_entry[12], 4);
    dos_flush();
    if (dos_option('H') != 0) {
        dos_line("entry_high");
        for (i = 0; i < 8; i++) {
            dos_hex(highs[i], dos_entry_high[i], 4);
        }
        dos_flush();
    }
    dos_line("entry_rel");
    dos_dec("ds_is_psp", dos_entry[8] == psp);
    dos_dec("es_is_psp", dos_entry[9] == psp);
    dos_hex("cs_minus_psp", (WORD) (dos_entry[11] - psp), 4);
    dos_flush();
}

static void show_psp(void)
{
    WORD env = dos_peekw(psp, 0x2C);

    dos_line("psp");
    dos_bytes("int20", psp, 0x00, 2);
    dos_hex("top", dos_peekw(psp, 0x02), 4);
    dos_bytes("call5", psp, 0x05, 5);
    dos_dec("parent_below", dos_peekw(psp, 0x16) < psp);
    dos_dec("handle0_open", dos_peek(psp, 0x18) != 0xFF);
    dos_bytes("handles1_4", psp, 0x19, 4);
    dos_dec("env_below", env < psp);
    dos_flush();
    dos_line("psp_more");
    dos_hex("handles", dos_peekw(psp, 0x32), 4);
    dos_dec("handles_at_18", dos_peekw(psp, 0x34) == 0x18 && dos_peekw(psp, 0x36) == psp);
    dos_bytes("previous", psp, 0x38, 4);
    dos_bytes("version", psp, 0x40, 2);
    dos_bytes("call21", psp, 0x50, 3);
    dos_flush();
    dos_line("psp_fcbs");
    dos_bytes("fcb1", psp, 0x5C, 12);
    dos_bytes("fcb2", psp, 0x6C, 12);
    dos_flush();
}

/* The tail's words after the kit's own /O:path, as the program was given them. */
static void show_tail(void)
{
    BYTE length = dos_peek(psp, 0x80);
    WORD at = 0x81;
    WORD end = (WORD) (0x81 + length);

    while (at < end && dos_peek(psp, at) == ' ') {
        at++;
    }
    if (at + 1 < end && dos_peek(psp, at) == '/' &&
        (dos_peek(psp, (WORD) (at + 1)) == 'O' || dos_peek(psp, (WORD) (at + 1)) == 'o')) {
        while (at < end && dos_peek(psp, at) != ' ') {
            at++;
        }
        while (at < end && dos_peek(psp, at) == ' ') {
            at++;
        }
    }
    dos_line("tail");
    dos_ftext("words", psp, at, (WORD) (end - at));
    dos_hex("end", dos_peek(psp, end), 2);
    dos_flush();
}

/* Whether the environment's CMDLINE= ends with the command tail, as the whole command line does. */
static int cmdline_has_tail(WORD env, WORD at)
{
    BYTE length = dos_peek(psp, 0x80);
    WORD end = at;

    while (dos_peek(env, end) != 0) {
        end++;
    }
    if (end - at < length) {
        return 0;
    }
    while (length > 0) {
        if (dos_peek(env, (WORD) (end - 1)) != dos_peek(psp, (WORD) (0x80 + length))) {
            return 0;
        }
        end--;
        length--;
    }

    return 1;
}

static void show_environment(void)
{
    WORD env = dos_peekw(psp, 0x2C);
    WORD arena = (WORD) (env - 1);
    WORD at = 0;
    WORD path;
    int strings = 0;
    int cmdline = -1;
    int upper = 1;
    WORD i;

    dos_line("env");
    dos_hex("arena_type", dos_peek(arena, 0), 2);
    dos_dec("arena_owner_is_psp", dos_peekw(arena, 1) == psp);
    dos_dec("right_below_psp", (WORD) (env + dos_peekw(arena, 3)) == (WORD) (psp - 1));
    dos_flush();
    while (dos_peek(env, at) != 0 && strings < 64) {
        static const char name[] = "CMDLINE=";

        for (i = 0; i < 8 && dos_peek(env, (WORD) (at + i)) == (BYTE) name[i]; i++) {
        }
        if (i == 8) {
            cmdline = cmdline_has_tail(env, (WORD) (at + 8));
        }
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
        strings++;
    }
    at++;
    path = (WORD) (at + 2);
    for (i = path; dos_peek(env, i) != 0; i++) {
        BYTE c = dos_peek(env, i);

        if (c >= 'a' && c <= 'z') {
            upper = 0;
        }
    }
    dos_line("envtail");
    dos_hex("count", dos_peekw(env, at), 4);
    dos_dec("path_upper", upper);
    dos_dec("cmdline_has_tail", cmdline);
    dos_flush();
}

static void version(const char *tag, WORD ax, WORD carry)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = 0x1234;
    regs.cx = 0x5678;
    regs.dx = 0x9ABC;
    regs.flags_in = carry;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_hex("cx", regs.cx, 4);
    dos_hex("dx", regs.dx, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;

    psp = dos_entry[9];
    show_entry();
    show_psp();
    show_tail();
    show_environment();
    version("30_cf0", 0x3000, 0);
    version("30_cf1", 0x3000, DOS_CARRY);
    version("3001_cf0", 0x3001, 0);
    version("3306_cf0", 0x3306, 0);
    version("3306_cf1", 0x3306, DOS_CARRY);
    dos_regs(&regs, 0x5100);
    dos_int(0x21, &regs);
    dos_line("51_psp");
    dos_dec("is_psp", regs.bx == psp);
    dos_flush();
    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    dos_line("62_psp");
    dos_dec("is_psp", regs.bx == psp);
    dos_flush();
    dos_line("shrink");
    dos_dec("ax_is_psp", dos_shrink[0] == psp);
    dos_dec("cf", dos_shrink[2]);
    dos_flush();
    dos_end(0);

    return 0;
}
