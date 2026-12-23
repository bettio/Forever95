/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* What the compiler calls by itself for a structure of some size. */

void *memset(void *to, int value, unsigned int length);
void *memcpy(void *to, const void *from, unsigned int length);

void *memset(void *to, int value, unsigned int length)
{
    void *at = to;

    __asm__ __volatile__("rep stosb" : "+D"(at), "+c"(length) : "a"(value) : "memory", "cc");

    return to;
}

void *memcpy(void *to, const void *from, unsigned int length)
{
    void *at = to;

    __asm__ __volatile__("rep movsb" : "+D"(at), "+S"(from), "+c"(length) : : "memory", "cc");

    return to;
}
