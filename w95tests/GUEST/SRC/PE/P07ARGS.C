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

void w95t_entry(void)
{
    LPSTR command = GetCommandLineA();
    DWORD length = 0;
    DWORD tokens = 0;
    int in_token = 0;

    rawtest_begin("P07ARGS");
    rawtest_check(command != NULL, "not_null");
    if (command != NULL) {
        while (command[length] != '\0' && length < 32768) {
            char value = command[length];

            if (value == ' ' || value == '\t') {
                in_token = 0;
            } else if (!in_token) {
                in_token = 1;
                tokens++;
            }
            length++;
        }
    }
    rawtest_check(length > 0 && length < 32768, "terminated");
    rawtest_check(tokens >= 1, "has_program");
    rawtest_note_u32("args", tokens);
    rawtest_note_u32("length", length);
    rawtest_note_str("cmd", command != NULL ? command : "");
    rawtest_finish();
}
