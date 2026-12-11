/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1ENTC.COM: a .COM's start as DOS gives it. The registers, the word at
 * SS:SP (the way back to INT 20h), the PSP's arena header with the program's
 * file name in it, and what 4Ah answered when the startup gave the rest of
 * memory back. Segments are shown against the PSP. With /H:1 it also shows
 * the registers' 32-bit halves, which Windows 95 left as the program before
 * it had them.
 */
#include "kit.h"

const char dos_name[] = "D1ENTC";

static void show_entry(void)
{
    static const char *names[8] = {"ax", "bx", "cx", "dx", "si", "di", "bp", "sp"};
    static const char *highs[8] = {"eaxh", "ebxh", "ecxh", "edxh", "esih", "edih", "ebph", "esph"};
    WORD psp = dos_entry[9];
    int i;

    dos_line("entry");
    for (i = 0; i < 8; i++) {
        if (i == 3) {
            dos_dec("dx_is_psp", dos_entry[3] == psp);
        } else {
            dos_hex(names[i], dos_entry[i], 4);
        }
    }
    dos_hex("fl", dos_entry[12], 4);
    dos_hex("top", dos_entry_top, 4);
    dos_flush();
    if (dos_option('H') != 0) {
        dos_line("entry_high");
        for (i = 0; i < 8; i++) {
            dos_hex(highs[i], dos_entry_high[i], 4);
        }
        dos_flush();
    }
    dos_line("entry_rel");
    dos_dec("cs_is_psp", dos_entry[11] == psp);
    dos_dec("ds_is_psp", dos_entry[8] == psp);
    dos_dec("es_is_psp", dos_entry[9] == psp);
    dos_dec("ss_is_psp", dos_entry[10] == psp);
    dos_flush();
}

/* Whether the arena's name is the program's file name, read from the path after the environment. */
static int name_is_file(WORD arena, WORD env)
{
    WORD at = 0;
    WORD file;
    WORD i;

    while (dos_peek(env, at) != 0) {
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    /* Past the empty string's NUL and the count. */
    at = (WORD) (at + 3);
    file = at;
    for (i = at; dos_peek(env, i) != 0; i++) {
        BYTE c = dos_peek(env, i);

        if (c == '\\' || c == ':') {
            file = (WORD) (i + 1);
        }
    }
    for (i = 0; i < 8; i++) {
        BYTE c = dos_peek(env, (WORD) (file + i));
        BYTE n = dos_peek(arena, (WORD) (8 + i));

        if (c == '.' || c == 0) {
            return n == 0;
        }
        if (c >= 'a' && c <= 'z') {
            c = (BYTE) (c - 'a' + 'A');
        }
        if (c != n) {
            return 0;
        }
    }

    return 1;
}

int dos_main(void)
{
    WORD psp = dos_entry[9];
    WORD arena = (WORD) (psp - 1);
    WORD env = dos_peekw(psp, 0x2C);

    show_entry();
    dos_line("arena");
    dos_hex("type", dos_peek(arena, 0), 2);
    dos_dec("owner_is_psp", dos_peekw(arena, 1) == psp);
    dos_dec("name_is_file", name_is_file(arena, env));
    dos_flush();
    dos_line("psp");
    dos_hex("top", dos_peekw(psp, 2), 4);
    dos_dec("parent_below", dos_peekw(psp, 0x16) < psp);
    dos_dec("env_below", env < psp);
    dos_flush();
    dos_line("shrink");
    dos_dec("ax_is_psp", dos_shrink[0] == psp);
    dos_dec("cf", dos_shrink[2]);
    dos_flush();
    dos_end(0);

    return 0;
}
