/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The code page's table is the kernel's own (kernel/win32/codepage.c, built
 * into this component too), so a name means here what it means to the
 * KERNEL32 call that passed it on.
 */

#include "names.h"

#include "codepage.h"

bool names_to_utf8(const char *ansi, char *out, uint32_t size)
{
    uint32_t length = 0;

    for (; *ansi != '\0'; ansi++) {
        uint8_t byte = (uint8_t) *ansi;
        uint16_t character = byte;
        uint8_t encoded[3];
        uint32_t count;

        if (byte >= 0x80 && !codepage_to_unicode(CODEPAGE_ANSI, byte, &character)) {
            return false;
        }
        if (character < 0x80) {
            encoded[0] = (uint8_t) character;
            count = 1;
        } else if (character < 0x800) {
            encoded[0] = (uint8_t) (0xC0 | (character >> 6));
            encoded[1] = (uint8_t) (0x80 | (character & 0x3F));
            count = 2;
        } else {
            encoded[0] = (uint8_t) (0xE0 | (character >> 12));
            encoded[1] = (uint8_t) (0x80 | ((character >> 6) & 0x3F));
            encoded[2] = (uint8_t) (0x80 | (character & 0x3F));
            count = 3;
        }
        if (length + count >= size) {
            return false;
        }
        for (uint32_t i = 0; i < count; i++) {
            out[length++] = (char) encoded[i];
        }
    }
    out[length] = '\0';

    return true;
}
