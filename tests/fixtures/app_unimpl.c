/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * A program whose only import resolves but must never run, so that resolving
 * a name and implementing it stay visibly separate. RtlUnwind is that name for
 * good: pretending an unwind succeeded would corrupt the caller's control flow,
 * so it traps rather than acquiring a body. It imports nothing else, not even
 * ExitProcess: a program that cannot terminate itself cannot produce an exit
 * code, so any APP_EXIT: at all means the call it makes was not trapped.
 */

__declspec(dllimport) void __stdcall RtlUnwind(void *TargetFrame, void *TargetIp,
                                               void *ExceptionRecord, void *ReturnValue);

void mainCRTStartup(void)
{
    RtlUnwind(0, 0, 0, 0);
}
