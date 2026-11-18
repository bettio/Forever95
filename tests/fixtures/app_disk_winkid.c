/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program linked for the Windows subsystem, as CALC and Notepad are, which
 * the programs disk holds (ADR-200): it ends with 0x64 at once.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    ExitProcess(0x64);
}
