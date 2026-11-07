/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * KERNEL32 imported by the numbers Windows 95's own KERNEL32 gives its
 * functions, as COMCTL32 imports its #36 (ADR-164): AddAtomA as 50, the one
 * of Windows 95's first hundred ordinals with a name, GetVersion as 429 and
 * lstrlenA as 781, the last of ours. Each binds to the function its name
 * finds, and runs. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

/* By ordinal: kernel32_ordinals.def numbers these and gives them no name. */
__declspec(dllimport) unsigned short __stdcall AddAtomA(const char *lpString);
__declspec(dllimport) unsigned long __stdcall GetVersion(void);
__declspec(dllimport) int __stdcall lstrlenA(const char *lpString);

/* By name. */
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

typedef unsigned long(__stdcall *GetVersionProc)(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *kernel32 = GetModuleHandleA("KERNEL32");
    void *add_atom = GetProcAddress(kernel32, "AddAtomA");
    void *get_version = GetProcAddress(kernel32, "GetVersion");
    void *length_of = GetProcAddress(kernel32, "lstrlenA");
    unsigned long version = 0;
    unsigned short first = 0;
    unsigned short again = 0;
    int length = 0;

    /* The address each ordinal import was bound to is the one its name finds. */
    if (add_atom != 0 && get_version != 0 && length_of != 0 && (void *) AddAtomA == add_atom &&
        (void *) GetVersion == get_version && (void *) lstrlenA == length_of) {
        checks |= APP_K32ORD_BOUND;
    }

    CALL(length = lstrlenA("ordinal"));
    CALL(version = GetVersion());
    CALL(first = AddAtomA("Ordinal"));
    CALL(again = AddAtomA("ORDINAL"));
    if (length == 7 && get_version != 0 && version == ((GetVersionProc) get_version)() &&
        first >= 0xC000 && again == first) {
        checks |= APP_K32ORD_CALLED;
    }

    if (stack_balanced) {
        checks |= APP_K32ORD_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
