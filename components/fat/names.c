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
#include "ff.h"

bool names_to_utf8(const char *ansi, char *out, uint32_t size)
{
    uint32_t length = 0;

    for (; *ansi != '\0'; ansi++) {
        uint8_t byte = (uint8_t) *ansi;
        uint16_t character = byte;
        uint8_t encoded[3];
        uint32_t count;

        /* FatFs ends a path at a control character: what comes before would be another's name. */
        if (byte < ' ' || (byte >= 0x80 && !codepage_to_unicode(CODEPAGE_ANSI, byte, &character))) {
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

/* The next character of a UTF-8 name, or 0xFFFF for a sequence that is none. */
static uint32_t next_character(const char **utf8)
{
    const uint8_t *at = (const uint8_t *) *utf8;
    uint32_t character;
    uint32_t more;

    if (at[0] < 0x80) {
        *utf8 += 1;
        return at[0];
    }
    if ((at[0] & 0xE0) == 0xC0) {
        character = at[0] & 0x1FU;
        more = 1;
    } else if ((at[0] & 0xF0) == 0xE0) {
        character = at[0] & 0x0FU;
        more = 2;
    } else {
        character = 0xFFFFU;
        more = (at[0] & 0xF8) == 0xF0 ? 3U : 0U;
    }
    *utf8 += 1;
    for (uint32_t i = 0; i < more; i++) {
        if ((at[1 + i] & 0xC0) != 0x80) {
            return 0xFFFFU;
        }
        character = (character << 6) | (at[1 + i] & 0x3FU);
        *utf8 += 1;
    }

    return more == 3 ? 0xFFFFU : character;
}

void names_from_utf8(const char *utf8, char *out, uint32_t size)
{
    uint32_t length = 0;

    while (*utf8 != '\0' && length + 1 < size) {
        uint32_t character = next_character(&utf8);
        uint8_t byte;

        if (character > 0xFFFFU ||
            !codepage_from_unicode(CODEPAGE_ANSI, (uint16_t) character, &byte)) {
            byte = '?';
        }
        out[length++] = (char) byte;
    }
    out[length] = '\0';
}

bool names_too_long(const char *path)
{
    uint32_t characters = 0;

    for (; *path != '\0'; path++) {
        uint8_t byte = (uint8_t) *path;

        if (byte == '\\' || byte == '/') {
            characters = 0;
        } else if ((byte & 0xC0) != 0x80) {
            characters++;
        }
    }

    return characters > FF_MAX_LFN;
}
