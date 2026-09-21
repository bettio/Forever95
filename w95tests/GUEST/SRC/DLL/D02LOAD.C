/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#include "RAWTEST.H"

typedef int(WINAPI *D02MulProc)(int, int);

void w95t_entry(void)
{
    HMODULE library;
    D02MulProc multiply;

    rawtest_begin("D02LOAD");
    library = LoadLibraryA("D02LIB.DLL");
    rawtest_check(library != NULL, "load");
    if (library != NULL) {
        multiply = (D02MulProc) GetProcAddress(library, "D02Mul");
        rawtest_check(multiply != NULL, "resolve");
        if (multiply != NULL) {
            rawtest_check_u32((DWORD) multiply(6, 7), 42, "call");
        }
        rawtest_check(FreeLibrary(library) != 0, "free");
        rawtest_note_hex("handle", (DWORD) library);
    }
    rawtest_finish();
}
