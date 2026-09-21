/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links a normal C runtime.
 */

#include "TEST.H"

#include <stddef.h>

#if defined(W95T_ML)
#define CRT_ID "C01ML"
#define CRT_TAG "ML"
#elif defined(W95T_MT)
#define CRT_ID "C02MT"
#define CRT_TAG "MT"
#elif defined(W95T_MD)
#define CRT_ID "C03MD"
#define CRT_TAG "MD"
#else
#define CRT_ID "C00CRT"
#define CRT_TAG "NONE"
#endif

int main(int argc, char **argv, char **envp)
{
    test_begin(CRT_ID);
    test_check(argc >= 1, "argc");
    test_check(argv[0] != NULL && argv[0][0] != '\0', "argv0");
    test_check(argv[argc] == NULL, "argv_null");
    test_check(envp != NULL, "envp");
    test_note("crt", CRT_TAG);
    test_note_u32("argc", (unsigned long) argc);
    return test_finish();
}
