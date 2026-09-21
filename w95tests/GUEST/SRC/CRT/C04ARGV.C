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

int main(int argc, char **argv)
{
    int index;

    test_begin("C04ARGV");
    for (index = 0; index < argc; index++) {
        printf("arg %d = %s\n", index, argv[index]);
    }
    test_check(argc >= 1, "has_args");
    test_check(argv[argc] == NULL, "null_terminated");
    test_note_u32("argc", (unsigned long) argc);
    if (argc >= 3) {
        test_note("a1", argv[1]);
        test_note("a2", argv[2]);
    }
    return test_finish();
}
