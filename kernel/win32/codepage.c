/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "codepage.h"

#include <stddef.h>

/*
 * Both code pages agree with ASCII below 0x80, which is the only range the C
 * runtime's own text ever uses; the tables hold what each makes of the rest.
 * Indexed by the byte less 0x80, holding the character that byte stands for,
 * so they read in the order the published mapping files list them.
 */
#define CODEPAGE_ASCII_END 0x80

/*
 * 1252 is ISO 8859-1 from 0xA0 upwards and differs only in the 0x80-0x9F block.
 * The five bytes the published table leaves undefined map to the C1 control
 * with the same number, as the Windows table has them, so that every byte
 * converts to something and back. 0x80 is one of them here: Windows 95 predates
 * the euro, and turned 0x80 into U+0080 (Q17HEAP).
 */
#define CODEPAGE_ANSI_BLOCK_END 0xA0

/*
 * Eight to a row, labelled with the first byte of each, so an entry can be
 * checked against the published table by position. clang-format would pack
 * them into rows of whatever width fits, which loses that.
 */
/* clang-format off */
static const uint16_t codepage_ansi_block[CODEPAGE_ANSI_BLOCK_END - CODEPAGE_ASCII_END] = {
    /* 0x80 */ 0x0080, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    /* 0x88 */ 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    /* 0x90 */ 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    /* 0x98 */ 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
};

static const uint16_t codepage_oem_upper[0x100 - CODEPAGE_ASCII_END] = {
    /* 0x80 */ 0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
    /* 0x88 */ 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
    /* 0x90 */ 0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
    /* 0x98 */ 0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
    /* 0xA0 */ 0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
    /* 0xA8 */ 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
    /* 0xB0 */ 0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
    /* 0xB8 */ 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510,
    /* 0xC0 */ 0x2514, 0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F,
    /* 0xC8 */ 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256C, 0x2567,
    /* 0xD0 */ 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B,
    /* 0xD8 */ 0x256A, 0x2518, 0x250C, 0x2588, 0x2584, 0x258C, 0x2590, 0x2580,
    /* 0xE0 */ 0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,
    /* 0xE8 */ 0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229,
    /* 0xF0 */ 0x2261, 0x00B1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00F7, 0x2248,
    /* 0xF8 */ 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
};
/* clang-format on */

bool codepage_is_supported(uint32_t code_page)
{
    return code_page == CODEPAGE_ANSI || code_page == CODEPAGE_OEM;
}

static bool search_block(const uint16_t *block, size_t length, uint16_t character,
                         uint8_t *byte_out)
{
    for (size_t index = 0; index < length; index++) {
        if (block[index] == character) {
            *byte_out = (uint8_t) (CODEPAGE_ASCII_END + index);
            return true;
        }
    }

    return false;
}

bool codepage_from_unicode(uint32_t code_page, uint16_t character, uint8_t *byte_out)
{
    if (character < CODEPAGE_ASCII_END) {
        *byte_out = (uint8_t) character;
        return true;
    }

    switch (code_page) {
    case CODEPAGE_ANSI:
        if (character >= CODEPAGE_ANSI_BLOCK_END && character <= 0xFF) {
            *byte_out = (uint8_t) character;
            return true;
        }

        return search_block(codepage_ansi_block,
                            sizeof(codepage_ansi_block) / sizeof(codepage_ansi_block[0]), character,
                            byte_out);

    case CODEPAGE_OEM:
        return search_block(codepage_oem_upper,
                            sizeof(codepage_oem_upper) / sizeof(codepage_oem_upper[0]), character,
                            byte_out);

    default:
        return false;
    }
}

bool codepage_to_unicode(uint32_t code_page, uint8_t byte, uint16_t *character_out)
{
    if (byte < CODEPAGE_ASCII_END) {
        *character_out = byte;
        return true;
    }

    switch (code_page) {
    case CODEPAGE_ANSI:
        *character_out =
            byte >= CODEPAGE_ANSI_BLOCK_END ? byte : codepage_ansi_block[byte - CODEPAGE_ASCII_END];
        return true;

    case CODEPAGE_OEM:
        *character_out = codepage_oem_upper[byte - CODEPAGE_ASCII_END];
        return true;

    default:
        return false;
    }
}

/*
 * Windows 95's own table, read back through CharToOemA (Q93OEM): where 437 has
 * the character, its byte; otherwise a look-alike (accented capitals lose their
 * accent, quotes straighten) or '?'. Laid out as codepage_oem_upper, by byte.
 */
/* clang-format off */
static const uint8_t codepage_oem_best_fit[0x100 - CODEPAGE_ASCII_END] = {
    /* 0x80 */ 0x3F, 0x3F, 0x2C, 0x9F, 0x2C, 0x2E, 0x2B, 0xD8,
    /* 0x88 */ 0x5E, 0x25, 0x53, 0x3C, 0x4F, 0x3F, 0x3F, 0x3F,
    /* 0x90 */ 0x3F, 0x60, 0x27, 0x22, 0x22, 0x07, 0x2D, 0x2D,
    /* 0x98 */ 0x7E, 0x54, 0x73, 0x3E, 0x6F, 0x3F, 0x3F, 0x59,
    /* 0xA0 */ 0xFF, 0xAD, 0x9B, 0x9C, 0x0F, 0x9D, 0xDD, 0x15,
    /* 0xA8 */ 0x22, 0x63, 0xA6, 0xAE, 0xAA, 0x2D, 0x72, 0x5F,
    /* 0xB0 */ 0xF8, 0xF1, 0xFD, 0x33, 0x27, 0xE6, 0x14, 0xFA,
    /* 0xB8 */ 0x2C, 0x31, 0xA7, 0xAF, 0xAC, 0xAB, 0x5F, 0xA8,
    /* 0xC0 */ 0x41, 0x41, 0x41, 0x41, 0x8E, 0x8F, 0x92, 0x80,
    /* 0xC8 */ 0x45, 0x90, 0x45, 0x45, 0x49, 0x49, 0x49, 0x49,
    /* 0xD0 */ 0x44, 0xA5, 0x4F, 0x4F, 0x4F, 0x4F, 0x99, 0x78,
    /* 0xD8 */ 0x4F, 0x55, 0x55, 0x55, 0x9A, 0x59, 0x5F, 0xE1,
    /* 0xE0 */ 0x85, 0xA0, 0x83, 0x61, 0x84, 0x86, 0x91, 0x87,
    /* 0xE8 */ 0x8A, 0x82, 0x88, 0x89, 0x8D, 0xA1, 0x8C, 0x8B,
    /* 0xF0 */ 0x64, 0xA4, 0x95, 0xA2, 0x93, 0x6F, 0x94, 0xF6,
    /* 0xF8 */ 0x6F, 0x97, 0xA3, 0x96, 0x81, 0x79, 0x5F, 0x98,
};
/* clang-format on */

uint8_t codepage_ansi_to_oem(uint8_t byte)
{
    return byte < CODEPAGE_ASCII_END ? byte : codepage_oem_best_fit[byte - CODEPAGE_ASCII_END];
}

uint8_t codepage_oem_to_ansi(uint8_t byte)
{
    uint16_t character;
    uint8_t ansi;

    if (byte < CODEPAGE_ASCII_END) {
        return byte;
    }
    if (codepage_to_unicode(CODEPAGE_OEM, byte, &character) &&
        codepage_from_unicode(CODEPAGE_ANSI, character, &ansi)) {
        return ansi;
    }
    for (uint32_t candidate = CODEPAGE_ASCII_END; candidate <= 0xFFU; candidate++) {
        if (codepage_ansi_to_oem((uint8_t) candidate) == byte) {
            return (uint8_t) candidate;
        }
    }

    return '?';
}

uint8_t codepage_upper_1252(uint8_t byte)
{
    if ((byte >= 'a' && byte <= 'z') || (byte >= 0xE0 && byte <= 0xFE && byte != 0xF7)) {
        return (uint8_t) (byte - 0x20);
    }
    if (byte == 0x9A || byte == 0x9C || byte == 0x9E) {
        return (uint8_t) (byte - 0x10);
    }

    return byte == 0xFF ? 0x9F : byte;
}

uint8_t codepage_lower_1252(uint8_t byte)
{
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 0xC0 && byte <= 0xDE && byte != 0xD7)) {
        return (uint8_t) (byte + 0x20);
    }
    if (byte == 0x8A || byte == 0x8C || byte == 0x8E) {
        return (uint8_t) (byte + 0x10);
    }

    return byte == 0x9F ? 0xFF : byte;
}
