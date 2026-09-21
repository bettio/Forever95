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

#define WORK_WORDS 65536

void w95t_entry(void)
{
    DWORD *buffer;
    DWORD index;
    DWORD steps;
    DWORD walk_sum;
    DWORD hash_a;
    DWORD hash_b;
    unsigned char *bytes;

    rawtest_begin("M20WORK");
    buffer = (DWORD *) VirtualAlloc(NULL, WORK_WORDS * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    rawtest_check(buffer != NULL, "alloc_256k");
    if (buffer == NULL) {
        rawtest_finish();
        return;
    }

    /* Thread a next-index chain through the whole buffer, touching every page. */
    for (index = 0; index < WORK_WORDS; index++) {
        buffer[index] = (index + 1) % WORK_WORDS;
    }
    index = 0;
    steps = 0;
    walk_sum = 0;
    do {
        walk_sum += index;
        index = buffer[index];
        steps++;
    } while (index != 0 && steps < WORK_WORDS + 1);
    rawtest_check_u32(steps, WORK_WORDS, "visited_all");
    rawtest_check_u32(walk_sum, 2147450880, "index_sum");

    /* Fowler-Noll-Vo hash of the bytes, computed twice to prove the pages hold. */
    bytes = (unsigned char *) buffer;
    hash_a = 2166136261u;
    for (index = 0; index < WORK_WORDS * 4; index++) {
        hash_a ^= bytes[index];
        hash_a *= 16777619u;
    }
    hash_b = 2166136261u;
    for (index = 0; index < WORK_WORDS * 4; index++) {
        hash_b ^= bytes[index];
        hash_b *= 16777619u;
    }
    rawtest_check_u32(hash_a, hash_b, "hash_stable");
    rawtest_note_hex("hash", hash_a);
    rawtest_check(VirtualFree(buffer, 0, MEM_RELEASE) != 0, "release");
    rawtest_finish();
}
