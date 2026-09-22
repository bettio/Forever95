/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#include "PROBE.H"

#define PROBESP_COMMAND_CAP (MAX_PATH + 64)

DWORD probe_format_hex(char *text, DWORD length, DWORD value)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    for (shift = 28; shift >= 0; shift -= 4) {
        text[length] = table[(value >> shift) & 0xF];
        length++;
    }
    text[length] = '\0';
    return length;
}

/* CreateProcessA is handed an absolute module path, because Windows 95 will
 * not resolve a relative one (the W95T runners learned this the hard way). */
BOOL probe_spawn_self(const char *arguments, PROCESS_INFORMATION *process)
{
    char path[MAX_PATH];
    char command[PROBESP_COMMAND_CAP];
    STARTUPINFOA startup;
    DWORD length;
    DWORD index;
    DWORD used = 0;

    length = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return FALSE;
    }
    command[used++] = '"';
    for (index = 0; index < length; index++) {
        command[used++] = path[index];
    }
    command[used++] = '"';
    command[used++] = ' ';
    for (index = 0; arguments[index] != '\0' && used + 1 < PROBESP_COMMAND_CAP; index++) {
        command[used++] = arguments[index];
    }
    command[used] = '\0';

    probe_zero(&startup, sizeof(startup));
    probe_zero(process, sizeof(*process));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    return CreateProcessA(path, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, process);
}
