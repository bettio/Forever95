/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The DLL at the end of the M18 chain: it imports nothing but KERNEL32, so it
 * is loaded as a dependency and never has one of its own. It has no DllMain.
 */

__declspec(dllimport) unsigned long __stdcall GetVersion(void);

/*
 * volatile, so the multiplier stays a load from .data: an absolute address,
 * and therefore a relocation site, which gives the DLL something to move.
 */
static volatile unsigned long multiplier = 2;

unsigned long __stdcall LibBTwice(unsigned long value)
{
    return value * multiplier;
}

/* A DLL's own KERNEL32 imports go through the same resolver as a program's. */
unsigned long __stdcall LibBVersion(void)
{
    return GetVersion();
}
