/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "format.h"

#define IMAGE_SIZE 0x3000
#define PREFERRED_BASE 0x00100000U
#define TABLE_RVA 0x2000
#define PE_HEADER_OFFSET 0x80
#define IMAGE_BASE_FIELD (PE_HEADER_OFFSET + 4 + 20 + 28)

/*
 * Every value a HIGHLOW site holds before relocation. A site is only correct
 * afterwards if it holds this plus the delta, and every byte that is not a
 * site still holds FILLER.
 */
#define SITE_VALUE 0x00101234U
#define FILLER 0xC3

/*
 * The table is built by hand, like the import fixtures, because the cases
 * that matter here are the ones no linker writes.
 */
typedef struct
{
    uint8_t bytes[IMAGE_SIZE];
    PeHeaders headers;
    uint32_t table_length;
} RelocImage;

static void put_u32(RelocImage *image, uint32_t rva, uint32_t value)
{
    memcpy(image->bytes + rva, &value, sizeof(value));
}

static uint32_t get_u32(const RelocImage *image, uint32_t rva)
{
    uint32_t value;
    memcpy(&value, image->bytes + rva, sizeof(value));

    return value;
}

static void image_init(RelocImage *image)
{
    memset(image->bytes, FILLER, sizeof(image->bytes));
    memset(&image->headers, 0, sizeof(image->headers));

    image->headers.pe_header_offset = PE_HEADER_OFFSET;
    image->headers.image_base = PREFERRED_BASE;
    image->headers.size_of_image = IMAGE_SIZE;
    image->table_length = 0;

    put_u32(image, IMAGE_BASE_FIELD, PREFERRED_BASE);
}

static void add_block(RelocImage *image, uint32_t page, const uint16_t *entries, uint32_t count)
{
    uint32_t block = TABLE_RVA + image->table_length;
    uint32_t size = 8 + count * 2;

    put_u32(image, block, page);
    put_u32(image, block + 4, size);
    memcpy(image->bytes + block + 8, entries, count * 2);

    image->table_length += size;
    image->headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].VirtualAddress = TABLE_RVA;
    image->headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size = image->table_length;
}

static uint16_t highlow(uint32_t offset)
{
    return (uint16_t) ((IMAGE_REL_BASED_HIGHLOW << 12) | offset);
}

static pe_error_t relocate(RelocImage *image, uint32_t load_base)
{
    return pe_relocate_image(&image->headers, image->bytes, IMAGE_SIZE, load_base);
}

/* A failed relocation has to leave every byte as the mapper wrote it. */
static bool image_unchanged(const RelocImage *image, const uint8_t *before)
{
    return memcmp(image->bytes, before, IMAGE_SIZE) == 0;
}

static void test_relocatable(void)
{
    RelocImage image;
    uint16_t entries[] = {highlow(0x10)};

    image_init(&image);
    host_expect("no table, not relocatable", !pe_is_relocatable(&image.headers));

    add_block(&image, 0x1000, entries, 1);
    host_expect("a table and no flag, relocatable", pe_is_relocatable(&image.headers));

    image.headers.characteristics = IMAGE_FILE_RELOCS_STRIPPED;
    host_expect("a disowned table, not relocatable", !pe_is_relocatable(&image.headers));
}

static void test_zero_delta(void)
{
    static RelocImage image;
    static uint8_t before[IMAGE_SIZE];
    uint16_t entries[] = {highlow(0x10)};

    image_init(&image);
    put_u32(&image, 0x1010, SITE_VALUE);
    add_block(&image, 0x1000, entries, 1);
    memcpy(before, image.bytes, IMAGE_SIZE);

    host_expect("at the preferred base, ok", relocate(&image, PREFERRED_BASE) == PeOk);
    host_expect("at the preferred base, nothing changes", image_unchanged(&image, before));
}

static void test_moves(uint32_t load_base, const char *what)
{
    static RelocImage image;
    static uint8_t before[IMAGE_SIZE];
    /* The ABSOLUTE pad has offset zero, so it names the page start, which is no site. */
    uint16_t first[] = {highlow(0x010), highlow(0x800), highlow(0xFFC),
                        IMAGE_REL_BASED_ABSOLUTE << 12};
    uint16_t second[] = {highlow(0x000)};
    uint32_t sites[] = {0x1010, 0x1800, 0x1FFC, 0x0C00};
    uint32_t delta = load_base - PREFERRED_BASE;

    image_init(&image);
    for (uint32_t i = 0; i < 4; i++) {
        put_u32(&image, sites[i], SITE_VALUE + i * 4);
    }
    add_block(&image, 0x1000, first, 4);
    add_block(&image, 0x0C00, second, 1);
    memcpy(before, image.bytes, IMAGE_SIZE);

    host_expect(what, relocate(&image, load_base) == PeOk);

    for (uint32_t i = 0; i < 4; i++) {
        host_expect_u32("a site moved by the delta", get_u32(&image, sites[i]),
                        SITE_VALUE + i * 4 + delta);
        memcpy(before + sites[i], image.bytes + sites[i], 4);
    }

    /* Windows 95 leaves a moved image's header naming its preferred base. ADR-036. */
    host_expect_u32("the header keeps the preferred base", get_u32(&image, IMAGE_BASE_FIELD),
                    PREFERRED_BASE);

    /* Everything else, the page start the ABSOLUTE entry names included. */
    host_expect("nothing but the sites changed", image_unchanged(&image, before));
}

static void test_last_site(void)
{
    RelocImage image;
    uint16_t last[] = {highlow(0xFFC)};
    uint16_t past[] = {highlow(0xFFD)};

    image_init(&image);
    add_block(&image, 0x2000, last, 1);
    host_expect("a site ending at SizeOfImage", relocate(&image, 0x00400000) == PeOk);

    image_init(&image);
    add_block(&image, 0x2000, past, 1);
    host_expect("a site one byte past SizeOfImage",
                relocate(&image, 0x00400000) == PeRelocOutsideImage);
}

/* Each malformed table is refused with the image left exactly as it was. */
static void expect_refused(RelocImage *image, pe_error_t expected, const char *what)
{
    static uint8_t before[IMAGE_SIZE];

    memcpy(before, image->bytes, IMAGE_SIZE);

    host_expect(what, relocate(image, 0x00400000) == expected);
    host_expect("a refused table changes nothing", image_unchanged(image, before));
}

static void test_bad_blocks(void)
{
    static RelocImage image;
    uint16_t good[] = {highlow(0x010), highlow(0x020)};
    uint16_t entries[] = {highlow(0x010)};
    uint16_t typed[] = {highlow(0x010), (uint16_t) ((1 << 12) | 0x20)};
    uint16_t into_table[] = {highlow(0x004)};

    /* A good block first, so that a refusal after it proves the two passes. */
    image_init(&image);
    put_u32(&image, 0x1010, SITE_VALUE);
    add_block(&image, 0x1000, good, 2);
    put_u32(&image, TABLE_RVA + image.table_length, 0x1000);
    put_u32(&image, TABLE_RVA + image.table_length + 4, 0);
    image.table_length += 8;
    image.headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size = image.table_length;
    expect_refused(&image, PeBadRelocBlock, "a block of size zero");

    image_init(&image);
    add_block(&image, 0x1000, entries, 1);
    put_u32(&image, TABLE_RVA + 4, 4);
    expect_refused(&image, PeBadRelocBlock, "a block smaller than its header");

    image_init(&image);
    add_block(&image, 0x1000, good, 2);
    put_u32(&image, TABLE_RVA + 4, 11);
    expect_refused(&image, PeBadRelocBlock, "a block of odd size");

    image_init(&image);
    add_block(&image, 0x1000, good, 2);
    put_u32(&image, TABLE_RVA + 4, 14);
    expect_refused(&image, PeBadRelocBlock, "a block past the end of the table");

    image_init(&image);
    add_block(&image, 0x1000, good, 2);
    image.headers.data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size += 4;
    expect_refused(&image, PeBadRelocBlock, "a table ending part way through a header");

    image_init(&image);
    add_block(&image, 0x1000, typed, 2);
    expect_refused(&image, PeUnsupportedRelocType, "a HIGH entry");

    image_init(&image);
    add_block(&image, 0x5000, entries, 1);
    expect_refused(&image, PeRelocOutsideImage, "a page past the image");

    image_init(&image);
    add_block(&image, TABLE_RVA, into_table, 1);
    expect_refused(&image, PeBadRelocBlock, "a site inside the table");
}

void test_reloc(void)
{
    test_relocatable();
    test_zero_delta();
    test_moves(0x03F00000U, "moved up");
    test_moves(0x00010000U, "moved down");
    test_last_site();
    test_bad_blocks();
}
