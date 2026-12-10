/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit program with libraries of its own beside it, both built from
 * library.c: W16DLL, one of whose entries it imports, so it is loaded with
 * the program, and W16LIB, loaded by LoadLibrary, its entries found by
 * GetProcAddress, and freed, its WEP leaving its code in a profile.
 */
#include "kit.h"

const char w16_name[] = "W16USE";

DWORD FAR PASCAL W16Add(WORD a, WORD b);

typedef WORD(FAR PASCAL *InstanceCall)(void);
typedef DWORD(FAR PASCAL *AddCall)(WORD a, WORD b);

int w16_main(void)
{
    static char text[16];
    HINSTANCE h;
    HMODULE module;
    DWORD sum;
    AddCall add;
    InstanceCall instance;

    sum = W16Add(2, 3);
    w16_line("imported");
    w16_dec("sum", LOWORD(sum));
    w16_dec("calls", HIWORD(sum));
    w16_flush();
    module = GetModuleHandle("W16DLL");
    w16_line("module");
    w16_dec("found", module != 0);
    w16_dec("usage", GetModuleUsage(module));
    w16_flush();

    h = LoadLibrary("W16LIB.DLL");
    add = (AddCall) GetProcAddress(h, "W16Add");
    instance = (InstanceCall) GetProcAddress(h, "W16Instance");
    w16_line("loaded");
    w16_dec("h_ok", h >= 32);
    w16_dec("usage", GetModuleUsage(h));
    w16_dec("add_found", add != NULL);
    w16_dec("missing", GetProcAddress(h, "NoSuchEntry") == NULL);
    w16_flush();
    sum = add(40, 2);
    w16_line("called");
    w16_dec("sum", LOWORD(sum));
    w16_dec("calls", HIWORD(sum));
    w16_dec("instance_is_h", instance() == (WORD) h);
    w16_flush();
    FreeLibrary(h);
    GetPrivateProfileString("wep", "type", "none", text, sizeof(text), "C:\\W16\\OUT\\WEP.INI");
    w16_line("freed");
    w16_dec("gone", GetModuleHandle("W16LIB") == 0);
    w16_text("wep", text);
    w16_flush();
    return 26;
}
