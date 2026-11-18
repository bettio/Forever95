/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The child that imports DISKLIB.DLL, which the programs disk holds beside it
 * alone: found in the child's own directory, not its parent's (Q73LOAD).
 */

__declspec(dllimport) unsigned long __stdcall DiskLibValue(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    ExitProcess((unsigned int) DiskLibValue());
}
