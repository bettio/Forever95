/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows DLL code, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * its exports.
 *
 * The TG15 DLL. Two processes load it at its preferred base, the same address
 * in both, and each counts its own calls in the DLL's data. A process that saw
 * the other's count would be sharing the other's instance.
 */

static unsigned long calls;

unsigned long __stdcall InstanceBump(void)
{
    calls++;

    return calls;
}
