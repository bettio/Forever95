/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FreeModule: a library loaded twice and let go by its instance and by its
 * module, what is no module, the system's modules and the program's own.
 */
#include "kit.h"

const char w16_name[] = "W16FREEM";

static void used(const char *key, HINSTANCE module)
{
    w16_dec(key, GetModuleUsage(module));
}

int w16_main(void)
{
    HINSTANCE first = LoadLibrary("W16CLSD.DLL");
    HINSTANCE module = GetModuleHandle("W16CLSD");
    HINSTANCE user = GetModuleHandle("USER");
    HINSTANCE own = GetModuleHandle(w16_name);

    LoadLibrary("W16CLSD.DLL");
    LoadLibrary("W16CLSD.DLL");
    w16_line("library");
    used("usage", module);
    w16_dec("free", FreeModule(first) != 0);
    used("usage", module);
    w16_dec("free", FreeModule(module) != 0);
    used("usage", module);
    w16_dec("free", FreeModule(module));
    w16_dec("gone", GetModuleHandle("W16CLSD") == NULL);
    w16_flush();
    w16_line("wrong");
    w16_dec("null", FreeModule(NULL));
    w16_dec("wild", FreeModule((HINSTANCE) 0x1234));
    w16_flush();
    w16_line("system");
    w16_dec("free", FreeModule(user));
    w16_dec("there", GetModuleHandle("USER") == user);
    LoadLibrary("USER.EXE");
    w16_flush();
    LoadLibrary("W16CLSD.DLL");
    w16_line("last");
    used("usage", GetModuleHandle("W16CLSD"));
    w16_dec("own", GetModuleUsage(own));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
