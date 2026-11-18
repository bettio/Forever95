/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program linked for the Windows subsystem, as CALC and Notepad are, which
 * the programs disk holds (ADR-200). It imports DISKLIB.DLL, which the disk
 * holds beside it, so that its start reads that DLL too, and ends with the
 * DLL's value and 2, 0x64.
 */

__declspec(dllimport) unsigned long __stdcall DiskLibValue(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    ExitProcess(DiskLibValue() + 2);
}
