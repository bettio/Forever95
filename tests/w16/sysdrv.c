/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* The module SYSTEM, which programs name and hardly call: there, with a clock and a word on drives. */
#include "kit.h"

const char w16_name[] = "W16SYSDR";

/* SYSTEM.DRV's, which no header names. */
DWORD FAR PASCAL InquireSystem(WORD code, WORD drive);
DWORD FAR PASCAL GetSystemMSecCount(void);

int w16_main(void)
{
    HMODULE module = GetModuleHandle("SYSTEM");
    char path[80];
    DWORD before, between;
    int length, name;

    length = GetModuleFileName(module, path, sizeof(path));
    for (name = length; name > 0 && path[name - 1] != '\\'; name--) {
    }
    w16_line("module");
    w16_dec("there", module != NULL);
    w16_text("file", path + name);
    w16_dec("proc", GetProcAddress(module, "InquireSystem") != NULL);
    w16_flush();
    w16_line("tick");
    w16_dec("us", InquireSystem(0, 0));
    w16_dec("nodrive", InquireSystem(1, 23));
    before = GetTickCount();
    between = GetSystemMSecCount();
    w16_dec("clock", between - before < 200 || before - between < 200);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
