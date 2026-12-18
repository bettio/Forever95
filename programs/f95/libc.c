/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The four functions GCC may call on its own, even in a freestanding build,
 * for a structure's copy or a buffer's clearing. They keep the C library's
 * names because the compiler emits those names.
 */

#include <stddef.h>

void *memcpy(void *destination, const void *source, size_t length);
void *memmove(void *destination, const void *source, size_t length);
void *memset(void *destination, int value, size_t length);
int memcmp(const void *first, const void *second, size_t length);

void *memcpy(void *destination, const void *source, size_t length)
{
    unsigned char *to = destination;
    const unsigned char *from = source;

    while (length-- != 0) {
        *to++ = *from++;
    }

    return destination;
}

void *memmove(void *destination, const void *source, size_t length)
{
    unsigned char *to = destination;
    const unsigned char *from = source;

    if (to < from) {
        return memcpy(destination, source, length);
    }
    while (length-- != 0) {
        to[length] = from[length];
    }

    return destination;
}

void *memset(void *destination, int value, size_t length)
{
    unsigned char *to = destination;

    while (length-- != 0) {
        *to++ = (unsigned char) value;
    }

    return destination;
}

int memcmp(const void *first, const void *second, size_t length)
{
    const unsigned char *a = first;
    const unsigned char *b = second;

    for (size_t i = 0; i < length; i++) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }

    return 0;
}
