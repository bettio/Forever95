/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * RaiseException as the C runtime calls it for a floating point error: one
 * argument, a pointer to its own record. With no SEH dispatch the exception
 * is unhandled and ends the process with the raised code, so reaching the
 * ExitProcess below is the failure.
 */

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

/* STATUS_FLOAT_DIVIDE_BY_ZERO, which the runtime raises for an unmasked one. */
#define FLOAT_DIVIDE_BY_ZERO 0xC000008EUL

static unsigned long record[4];

void mainCRTStartup(void)
{
    unsigned long argument = (unsigned long) record;

    RaiseException(FLOAT_DIVIDE_BY_ZERO, 0, 1, &argument);

    ExitProcess(1);
}
