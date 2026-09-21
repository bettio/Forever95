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

static DWORD to_upper(DWORD value)
{
    if (value >= 'a' && value <= 'z') {
        return value - ('a' - 'A');
    }
    return value;
}

void w95t_entry(void)
{
    HMODULE module = GetModuleHandleA(NULL);
    char path[260];
    DWORD length;
    DWORD tail;
    int is_exe = 0;

    rawtest_begin("P09MODUL");
    length = GetModuleFileNameA(NULL, path, sizeof(path));
    rawtest_check(module != NULL, "handle");
    rawtest_check(length > 0 && length < sizeof(path), "filename");
    if (length >= 4) {
        tail = length - 4;
        is_exe = path[tail] == '.' && to_upper((unsigned char) path[tail + 1]) == 'E' &&
                 to_upper((unsigned char) path[tail + 2]) == 'X' &&
                 to_upper((unsigned char) path[tail + 3]) == 'E';
    }
    rawtest_check(is_exe, "ends_exe");
    rawtest_note_str("path", path);
    rawtest_note_hex("base", (DWORD) module);
    rawtest_finish();
}
