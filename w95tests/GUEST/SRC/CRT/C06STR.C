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

#include <string.h>

int main(void)
{
    char destination[32];
    unsigned char pattern[16];

    test_begin("C06STR");
    test_check_u32((unsigned long) strlen("hello"), 5, "strlen");
    test_check(strcmp("abc", "abc") == 0 && strcmp("abc", "abd") < 0, "strcmp");
    strcpy(destination, "copied");
    test_check_str(destination, "copied", "strcpy");
    memset(pattern, 0xAB, sizeof(pattern));
    test_check(pattern[0] == 0xAB && pattern[15] == 0xAB, "memset");
    memcpy(destination, "1234567890", 10);
    test_check(memcmp(destination, "1234567890", 10) == 0, "memcpy_memcmp");
    return test_finish();
}
