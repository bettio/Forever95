/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * STYLE EXCEPTION: the C library's names, which code taken from upstream asks
 * for; a component links none to find them in. strcmp and strncmp are for the
 * components' own. memcpy and its kin are the kernel's (libk/memory.c), which
 * move a word at a time.
 */

#include <string.h>

size_t strlen(const char *text)
{
    size_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

char *strchr(const char *text, int character)
{
    for (;; text++) {
        if (*text == (char) character) {
            return (char *) text;
        }
        if (*text == '\0') {
            return NULL;
        }
    }
}

int strcmp(const char *first, const char *second)
{
    return strncmp(first, second, (size_t) -1);
}

/* Bytes compare as unsigned char, as the C library's do. */
int strncmp(const char *first, const char *second, size_t size)
{
    for (; size != 0; size--, first++, second++) {
        unsigned char left = (unsigned char) *first;
        unsigned char right = (unsigned char) *second;

        if (left != right) {
            return left < right ? -1 : 1;
        }
        if (left == '\0') {
            return 0;
        }
    }

    return 0;
}
