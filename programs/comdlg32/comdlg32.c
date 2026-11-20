/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * COMDLG32.DLL, our own, in ring 3 as Windows 95's is (ADR-209), at Windows
 * 95's base and with its ordinals. Each export enters the kernel's body for
 * it by its number, as the synthetic DLL's thunks did, until the box behind
 * it is built here: the calls answer exactly as before.
 */

/* The kernel's COMDLG32 bodies, numbered in its registry's order. */
#define COMDLG32_CALL(name, number, bytes)                                                         \
    __attribute__((naked, used)) void name(void)                                                   \
    {                                                                                              \
        __asm__ volatile("movl $" #number ", %eax\n\t"                                             \
                         "int $0x30\n\t"                                                           \
                         "ret $" #bytes);                                                          \
    }

COMDLG32_CALL(GetOpenFileNameA, 0x4000, 4)
COMDLG32_CALL(GetSaveFileNameA, 0x4001, 4)
COMDLG32_CALL(PageSetupDlgA, 0x4002, 4)
COMDLG32_CALL(FindTextA, 0x4003, 4)
COMDLG32_CALL(CommDlgExtendedError, 0x4004, 0)
COMDLG32_CALL(GetFileTitleA, 0x4005, 12)

/* The DLL's own handle, which its boxes' templates are found in. */
void *comdlg32_instance;

/* The handle kept; every other state the calls keep is the kernel's. */
int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    (void) reserved;

    if (reason == 1) {
        comdlg32_instance = instance;
    }

    return 1;
}
