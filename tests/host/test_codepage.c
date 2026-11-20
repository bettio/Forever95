/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stddef.h>

#include "codepage.h"

typedef struct
{
    uint16_t character;
    uint8_t byte;
} Mapping;

/*
 * Written out from the published mapping files, not read from the tables under
 * test: each pair is somewhere a transposed row or an off-by-one index would
 * show. Both ends of each block are here, because those are the entries an
 * index error reaches first.
 */
static const Mapping ansi_mappings[] = {
    {0x0041, 0x41}, /* LATIN CAPITAL LETTER A */
    {0x007F, 0x7F}, /* the last byte both pages share with ASCII */
    {0x0080, 0x80}, /* undefined on Windows 95, which predates the euro (Q17HEAP) */
    {0x201A, 0x82}, /* SINGLE LOW-9 QUOTATION MARK */
    {0x0152, 0x8C}, /* LATIN CAPITAL LIGATURE OE */
    {0x017D, 0x8E}, /* LATIN CAPITAL LETTER Z WITH CARON */
    {0x2018, 0x91}, /* LEFT SINGLE QUOTATION MARK */
    {0x2122, 0x99}, /* TRADE MARK SIGN */
    {0x0178, 0x9F}, /* LATIN CAPITAL LETTER Y WITH DIAERESIS */
    {0x00A0, 0xA0}, /* NO-BREAK SPACE, where ISO 8859-1 takes over */
    {0x00E9, 0xE9}, /* LATIN SMALL LETTER E WITH ACUTE */
    {0x00FF, 0xFF}, /* LATIN SMALL LETTER Y WITH DIAERESIS */
    {0x0081, 0x81}, /* undefined in the published table, a C1 control in Windows' */
    {0x009D, 0x9D}, /* likewise */
};

static const Mapping oem_mappings[] = {
    {0x0041, 0x41}, /* LATIN CAPITAL LETTER A */
    {0x00C7, 0x80}, /* LATIN CAPITAL LETTER C WITH CEDILLA */
    {0x00E9, 0x82}, /* LATIN SMALL LETTER E WITH ACUTE */
    {0x0192, 0x9F}, /* LATIN SMALL LETTER F WITH HOOK */
    {0x00E1, 0xA0}, /* LATIN SMALL LETTER A WITH ACUTE */
    {0x2591, 0xB0}, /* LIGHT SHADE */
    {0x2510, 0xBF}, /* BOX DRAWINGS LIGHT DOWN AND LEFT */
    {0x2514, 0xC0}, /* BOX DRAWINGS LIGHT UP AND RIGHT */
    {0x03B1, 0xE0}, /* GREEK SMALL LETTER ALPHA */
    {0x00DF, 0xE1}, /* LATIN SMALL LETTER SHARP S */
    {0x03C0, 0xE3}, /* GREEK SMALL LETTER PI */
    {0x2261, 0xF0}, /* IDENTICAL TO */
    {0x25A0, 0xFE}, /* BLACK SQUARE */
    {0x00A0, 0xFF}, /* NO-BREAK SPACE */
};

/* Characters one page has and the other lacks, and some neither has. */
static const uint16_t ansi_unmapped[] = {0x20AC, 0x0100, 0x03B1, 0x2591, 0x263A, 0xFFFF};
static const uint16_t oem_unmapped[] = {0x0080, 0x00A4, 0x00C0, 0x20AC, 0x263A, 0xFFFF};

static void expect_mappings(const char *what, uint32_t code_page, const Mapping *mappings,
                            size_t count)
{
    for (size_t index = 0; index < count; index++) {
        uint8_t byte = 0;
        bool mapped = codepage_from_unicode(code_page, mappings[index].character, &byte);

        host_expect(what, mapped);
        host_expect_u32(what, byte, mappings[index].byte);
    }
}

static void expect_unmapped(const char *what, uint32_t code_page, const uint16_t *characters,
                            size_t count)
{
    for (size_t index = 0; index < count; index++) {
        uint8_t byte = 0x5A;

        host_expect(what, !codepage_from_unicode(code_page, characters[index], &byte));
        host_expect(what, byte == 0x5A);
    }
}

/*
 * The property that holds whatever the individual entries are: a single byte
 * code page is a one-to-one map between 256 characters and 256 bytes. A table
 * with a duplicated entry maps two characters to one byte and leaves another
 * byte unreachable, which no list of sample pairs is sure to catch.
 */
static void expect_bijection(const char *what, uint32_t code_page)
{
    bool reached[256] = {false};
    uint32_t mapped = 0;
    uint32_t distinct = 0;

    for (uint32_t character = 0; character <= 0xFFFF; character++) {
        uint8_t byte;

        if (!codepage_from_unicode(code_page, (uint16_t) character, &byte)) {
            continue;
        }

        mapped++;

        if (!reached[byte]) {
            reached[byte] = true;
            distinct++;
        }
    }

    host_expect_u32(what, mapped, 256);
    host_expect_u32(what, distinct, 256);
}

/*
 * Every byte back to its character and on to the same byte again, and the
 * characters Q17HEAP's MultiByteToWideChar gave for its seven bytes.
 */
static void expect_round_trip(const char *what, uint32_t code_page, const uint16_t expected[7])
{
    static const uint8_t probe_bytes[] = {0x41, 0xE9, 0x82, 0x80, 0x81, 0x9F, 0xFF};

    for (uint32_t value = 0; value <= 0xFF; value++) {
        uint16_t character = 0;
        uint8_t back = 0;

        host_expect(what, codepage_to_unicode(code_page, (uint8_t) value, &character) &&
                              codepage_from_unicode(code_page, character, &back) &&
                              back == (uint8_t) value);
    }
    for (uint32_t i = 0; i < sizeof(probe_bytes); i++) {
        uint16_t character = 0;

        (void) codepage_to_unicode(code_page, probe_bytes[i], &character);
        host_expect_u32(what, character, expected[i]);
    }
}

void test_codepage(void)
{
    static const uint16_t windows95_ansi[] = {0x0041, 0x00E9, 0x201A, 0x0080,
                                              0x0081, 0x0178, 0x00FF};
    static const uint16_t windows95_oem[] = {0x0041, 0x0398, 0x00E9, 0x00C7,
                                             0x00FC, 0x0192, 0x00A0};
    uint16_t character = 0x1234;

    host_expect("1252 is supported", codepage_is_supported(CODEPAGE_ANSI));
    host_expect("437 is supported", codepage_is_supported(CODEPAGE_OEM));
    host_expect("932 is not", !codepage_is_supported(932));
    host_expect("CP_ACP is not a code page here", !codepage_is_supported(0));

    expect_mappings("1252 mapping", CODEPAGE_ANSI, ansi_mappings,
                    sizeof(ansi_mappings) / sizeof(ansi_mappings[0]));
    expect_mappings("437 mapping", CODEPAGE_OEM, oem_mappings,
                    sizeof(oem_mappings) / sizeof(oem_mappings[0]));

    expect_unmapped("1252 unmapped", CODEPAGE_ANSI, ansi_unmapped,
                    sizeof(ansi_unmapped) / sizeof(ansi_unmapped[0]));
    expect_unmapped("437 unmapped", CODEPAGE_OEM, oem_unmapped,
                    sizeof(oem_unmapped) / sizeof(oem_unmapped[0]));

    expect_bijection("1252 is one to one", CODEPAGE_ANSI);
    expect_bijection("437 is one to one", CODEPAGE_OEM);

    expect_round_trip("1252 bytes to characters", CODEPAGE_ANSI, windows95_ansi);
    expect_round_trip("437 bytes to characters", CODEPAGE_OEM, windows95_oem);
    host_expect("no characters from an unsupported page",
                !codepage_to_unicode(932, 0xE9, &character) && character == 0x1234);

    uint8_t byte = 0x5A;

    host_expect("an unsupported page maps nothing above ASCII",
                !codepage_from_unicode(932, 0x00E9, &byte) && byte == 0x5A);

    /* CharLowerA's bytes in Q29BASE: Q, É and Þ go down, × has no pair, Ÿ is ÿ's. */
    host_expect("lower: Q", codepage_lower_1252('Q') == 'q');
    host_expect("lower: E acute", codepage_lower_1252(0xC9) == 0xE9);
    host_expect("lower: thorn", codepage_lower_1252(0xDE) == 0xFE);
    host_expect("lower: times stays", codepage_lower_1252(0xD7) == 0xD7);
    host_expect("lower: Y diaeresis", codepage_lower_1252(0x9F) == 0xFF);
    host_expect("lower: S caron", codepage_lower_1252(0x8A) == 0x9A);

    bool pairs = true;

    for (uint32_t value = 0; value < 256; value++) {
        uint8_t small = (uint8_t) value;
        uint8_t capital = codepage_upper_1252(small);

        if (capital != small && codepage_lower_1252(capital) != small) {
            pairs = false;
        }
    }
    host_expect("lower undoes upper for every pair", pairs);

    /*
     * CharToOemA's table (Q93OEM): ASCII as it is, every character 437 has at
     * its own byte, and Windows 95's look-alikes for a few that it has not.
     */
    bool exact = true;
    bool ascii = true;

    for (uint32_t value = 0; value < 256; value++) {
        uint16_t wide = 0;
        uint8_t oem = 0;

        if (value < 0x80 && codepage_ansi_to_oem((uint8_t) value) != value) {
            ascii = false;
        }
        if (value >= 0x80 && codepage_to_unicode(CODEPAGE_ANSI, (uint8_t) value, &wide) &&
            codepage_from_unicode(CODEPAGE_OEM, wide, &oem) &&
            codepage_ansi_to_oem((uint8_t) value) != oem) {
            exact = false;
        }
    }
    host_expect("to OEM: ASCII as it is", ascii);
    host_expect("to OEM: what 437 has, at its byte", exact);
    host_expect("to OEM: E acute", codepage_ansi_to_oem(0xE9) == 0x82);
    host_expect("to OEM: no-break space", codepage_ansi_to_oem(0xA0) == 0xFF);
    host_expect("to OEM: A grave loses its accent", codepage_ansi_to_oem(0xC0) == 'A');
    host_expect("to OEM: the euro's byte is a question mark", codepage_ansi_to_oem(0x80) == '?');
    host_expect("to OEM: the section sign is 437's 0x15", codepage_ansi_to_oem(0xA7) == 0x15);
    host_expect("to OEM: y diaeresis", codepage_ansi_to_oem(0xFF) == 0x98);
}
