/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * LZEXPAND's unpacker on its own: what a header says, single bytes and runs,
 * taken in pieces of any size, past the window's end and out of the blanks it
 * begins with; and the names a packed file goes by, as Windows 95 gave them
 * (those in a folder with a dot were not asked).
 */
#include "host_test.h"

#include <string.h>

#include "w16_lz.h"

typedef struct
{
    const uint8_t *bytes;
    uint32_t count;
    uint32_t at;
} Packed;

static bool next_byte(void *context, uint8_t *byte_out)
{
    Packed *packed = context;

    if (packed->at == packed->count) {
        return false;
    }
    *byte_out = packed->bytes[packed->at++];

    return true;
}

static void test_header(void)
{
    uint8_t header[W16_LZ_HEADER] = {'S',  'Z', 'D', 'D', 0x88, 0xF0, 0x27,
                                     0x33, 'A', 'e', 4,   3,    2,    1};
    W16LzHeader found = {0};

    host_expect("packed", w16_lz_header(header, sizeof(header), &found) == W16LzPacked);
    host_expect_u32("the last letter", (uint8_t) found.last, 'e');
    host_expect_u32("the length", found.size, 0x01020304);
    host_expect("too short for its header", w16_lz_header(header, 13, &found) == W16LzOther);
    host_expect("shorter than its signature", w16_lz_header(header, 7, &found) == W16LzPlain);
    header[8] = 'B';
    host_expect("another way", w16_lz_header(header, sizeof(header), &found) == W16LzOther);
    header[7] = 0x34;
    host_expect("not packed", w16_lz_header(header, sizeof(header), &found) == W16LzPlain);
}

/*
 * "ab", a run of eighteen that begins at the first of them and so repeats what
 * it writes, "c", and three of the blanks that lie before the first byte.
 */
static void test_unpack(void)
{
    static const uint8_t bytes[] = {0x0B, 'a', 'b', 0xF0, 0xFF, 'c', 0xED, 0xF0};
    static const char text[] = "abababababababababab"
                               "c"
                               "   ";
    static W16LzUnpack unpack;
    Packed packed = {bytes, sizeof(bytes), 0};
    uint8_t out[32] = {0};

    w16_lz_start(&unpack);
    host_expect_u32("three first", w16_lz_unpack(&unpack, next_byte, &packed, out, 3), 3);
    host_expect("inside the run", memcmp(out, "aba", 3) == 0);
    host_expect_u32("the rest in one", w16_lz_unpack(&unpack, next_byte, &packed, out + 3, 21), 21);
    host_expect("all of it", memcmp(out, text, sizeof(text) - 1U) == 0);
    host_expect_u32("and no more", w16_lz_unpack(&unpack, next_byte, &packed, out, 1), 0);

    packed.at = 0;
    w16_lz_start(&unpack);
    host_expect_u32("passed over", w16_lz_unpack(&unpack, next_byte, &packed, NULL, 19), 19);
    host_expect_u32("then read", w16_lz_unpack(&unpack, next_byte, &packed, out, 2), 2);
    host_expect("where it was", memcmp(out, "bc", 2) == 0);

    /* Cut in the middle of the run's two bytes: only what was whole came. */
    packed.at = 0;
    packed.count = 4;
    w16_lz_start(&unpack);
    host_expect_u32("cut short", w16_lz_unpack(&unpack, next_byte, &packed, out, 24), 2);
}

/* 5,000 single bytes, then a run out of the window's end and its beginning. */
static void test_window(void)
{
    static uint8_t bytes[5000U + 5000U / 8U + 3U];
    static uint8_t out[5018];
    static W16LzUnpack unpack;
    uint32_t count = 0;
    /* The last eight bytes before the window went round are at FF8h on, the first after it at 0. */
    static const uint8_t run[] = {0x00, 0xF8, 0xFF};

    for (uint32_t at = 0; at < 5000U; at++) {
        if (at % 8U == 0) {
            bytes[count++] = 0xFF;
        }
        bytes[count++] = (uint8_t) (at * 7U + at / 256U);
    }
    memcpy(&bytes[count], run, sizeof(run));

    Packed packed = {bytes, count + sizeof(run), 0};

    w16_lz_start(&unpack);
    host_expect_u32("all", w16_lz_unpack(&unpack, next_byte, &packed, out, sizeof(out)),
                    sizeof(out));
    /* FF0h was the first byte's place: 4096 further on is byte 4096, eight more FF8h. */
    host_expect("the run goes round the window", memcmp(&out[5000], &out[4104], 18) == 0);
}

static void expect_names(const char *packed, char last, const char *before)
{
    char out[32];

    host_expect("a name before", w16_lz_name_before(packed, last, out, sizeof(out)));
    host_expect_string(packed, out, before);
}

static void expect_packed(const char *name, const char *packed)
{
    char out[32];

    host_expect("a packed name", w16_lz_name_packed(name, out, sizeof(out)));
    host_expect_string(name, out, packed);
}

static void test_names(void)
{
    char out[10];

    expect_names("C:\\LZA.TX_", 'T', "C:\\LZA.TXT");
    expect_names("C:\\lza.tx_", 't', "C:\\lza.txT");
    expect_names("C:\\LZB.TX_", 0, "C:\\LZB.TX");
    expect_names("C:\\LZC.T_", 'X', "C:\\LZC.TX");
    expect_names("C:\\LZD._", 'X', "C:\\LZD.X");
    expect_names("C:\\LZD._", 0, "C:\\LZD");
    expect_names("C:\\LZE", 'X', "C:\\LZE");
    expect_names("C:\\LZG_.TXT", 'Q', "C:\\LZG_.TXT");
    expect_names("C:\\A.B\\C_", 'X', "C:\\A.B\\C_");

    expect_packed("C:\\LZA.TXT", "C:\\LZA.TX_");
    expect_packed("C:\\LZC.TX", "C:\\LZC.TX_");
    expect_packed("C:\\LZC.T", "C:\\LZC.T_");
    expect_packed("C:\\LZD", "C:\\LZD._");
    expect_packed("C:\\A.BCD\\E", "C:\\A.BCD\\E._");
    host_expect("no room for the name", !w16_lz_name_packed("C:\\LZA.TXT", out, sizeof(out)));
    host_expect("nor for two more", !w16_lz_name_packed("C:\\LZDEF", out, sizeof(out)));
    host_expect("nor for the old one", !w16_lz_name_before("C:\\LZA.TX_", 'T', out, sizeof(out)));
}

void test_w16_lz(void)
{
    test_header();
    test_unpack();
    test_window();
    test_names();
}
