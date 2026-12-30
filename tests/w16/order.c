/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Libraries that need libraries, loaded by LoadLibrary: in which order they
 * are started and ended, and how often each counts as used.
 */
#include "kit.h"

const char w16_name[] = "W16ORDER";

void FAR PASCAL W16OrdTold(LPCSTR program, LPSTR out);

static int usage(LPCSTR module)
{
    HMODULE handle = GetModuleHandle(module);

    return handle != NULL ? GetModuleUsage(handle) : 0;
}

static void state(const char *tag)
{
    char order[40];

    W16OrdTold(w16_name, order);
    w16_line(tag);
    w16_text("order", order);
    w16_dec("a", usage("W16ORDA"));
    w16_dec("b", usage("W16ORDB"));
    w16_dec("c", usage("W16ORDC"));
    w16_dec("r", usage("W16ORDR"));
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE a;
    HINSTANCE b;
    HINSTANCE c;
    HINSTANCE f;

    state("begun");
    a = LoadLibrary("W16ORDA.DLL");
    state("a");
    LoadLibrary("W16ORDA.DLL");
    state("a_again");
    b = LoadLibrary("W16ORDB.DLL");
    state("b");
    FreeLibrary(a);
    state("a_freed");
    FreeLibrary(a);
    state("a_gone");
    FreeLibrary(b);
    state("b_gone");
    c = LoadLibrary("W16ORDC.DLL");
    a = LoadLibrary("W16ORDA.DLL");
    state("c_and_a");
    FreeLibrary(a);
    state("a_gone");
    f = LoadLibrary("W16ORDF.DLL");
    state("refused");
    FreeLibrary(c);
    state("c_gone");
    f = LoadLibrary("W16ORDF.DLL");
    state("refused");
    a = LoadLibrary("W16ORDD.DLL");
    state("d");
    FreeLibrary(a);
    state("d_gone");
    c = LoadLibrary("W16ORDC.DLL");
    a = LoadLibrary("W16ORDA.DLL");
    FreeLibrary(c);
    state("c_and_a");
    FreeLibrary(a);
    state("all_gone");
    w16_line("end");
    w16_dec("refusal", (int) f < 32);
    w16_flush();

    return 0;
}
