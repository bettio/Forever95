/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-269: LoadLibraryA of what is no Win32 module, as Windows 95 answers it
 * (W1 Q101CH32): an NE library NULL with 31, and with LOAD_LIBRARY_AS_DATAFILE
 * NULL with 11; an NE program 31; from C: and from the boot's modules alike,
 * whose copy has a name C: does not hold, so that neither answers for the other.
 * A DOS program, plain MZ or an MZ stub before an LE header, stays 193. Each
 * check is a bit of the exit code (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) void *__stdcall LoadLibraryExA(const char *lpLibFileName, void *hFile,
                                                     unsigned long dwFlags);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define LOAD_LIBRARY_AS_DATAFILE 0x2UL
#define ERROR_BAD_FORMAT 11UL
#define ERROR_GEN_FAILURE 31UL
#define ERROR_BAD_EXE_FORMAT 193UL

static int refused(const char *name, unsigned long flags, unsigned long error)
{
    void *module;

    SetLastError(0);
    module = flags != 0 ? LoadLibraryExA(name, 0, flags) : LoadLibraryA(name);

    return module == 0 && GetLastError() == error;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (refused("C:\\FOREIGN\\NEDLL.DLL", 0, ERROR_GEN_FAILURE)) {
        checks |= APP_FLIB_NE_LIBRARY;
    }
    if (refused("C:\\FOREIGN\\NEDLL.DLL", LOAD_LIBRARY_AS_DATAFILE, ERROR_BAD_FORMAT)) {
        checks |= APP_FLIB_NE_LIBRARY_DATA;
    }
    if (refused("C:\\FOREIGN\\HELLO16.EXE", 0, ERROR_GEN_FAILURE)) {
        checks |= APP_FLIB_NE_PROGRAM;
    }
    if (refused("C:\\FOREIGN\\HELLO.EXE", 0, ERROR_BAD_EXE_FORMAT) &&
        refused("C:\\FOREIGN\\LE.EXE", 0, ERROR_BAD_EXE_FORMAT)) {
        checks |= APP_FLIB_DOS_PROGRAM;
    }
    if (refused("NEBOOT.DLL", 0, ERROR_GEN_FAILURE) &&
        refused("NEBOOT.DLL", LOAD_LIBRARY_AS_DATAFILE, ERROR_BAD_FORMAT)) {
        checks |= APP_FLIB_CATALOG;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
