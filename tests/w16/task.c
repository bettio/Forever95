/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A task's start as the program sees it (W1: Q101TASK): the registers at its
 * entry and InitTask's answers, its instance data, its PSP, command tail and
 * environment, and KERNEL's handles for its module and task. Selectors and
 * offsets that depend on the program's own size are shown by what they equal.
 */
#include "kit.h"

const char w16_name[] = "W16TASK";

UINT WINAPI GetCurrentPDB(void);

static WORD word_at(WORD selector, WORD offset)
{
    return *(WORD FAR *) MAKELP(selector, offset);
}

static BYTE byte_at(WORD selector, WORD offset)
{
    return *(BYTE FAR *) MAKELP(selector, offset);
}

/* @p count bytes at @p selector : @p offset, as hex digits. */
static void bytes(const char *key, WORD selector, WORD offset, int count)
{
    char text[64];
    int at;

    for (at = 0; at < count && at < 31; at++) {
        BYTE value = byte_at(selector, offset + at);

        text[2 * at] = "0123456789ABCDEF"[value >> 4];
        text[2 * at + 1] = "0123456789ABCDEF"[value & 15];
    }
    text[2 * at] = '\0';
    w16_text(key, text);
}

int w16_main(void)
{
    WORD ds = w16_ds();
    WORD psp = w16_init[0];
    WORD sp = w16_entry[7];
    WORD bottom = word_at(ds, 0x0E);
    LPSTR env;
    char text[80];
    int n;

    /* Lines stay short: the boot's output sink starts a new line past 128 characters. */
    w16_line("entry");
    w16_hex("ax", w16_entry[0], 4);
    w16_hex("bx", w16_entry[1], 4);
    w16_hex("cx", w16_entry[2], 4);
    w16_hex("dx", w16_entry[3], 4);
    w16_hex("si", w16_entry[4], 4);
    w16_hex("bp", w16_entry[6], 4);
    w16_hex("fl", w16_entry[12], 4);
    w16_flush();
    w16_line("entry_selectors");
    w16_dec("di_is_ds_minus_1", w16_entry[5] == ds - 1);
    w16_dec("sp_is_bottom_plus_2", sp == bottom + 2);
    w16_dec("ds_is_dgroup", w16_entry[8] == ds);
    w16_dec("ss_is_ds", w16_entry[10] == ds);
    w16_dec("es_is_psp", w16_entry[9] == psp);
    w16_flush();

    w16_line("inittask");
    w16_hex("bx", w16_init[1], 4);
    w16_hex("dx", w16_init[3], 4);
    w16_hex("si", w16_init[4], 4);
    w16_hex("waitevent", w16_wait, 4);
    w16_hex("initapp", w16_app, 4);
    w16_flush();
    w16_line("inittask_selectors");
    w16_dec("cx_is_stack_top", w16_init[2] == word_at(ds, 0x0A));
    w16_dec("di_is_hinstance", w16_init[5] == ds - 1);
    w16_dec("es_is_ax", w16_init[6] == psp);
    w16_dec("ds_is_dgroup", w16_init[7] == ds);
    w16_flush();

    /* W1: the local heap 10h past the first 32-byte boundary past SP, the stack's top 96h above its end. */
    w16_line("inst");
    w16_hex("w0", word_at(ds, 0), 4);
    w16_hex("w2", word_at(ds, 2), 4);
    w16_hex("w4", word_at(ds, 4), 4);
    w16_dec("local_heap", word_at(ds, 6) == ((sp + 32) & ~31) + 0x10);
    w16_hex("atoms", word_at(ds, 8), 4);
    w16_dec("stack_top", word_at(ds, 0x0A) == bottom - w16_entry[1] + 0x96);
    w16_dec("stack_min_is_bottom", word_at(ds, 0x0C) == bottom);
    w16_flush();

    w16_line("psp");
    bytes("00", psp, 0x00, 2);
    bytes("05", psp, 0x05, 5);
    bytes("18", psp, 0x18, 20);
    w16_hex("32", word_at(psp, 0x32), 4);
    bytes("40", psp, 0x40, 2);
    bytes("50", psp, 0x50, 3);
    w16_flush();

    for (n = 0; n < (int) sizeof(text) - 1 && byte_at(psp, 0x81 + n) != 0; n++) {
        text[n] = byte_at(psp, 0x81 + n);
    }
    text[n] = '\0';
    w16_line("cmdline");
    w16_hex("count", byte_at(psp, 0x80), 2);
    w16_text("text", text);
    w16_flush();

    env = GetDOSEnvironment();
    w16_line("env");
    w16_hex("offset", OFFSETOF(env), 4);
    w16_dec("selector_is_psp2c", SELECTOROF(env) == word_at(psp, 0x2C));
    w16_flush();
    for (n = 0; n < 60 && *env != '\0'; n++) {
        w16_line("envs");
        w16_text("text", env);
        w16_flush();
        env += lstrlen(env) + 1;
    }
    env++;
    w16_line("envtail");
    w16_hex("count", *(WORD FAR *) env, 4);
    w16_text("path", env + 2);
    w16_flush();

    n = GetModuleFileName((HINSTANCE) (ds - 1), text, sizeof(text));
    w16_line("module");
    w16_dec("len", n);
    w16_text("file", text);
    w16_flush();
    w16_line("module_handle");
    w16_dec("not_hinstance", (WORD) GetModuleHandle("W16TASK") != ds - 1);
    w16_dec("by_case", GetModuleHandle("w16task") == GetModuleHandle("W16TASK"));
    w16_dec("of_none", (WORD) GetModuleHandle("NONESUCH"));
    w16_dec("usage", GetModuleUsage((HINSTANCE) (ds - 1)));
    w16_flush();

    w16_line("task");
    w16_dec("htask_set", GetCurrentTask() != 0);
    w16_dec("pdb_is_psp", GetCurrentPDB() == psp);
    w16_flush();
    return 19;
}
