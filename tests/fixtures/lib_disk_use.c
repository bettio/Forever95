/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DLL in a directory of its own that imports DISKLIB.DLL, so that loading it
 * by its path has to find and read DISKLIB.DLL too (ADR-200).
 */

__declspec(dllimport) unsigned long __stdcall DiskLibValue(void);

unsigned long __stdcall DiskUseValue(void)
{
    return DiskLibValue() + 1;
}
