/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Asks the kernel, through the test-only private call, to make a GUI query
 * block. The gateway must stop the kernel inside that call, so the ExitProcess
 * after it is never reached (ADR-072).
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define GUI_CLASS_PROBE 0xF00BUL

void mainCRTStartup(void)
{
    unsigned long id = GUI_CLASS_PROBE;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");

    ExitProcess(0);
}
