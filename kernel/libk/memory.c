/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: memcpy, memmove, memset and memcmp keep their standard
 * names with no module prefix. GCC emits calls to them from ordinary C code
 * even under -ffreestanding, so the linker has to find these exact symbols.
 */

#include "libk.h"

#include <stdint.h>

/*
 * Copies and fills go a word at a time with the string instructions, which a
 * 386 has: a byte at a time, reading a 640x480 picture in took most of its
 * 37 ms under QEMU (ADR-253). The direction flag is clear between calls, as
 * the C calling convention keeps it.
 */
static void copy_forward(void *dest, const void *src, size_t n)
{
    size_t words = n / 4U;
    size_t bytes = n % 4U;

    __asm__ volatile("rep movsl" : "+D"(dest), "+S"(src), "+c"(words) : : "memory");
    __asm__ volatile("rep movsb" : "+D"(dest), "+S"(src), "+c"(bytes) : : "memory");
}

void *memcpy(void *dest, const void *src, size_t n)
{
    copy_forward(dest, src, n);

    return dest;
}

void *memmove(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;

    if (d == s || n == 0) {
        return dest;
    }

    if (d < s || d >= s + n) {
        copy_forward(dest, src, n);
    } else {
        for (size_t i = n; i > 0; i--) {
            d[i - 1] = s[i - 1];
        }
    }

    return dest;
}

void *memset(void *s, int c, size_t n)
{
    void *p = s;
    uint32_t word = (uint32_t) (unsigned char) c * 0x01010101U;
    size_t words = n / 4U;
    size_t bytes = n % 4U;

    __asm__ volatile("rep stosl" : "+D"(p), "+c"(words) : "a"(word) : "memory");
    __asm__ volatile("rep stosb" : "+D"(p), "+c"(bytes) : "a"(word) : "memory");

    return s;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *pa = a;
    const unsigned char *pb = b;

    for (size_t i = 0; i < n; i++) {
        if (pa[i] != pb[i]) {
            return (int) pa[i] - (int) pb[i];
        }
    }

    return 0;
}
