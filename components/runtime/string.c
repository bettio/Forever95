/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * STYLE EXCEPTION: memcpy, memmove, memset and memcmp keep their standard
 * names. A freestanding compiler still calls them on its own, for a structure
 * copy or a cleared array, and a component links no C library to find them in.
 * They are compiled without loop pattern recognition, which would turn these
 * very loops into calls to themselves. strlen and strchr are here for code
 * taken from upstream, strcmp and strncmp for the components' own.
 */

#include <string.h>

void *memcpy(void *destination, const void *source, size_t size)
{
    unsigned char *to = destination;
    const unsigned char *from = source;

    while (size-- != 0) {
        *to++ = *from++;
    }

    return destination;
}

void *memmove(void *destination, const void *source, size_t size)
{
    unsigned char *to = destination;
    const unsigned char *from = source;

    if (to <= from || to >= from + size) {
        return memcpy(destination, source, size);
    }
    while (size-- != 0) {
        to[size] = from[size];
    }

    return destination;
}

void *memset(void *destination, int value, size_t size)
{
    unsigned char *to = destination;

    while (size-- != 0) {
        *to++ = (unsigned char) value;
    }

    return destination;
}

int memcmp(const void *first, const void *second, size_t size)
{
    const unsigned char *left = first;
    const unsigned char *right = second;

    for (size_t index = 0; index < size; index++) {
        if (left[index] != right[index]) {
            return left[index] < right[index] ? -1 : 1;
        }
    }

    return 0;
}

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
