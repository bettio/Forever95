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

#include <stdio.h>

int main(void)
{
    char buffer[64];

    test_begin("C09FMT");
    sprintf(buffer, "%d", -42);
    test_check_str(buffer, "-42", "signed");
    sprintf(buffer, "%u", 4000000000U);
    test_check_str(buffer, "4000000000", "unsigned");
    sprintf(buffer, "%x", 0xABCDEF);
    test_check_str(buffer, "abcdef", "hex");
    sprintf(buffer, "%08X", 0x1234);
    test_check_str(buffer, "00001234", "hex_width");
    sprintf(buffer, "%5d", 7);
    test_check_str(buffer, "    7", "width");
    return test_finish();
}
