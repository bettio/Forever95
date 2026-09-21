/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The DLL in the middle of the M18 chain. It imports from LIBB.DLL, which the
 * program imports from as well, so LIBB has to be loaded once and shared. It
 * exports code by name, code by ordinal only, and data. It has no DllMain.
 */

unsigned long __stdcall LibBTwice(unsigned long value);

volatile unsigned long LibAValue = 0x0A11A7A5UL;

unsigned long __stdcall LibAAdd(unsigned long a, unsigned long b)
{
    return LibBTwice(a) + b;
}

/* Exported by ordinal alone, so the program can only reach it that way. */
unsigned long __stdcall LibASecret(void)
{
    return 0x005EC2E7UL;
}

/* What the DLL itself sees at the address the program was given. */
unsigned long __stdcall LibAPeek(void)
{
    return LibAValue;
}
