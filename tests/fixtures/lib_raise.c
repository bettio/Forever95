/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DLL whose DllMain raises as it is attached: the exception reaches the
 * frames of whoever called LoadLibraryA, from inside the call the kernel
 * made into the program.
 */

__declspec(dllimport) void __stdcall RaiseException(unsigned long dwExceptionCode,
                                                    unsigned long dwExceptionFlags,
                                                    unsigned long nNumberOfArguments,
                                                    const unsigned long *lpArguments);

#define DLL_PROCESS_ATTACH 1
#define CODE_ATTACH_RAISED 0xE0005ED4UL

unsigned long __stdcall RaiseLibMarker(void)
{
    return CODE_ATTACH_RAISED;
}

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    (void) instance;
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        RaiseException(CODE_ATTACH_RAISED, 0, 0, 0);
    }

    return 1;
}
