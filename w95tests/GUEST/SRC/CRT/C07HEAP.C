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

#include <stdlib.h>
#include <string.h>

int main(void)
{
    unsigned char *block;
    unsigned char *grown;
    int index;
    int preserved = 1;
    int loops = 0;

    test_begin("C07HEAP");
    block = (unsigned char *) malloc(100);
    test_check(block != NULL, "malloc");
    if (block != NULL) {
        for (index = 0; index < 100; index++) {
            block[index] = (unsigned char) index;
        }
        grown = (unsigned char *) realloc(block, 200);
        test_check(grown != NULL, "realloc");
        if (grown != NULL) {
            for (index = 0; index < 100; index++) {
                if (grown[index] != (unsigned char) index) {
                    preserved = 0;
                }
            }
            test_check(preserved, "preserved");
            free(grown);
        }
    }
    for (index = 0; index < 100; index++) {
        void *temp = malloc(64);

        if (temp != NULL) {
            free(temp);
            loops++;
        }
    }
    test_check_u32((unsigned long) loops, 100, "alloc_loop");
    return test_finish();
}
