/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Libraries that need libraries, loaded by LoadLibrary: in which order they
 * are started and ended, and how often each counts as used; two that need each
 * other; and one that needs one that is not there.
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

/* A library whose own import is not there: what it would have brought along is not kept. */
static void missing(void)
{
    HINSTANCE m = LoadLibrary("W16ORDM.DLL");
    char order[40];

    W16OrdTold(w16_name, order);
    w16_line("missing");
    w16_dec("answer", (int) m);
    w16_dec("m", usage("W16ORDM"));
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
    FARPROC call;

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
    a = LoadLibrary("W16ORDX.DLL");
    state("both");
    call = GetProcAddress(a, "W16ORDX");
    call();
    b = LoadLibrary("W16ORDY.DLL");
    state("called");
    FreeLibrary(a);
    state("one_left");
    FreeLibrary(b);
    state("both_gone");
    missing();
    w16_line("end");
    w16_dec("refusal", (int) f < 32);
    w16_flush();

    return 0;
}
