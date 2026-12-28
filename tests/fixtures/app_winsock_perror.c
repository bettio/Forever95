/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WSOCK32.DLL's s_perror, asked about the errors that Q114PER did not ask
 * about: C's past 60 to the last, numbers with no words, and no text. This has
 * no standard output meanwhile, so only what goes to standard error is seen.
 */

#include "app_support.h"

__declspec(dllimport) int __stdcall SetStdHandle(unsigned long nStdHandle, void *hHandle);
__declspec(dllimport) void __stdcall s_perror(const char *text, int error);

void mainCRTStartup(void)
{
    static const int errors[] = {61, 72, 94, 97, 152, 153, 10013, 10093, 12345};
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);

    SetStdHandle(STD_OUTPUT_HANDLE, 0);
    for (unsigned long i = 0; i < sizeof(errors) / sizeof(errors[0]); i++) {
        char number[11];

        app_dec((unsigned long) errors[i], number);
        s_perror(number, errors[i]);
    }
    s_perror(0, 10061);
    SetStdHandle(STD_OUTPUT_HANDLE, out);

    ExitProcess(0);
}
