/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DLL whose DllMain refuses to attach, so the program importing it must
 * never start.
 */

static volatile unsigned long calls;

unsigned long __stdcall LibFNothing(void)
{
    return ++calls;
}

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return 0;
}
