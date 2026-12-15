/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * W16THUNK's 32-bit half (ADR-297): what the generic thunks call. Each call
 * writes its first two arguments into the buffer its third points to, and
 * answers a number only their order makes; the cdecl one adds 1.
 */

/*
 * volatile, so that the multiplier stays a load from .data: an absolute
 * address, and so a relocation site, which every library carries.
 */
static volatile unsigned long hundred = 100;

static unsigned long answer(unsigned long first, unsigned long second, unsigned char *buffer)
{
    buffer[0] = (unsigned char) first;
    buffer[1] = (unsigned char) second;
    return first * hundred + second;
}

unsigned long __stdcall ThunkStd(unsigned long first, unsigned long second, unsigned char *buffer)
{
    return answer(first, second, buffer);
}

unsigned long __cdecl ThunkC(unsigned long first, unsigned long second, unsigned char *buffer)
{
    return answer(first, second, buffer) + 1;
}
