/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Metafiles are not built, so their calls are traps (ADR-026): a program
 * reaching one ends there, and any APP_EXIT: means it came back as if it had
 * worked. It imports nothing else, not even ExitProcess.
 */

__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);

void mainCRTStartup(void)
{
    CreateMetaFileA(0);
}
