/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * It loads NESTF.DLL, which frees itself from its DllMain, then NESTM.DLL, one
 * of whose DLLs loads another from its DllMain, and ends with those loaded.
 * The DLLs write the rest of each line.
 */

#include "app_support.h"

__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);

static void write_text(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

void mainCRTStartup(void)
{
    void *library;
    int right;

    write_text("SELF=");
    LoadLibraryA("NESTF.DLL");
    right = GetModuleHandleA("NESTF.DLL") == 0;

    write_text("\r\nATTACH=");
    library = LoadLibraryA("NESTM.DLL");
    write_text("\r\nDETACH=");

    ExitProcess(right && library != 0 ? 0 : 1);
}
