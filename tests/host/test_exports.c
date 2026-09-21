/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "format.h"

#define IMAGE_SIZE 0x4000
#define DIRECTORY_RVA 0x1000
#define DIRECTORY_SIZE 0x800
#define FUNCTIONS_RVA 0x1100
#define NAMES_RVA 0x1300
#define ORDINALS_RVA 0x1500
#define STRINGS_RVA 0x1600
#define FORWARDER_RVA 0x1780
#define ORDINAL_BASE 5

/*
 * Built by hand, because the cases that matter are the ones no linker writes:
 * a gap, a forwarder, and each way the tables can point outside the image.
 */
typedef struct
{
    uint8_t bytes[IMAGE_SIZE];
    uint32_t strings_end;
} ExportImage;

static void put_u32(ExportImage *image, uint32_t rva, uint32_t value)
{
    memcpy(image->bytes + rva, &value, sizeof(value));
}

static void put_u16(ExportImage *image, uint32_t rva, uint16_t value)
{
    memcpy(image->bytes + rva, &value, sizeof(value));
}

static uint32_t put_string(ExportImage *image, const char *text)
{
    uint32_t rva = image->strings_end;
    size_t length = strlen(text) + 1;

    memcpy(image->bytes + rva, text, length);
    image->strings_end += (uint32_t) length;

    return rva;
}

static void put_directory(ExportImage *image, uint32_t functions, uint32_t names)
{
    put_u32(image, DIRECTORY_RVA + PE_EXPORT_BASE_OFFSET, ORDINAL_BASE);
    put_u32(image, DIRECTORY_RVA + PE_EXPORT_NUMBER_OF_FUNCTIONS_OFFSET, functions);
    put_u32(image, DIRECTORY_RVA + PE_EXPORT_NUMBER_OF_NAMES_OFFSET, names);
    put_u32(image, DIRECTORY_RVA + PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET, FUNCTIONS_RVA);
    put_u32(image, DIRECTORY_RVA + PE_EXPORT_ADDRESS_OF_NAMES_OFFSET, NAMES_RVA);
    put_u32(image, DIRECTORY_RVA + PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET, ORDINALS_RVA);
}

static void put_name(ExportImage *image, uint32_t slot, const char *name, uint16_t index)
{
    put_u32(image, NAMES_RVA + slot * PE_EXPORT_NAME_SIZE, put_string(image, name));
    put_u16(image, ORDINALS_RVA + slot * PE_EXPORT_NAME_ORDINAL_SIZE, index);
}

/*
 * Five functions at ordinals 5 to 9: the second is a gap and the last a
 * forwarder. Four names, sorted, none of them in function order.
 */
static void build_table(ExportImage *image)
{
    memset(image, 0, sizeof(*image));
    image->strings_end = STRINGS_RVA;

    put_directory(image, 5, 4);

    put_u32(image, FUNCTIONS_RVA + 0, 0x2000);
    put_u32(image, FUNCTIONS_RVA + 4, 0);
    put_u32(image, FUNCTIONS_RVA + 8, 0x2010);
    put_u32(image, FUNCTIONS_RVA + 12, 0x2020);
    put_u32(image, FUNCTIONS_RVA + 16, FORWARDER_RVA);
    memcpy(image->bytes + FORWARDER_RVA, "OTHER.Name", sizeof("OTHER.Name"));

    put_name(image, 0, "Alpha", 3);
    put_name(image, 1, "Beta", 0);
    put_name(image, 2, "Forward", 4);
    put_name(image, 3, "Gamma", 2);
}

static IMAGE_DATA_DIRECTORY directory(void)
{
    IMAGE_DATA_DIRECTORY entry = {DIRECTORY_RVA, DIRECTORY_SIZE};
    return entry;
}

static void expect_name(const ExportImage *image, const PeExports *exports, const char *name,
                        pe_export_lookup_t expected, uint32_t expected_rva)
{
    uint32_t rva = 0xFFFFFFFFU;
    pe_export_lookup_t found = pe_exports_find_name(exports, image->bytes, name, &rva);

    host_expect(name, found == expected);

    if (expected == PeExportFound) {
        host_expect_u32(name, rva, expected_rva);
    }
}

static void expect_ordinal(const ExportImage *image, const PeExports *exports, uint32_t ordinal,
                           pe_export_lookup_t expected, uint32_t expected_rva)
{
    char what[32];
    uint32_t rva = 0xFFFFFFFFU;
    pe_export_lookup_t found = pe_exports_find_ordinal(exports, image->bytes, ordinal, &rva);

    snprintf(what, sizeof(what), "ordinal %u", ordinal);
    host_expect(what, found == expected);

    if (expected == PeExportFound) {
        host_expect_u32(what, rva, expected_rva);
    }
}

static void test_no_directory(void)
{
    static ExportImage image;
    PeExports exports;
    IMAGE_DATA_DIRECTORY none = {0, 0};
    uint32_t rva;

    memset(&image, 0, sizeof(image));

    host_expect("no directory is an empty table",
                pe_exports_read(none, image.bytes, IMAGE_SIZE, &exports) == PeOk);
    host_expect("an empty table has no names",
                pe_exports_find_name(&exports, image.bytes, "Alpha", &rva) == PeExportMissing);
    host_expect("an empty table has no ordinals",
                pe_exports_find_ordinal(&exports, image.bytes, 1, &rva) == PeExportMissing);
}

static void test_lookups(void)
{
    static ExportImage image;
    PeExports exports;

    build_table(&image);
    host_expect("the table is accepted",
                pe_exports_read(directory(), image.bytes, IMAGE_SIZE, &exports) == PeOk);

    /* Every position of the search, both ends included. */
    expect_name(&image, &exports, "Alpha", PeExportFound, 0x2020);
    expect_name(&image, &exports, "Beta", PeExportFound, 0x2000);
    expect_name(&image, &exports, "Gamma", PeExportFound, 0x2010);
    expect_name(&image, &exports, "Forward", PeExportForwarded, 0);

    /* Before the first, between two, after the last, and case. */
    expect_name(&image, &exports, "Aardvark", PeExportMissing, 0);
    expect_name(&image, &exports, "Delta", PeExportMissing, 0);
    expect_name(&image, &exports, "Zeta", PeExportMissing, 0);
    expect_name(&image, &exports, "alpha", PeExportMissing, 0);
    expect_name(&image, &exports, "Alph", PeExportMissing, 0);
    expect_name(&image, &exports, "Alphas", PeExportMissing, 0);
    expect_name(&image, &exports, "", PeExportMissing, 0);

    expect_ordinal(&image, &exports, ORDINAL_BASE, PeExportFound, 0x2000);
    expect_ordinal(&image, &exports, ORDINAL_BASE + 1, PeExportMissing, 0);
    expect_ordinal(&image, &exports, ORDINAL_BASE + 3, PeExportFound, 0x2020);
    expect_ordinal(&image, &exports, ORDINAL_BASE + 4, PeExportForwarded, 0);
    expect_ordinal(&image, &exports, ORDINAL_BASE - 1, PeExportMissing, 0);
    expect_ordinal(&image, &exports, ORDINAL_BASE + 5, PeExportMissing, 0);
    expect_ordinal(&image, &exports, 0, PeExportMissing, 0);
}

/*
 * A search that is off by one anywhere misses some name in a longer table, so
 * every name of one whose length is not a power of two is looked up.
 */
static void test_every_name_found(void)
{
    static ExportImage image;
    PeExports exports;
    const uint32_t count = 37;

    memset(&image, 0, sizeof(image));
    image.strings_end = STRINGS_RVA;
    put_directory(&image, count, count);

    for (uint32_t i = 0; i < count; i++) {
        char name[8];
        snprintf(name, sizeof(name), "F%02u", i);
        put_u32(&image, FUNCTIONS_RVA + i * PE_EXPORT_FUNCTION_SIZE, 0x3000 + i * 0x10);
        put_name(&image, i, name, (uint16_t) i);
    }

    host_expect("a long table is accepted",
                pe_exports_read(directory(), image.bytes, IMAGE_SIZE, &exports) == PeOk);

    uint32_t found = 0;
    for (uint32_t i = 0; i < count; i++) {
        char name[8];
        uint32_t rva = 0;
        snprintf(name, sizeof(name), "F%02u", i);

        if (pe_exports_find_name(&exports, image.bytes, name, &rva) == PeExportFound &&
            rva == 0x3000 + i * 0x10) {
            found++;
        }
    }

    host_expect_u32("every name found at its own address", found, count);
}

static void expect_refused(ExportImage *image, IMAGE_DATA_DIRECTORY entry, const char *what)
{
    PeExports exports;
    host_expect(what,
                pe_exports_read(entry, image->bytes, IMAGE_SIZE, &exports) == PeBadExportDirectory);
}

static void test_refusals(void)
{
    static ExportImage image;
    IMAGE_DATA_DIRECTORY entry = directory();

    build_table(&image);
    entry.Size = PE_EXPORT_DIRECTORY_SIZE - 1;
    expect_refused(&image, entry, "a directory shorter than its header");

    entry = directory();
    entry.VirtualAddress = IMAGE_SIZE - 16;
    expect_refused(&image, entry, "a directory running past the image");

    build_table(&image);
    put_directory(&image, 3, 4);
    expect_refused(&image, directory(), "more names than functions");

    build_table(&image);
    put_directory(&image, PE_MAX_EXPORTS + 1, 4);
    expect_refused(&image, directory(), "more functions than ordinals can name");

    build_table(&image);
    put_u32(&image, DIRECTORY_RVA + PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET, IMAGE_SIZE - 8);
    expect_refused(&image, directory(), "a function table running past the image");

    build_table(&image);
    put_u32(&image, DIRECTORY_RVA + PE_EXPORT_ADDRESS_OF_NAMES_OFFSET, IMAGE_SIZE - 8);
    expect_refused(&image, directory(), "a name table running past the image");

    build_table(&image);
    put_u32(&image, DIRECTORY_RVA + PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET, IMAGE_SIZE - 4);
    expect_refused(&image, directory(), "an ordinal table running past the image");

    build_table(&image);
    put_u16(&image, ORDINALS_RVA + 2, 5);
    expect_refused(&image, directory(), "a name ordinal past the function table");

    build_table(&image);
    put_u32(&image, NAMES_RVA + 4, IMAGE_SIZE);
    expect_refused(&image, directory(), "a name outside the image");

    build_table(&image);
    put_u32(&image, NAMES_RVA + 4, 0);
    expect_refused(&image, directory(), "a name at RVA 0");

    build_table(&image);
    put_u32(&image, FUNCTIONS_RVA + 8, IMAGE_SIZE);
    expect_refused(&image, directory(), "a function outside the image");

    /* The last name runs to the end of the image without a terminator. */
    build_table(&image);
    memset(image.bytes + IMAGE_SIZE - 8, 'X', 8);
    put_u32(&image, NAMES_RVA + 12, IMAGE_SIZE - 8);
    expect_refused(&image, directory(), "an unterminated name");
}

void test_exports(void)
{
    test_no_directory();
    test_lookups();
    test_every_name_found();
    test_refusals();
}
