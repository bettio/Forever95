/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * LoadLibraryExA (Q82RISK): LIBC.DLL, which imports LIBD.DLL, loaded as data
 * has an odd handle, brings in none of its imports and is found by no name;
 * FreeLibrary takes that handle once. With no flags it is LoadLibraryA, and
 * a file handle is refused. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall LoadLibraryExA(const char *lpLibFileName, void *hFile,
                                                    unsigned long dwFlags);
__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

#define LOAD_LIBRARY_AS_DATAFILE 0x00000002UL
#define ERROR_INVALID_PARAMETER 87UL

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *data = LoadLibraryExA("LIBC.DLL", 0, LOAD_LIBRARY_AS_DATAFILE);
    void *plain;

    if (data != 0 && ((unsigned long) data & 1) != 0 && GetModuleHandleA("LIBC.DLL") == 0 &&
        GetModuleHandleA("LIBD.DLL") == 0) {
        checks |= APP_LOAD_DATA_ODD;
    }
    if (data != 0 && FreeLibrary(data) && !FreeLibrary(data)) {
        checks |= APP_LOAD_DATA_FREED;
    }

    plain = LoadLibraryExA("LIBC.DLL", 0, 0);
    if (plain != 0 && ((unsigned long) plain & 1) == 0 && GetModuleHandleA("LIBC.DLL") == plain &&
        GetModuleHandleA("LIBD.DLL") != 0) {
        checks |= APP_LOAD_DATA_PLAIN;
    }
    if (plain != 0) {
        FreeLibrary(plain);
    }
    if (LoadLibraryExA("LIBC.DLL", (void *) 1, 0) == 0 &&
        GetLastError() == ERROR_INVALID_PARAMETER) {
        checks |= APP_LOAD_DATA_FILE_HANDLE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
