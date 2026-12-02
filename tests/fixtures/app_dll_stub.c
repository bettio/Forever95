/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What our own ring-3 system DLLs do when they reach a stub (ADR-251): the
 * private call logs the stub's name, and the program goes on to end normally.
 * A name that tries to start a line of its own stays on the stub's line.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

static const char stub_name[] = "TEST!SomeStub";
static const char forged_name[] = "TEST!Forged\r\nCHECK: forged_line PASS";

static void report(const char *text)
{
    unsigned long id = 0xF024;
    unsigned long name = (unsigned long) text;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name) : : "edx", "memory");
}

void mainCRTStartup(void)
{
    report(stub_name);
    report(forged_name);

    ExitProcess(0);
}
