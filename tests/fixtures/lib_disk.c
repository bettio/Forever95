/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* The DLL DKID.EXE imports, which the programs disk holds beside it alone (ADR-200). */

/* Read from the DLL's own data, so that its image has an address to relocate. */
static volatile unsigned long value = 0x62;

unsigned long __stdcall DiskLibValue(void)
{
    return value;
}
