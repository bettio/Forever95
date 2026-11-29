/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * COMDLG32.DLL, our own, in ring 3 as Windows 95's is (ADR-209), at Windows
 * 95's base and with its ordinals. The old-style Open box is built here; the
 * Find box and GetFileTitleA are still the kernel's, entered by their numbers
 * as the synthetic DLL's thunks did.
 */

#include "comdlg32.h"

HINSTANCE comdlg32_instance;
DWORD comdlg32_error;

/* A body still in the kernel (namespace 4), entered by its registry number. */
#define COMDLG32_KERNEL_CALL(name, number, bytes)                                                  \
    __asm__(".text\n"                                                                              \
            ".globl _" #name "@" #bytes "\n"                                                       \
            "_" #name "@" #bytes ":\n\t"                                                           \
            "movl $" #number ", %eax\n\t"                                                          \
            "int $0x30\n\t"                                                                        \
            "ret $" #bytes "\n");

HWND WINAPI kernel_find_text(void *lpfr);
LONG WINAPI GetFileTitleA(const char *lpszFile, char *lpszTitle, DWORD cbBuf);

COMDLG32_KERNEL_CALL(kernel_find_text, 0x4003, 4)
COMDLG32_KERNEL_CALL(GetFileTitleA, 0x4005, 12)

/*
 * The old-style box for what asks for it; the Explorer-style box is not built
 * yet, so every other call answers FALSE with no error, as the synthetic DLL's
 * did.
 */
BOOL WINAPI GetOpenFileNameA(OPENFILENAMEA *lpofn)
{
    if (open_box_wanted(lpofn)) {
        return open_box_run(lpofn);
    }
    comdlg32_error = 0;

    return FALSE;
}

BOOL WINAPI GetSaveFileNameA(OPENFILENAMEA *lpofn)
{
    (void) lpofn;
    comdlg32_error = 0;

    return FALSE;
}

/* Notepad reads FALSE with no error as a cancelled Page Setup. */
BOOL WINAPI PageSetupDlgA(void *lppsd)
{
    (void) lppsd;
    comdlg32_error = 0;

    return FALSE;
}

HWND WINAPI FindTextA(void *lpfr)
{
    comdlg32_error = 0;

    return kernel_find_text(lpfr);
}

DWORD WINAPI CommDlgExtendedError(void)
{
    return comdlg32_error;
}

/*
 * The Unicode forms are Windows 95's stubs: each answers 0 and leaves the
 * structure and the last error alone, and CommDlgExtendedError then answers
 * CDERR_INITIALIZATION, whatever structure it was given (99W:14-40).
 */
static DWORD wide_refused(void)
{
    comdlg32_error = CDERR_INITIALIZATION;

    return 0;
}

BOOL WINAPI ChooseColorW(void *lpcc)
{
    (void) lpcc;

    return (BOOL) wide_refused();
}

BOOL WINAPI ChooseFontW(void *lpcf)
{
    (void) lpcf;

    return (BOOL) wide_refused();
}

HWND WINAPI FindTextW(void *lpfr)
{
    (void) lpfr;

    return (HWND) wide_refused();
}

short WINAPI GetFileTitleW(const WORD *lpszFile, WORD *lpszTitle, WORD cbBuf)
{
    (void) lpszFile;
    (void) lpszTitle;
    (void) cbBuf;

    return (short) wide_refused();
}

BOOL WINAPI GetOpenFileNameW(void *lpofn)
{
    (void) lpofn;

    return (BOOL) wide_refused();
}

BOOL WINAPI GetSaveFileNameW(void *lpofn)
{
    (void) lpofn;

    return (BOOL) wide_refused();
}

BOOL WINAPI PageSetupDlgW(void *lppsd)
{
    (void) lppsd;

    return (BOOL) wide_refused();
}

BOOL WINAPI PrintDlgW(void *lppd)
{
    (void) lppd;

    return (BOOL) wide_refused();
}

HWND WINAPI ReplaceTextW(void *lpfr)
{
    (void) lpfr;

    return (HWND) wide_refused();
}

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    (void) reserved;

    if (reason == 1) {
        comdlg32_instance = (HINSTANCE) instance;
        open_box_start();
    }

    return 1;
}
