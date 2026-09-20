/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "process.h"

/*
 * Removes its own 4 bytes of argument like every other Win32 entry point, but
 * never gets the chance: it does not return at all.
 */
void WINAPI k32_ExitProcess(UINT uExitCode)
{
    process_exit(uExitCode);
}
