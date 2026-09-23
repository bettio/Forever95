/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The resource walk against Q18RES's own resources, as RC and CVTRES laid
 * them out on Windows 95, against the Calculator's when a copy is at hand
 * (it is not ours to ship), and against directories built here to be wrong.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "format.h"
#include "resource.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define Q18RES_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/../../BIN/Q18RES.EXE"
#define CALC_PATH STRINGIFY(FOREVER95_LOCAL_DIR) "/CALC.EXE"

typedef struct
{
    uint8_t *bytes;
    uint32_t size;
} Image;

static bool image_read(void *context, uint32_t rva, void *out, uint32_t size)
{
    const Image *image = context;

    if (rva > image->size || size > image->size - rva) {
        return false;
    }

    memcpy(out, image->bytes + rva, size);

    return true;
}

static bool load_image(const char *path, Image *image, PeResourceSource *source)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return false;
    }

    static uint8_t raw[1 << 20];
    size_t size = fread(raw, 1, sizeof(raw), file);

    fclose(file);

    PeHeaders headers;

    if (pe_validate(raw, (uint32_t) size, PeImageWindowsExecutable, &headers) != PeOk) {
        return false;
    }

    image->size = headers.size_of_image;
    image->bytes = calloc(1, image->size);
    if (image->bytes == NULL ||
        pe_map_image(&headers, raw, (uint32_t) size, image->bytes, image->size) != PeOk) {
        return false;
    }

    source->read = image_read;
    source->context = image;
    source->directory_rva = headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress;
    source->directory_size = headers.data_directory[IMAGE_DIRECTORY_ENTRY_RESOURCE].Size;

    return true;
}

/* A string entry as 1252 text; every character here is ASCII. */
static bool string_of(const PeResourceSource *source, uint16_t id, char *out, size_t out_size)
{
    uint32_t rva;
    uint16_t length;

    if (pe_resource_string(source, id, &rva, &length) != PeResourceFound || length >= out_size) {
        return false;
    }

    for (uint16_t i = 0; i < length; i++) {
        uint16_t character;

        source->read(source->context, rva + 2U * i, &character, sizeof(character));
        out[i] = (char) character;
    }
    out[length] = '\0';

    return true;
}

static void expect_string(const PeResourceSource *source, uint16_t id, const char *expected)
{
    char text[64] = "";

    host_expect("resource string found", string_of(source, id, text, sizeof(text)));
    host_expect_string("resource string", text, expected);
}

static pe_resource_lookup_t find(const PeResourceSource *source, uint16_t type, const char *name,
                                 uint16_t id, PeResourceData *data)
{
    PeResourceName type_name = pe_resource_id(type);
    PeResourceName resource = name != NULL ? pe_resource_named(name) : pe_resource_id(id);

    return pe_resource_find(source, &type_name, &resource, data);
}

static void expect_size(const PeResourceSource *source, uint16_t type, const char *name,
                        uint16_t id, uint32_t size)
{
    PeResourceData data = {0, 0};

    host_expect("resource found", find(source, type, name, id, &data) == PeResourceFound);
    host_expect_u32("resource size", data.size, size);
}

static void expect_missing(const PeResourceSource *source, uint16_t type, const char *name,
                           uint16_t id)
{
    PeResourceData data;

    host_expect("resource missing", find(source, type, name, id, &data) == PeResourceMissing);
}

static void test_q18res(void)
{
    static Image image;
    PeResourceSource source;

    host_expect("Q18RES.EXE loads", load_image(Q18RES_PATH, &image, &source));
    if (image.bytes == NULL) {
        return;
    }

    expect_string(&source, 0, "Zero");
    expect_string(&source, 1, "One");
    expect_string(&source, 2, "Hello");
    expect_string(&source, 5, "Tab\there");
    expect_string(&source, 17, "Seventeen");
    expect_string(&source, 40, "Forty");
    /* An entry left out of a block that exists is an empty string. */
    expect_string(&source, 3, "");
    expect_string(&source, 41, "");

    uint32_t rva;
    uint16_t length;

    host_expect("string block missing",
                pe_resource_string(&source, 99, &rva, &length) == PeResourceMissing);

    expect_size(&source, PE_RESOURCE_GROUP_ICON, "Q18ICON", 0, 20);
    expect_size(&source, PE_RESOURCE_GROUP_ICON, "q18icon", 0, 20);
    expect_size(&source, PE_RESOURCE_GROUP_ICON, NULL, 2, 20);
    expect_size(&source, PE_RESOURCE_GROUP_ICON, "#2", 0, 20);
    expect_missing(&source, PE_RESOURCE_GROUP_ICON, "NOPE", 0);
    expect_missing(&source, PE_RESOURCE_GROUP_ICON, NULL, 77);
    expect_missing(&source, PE_RESOURCE_GROUP_ICON, "#77", 0);
    /* 72 bytes: nine accelerators of eight. */
    expect_size(&source, PE_RESOURCE_ACCELERATOR, "Q18ACC", 0, 72);
    expect_missing(&source, PE_RESOURCE_ACCELERATOR, "NOPE", 0);
    expect_missing(&source, PE_RESOURCE_MENU, "Q18ACC", 0);
    expect_missing(&source, 99, "Q18ACC", 0);

    PeResourceData data;

    host_expect("menu by name",
                find(&source, PE_RESOURCE_MENU, "Q18MENU", 0, &data) == PeResourceFound);
    host_expect("menu by number",
                find(&source, PE_RESOURCE_MENU, NULL, 4, &data) == PeResourceFound);
    host_expect("dialog by name",
                find(&source, PE_RESOURCE_DIALOG, "Q18DLG", 0, &data) == PeResourceFound);

    /* A name that cannot be stored is never found, whatever it is. */
    char long_name[PE_RESOURCE_NAME_MAX + 2];

    memset(long_name, 'Q', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    expect_missing(&source, PE_RESOURCE_MENU, long_name, 0);
}

static void test_calc(void)
{
    static Image image;
    PeResourceSource source;

    /* The Calculator is a local copy only; without it there is nothing to hold. */
    if (!load_image(CALC_PATH, &image, &source)) {
        return;
    }

    expect_string(&source, 0, "Sta");
    expect_string(&source, 1, "Ave");
    expect_size(&source, PE_RESOURCE_DIALOG, "SC", 0, 502);
    expect_size(&source, PE_RESOURCE_DIALOG, "SB", 0, 312);
    expect_size(&source, PE_RESOURCE_MENU, "SM", 0, 238);
    expect_size(&source, PE_RESOURCE_MENU, NULL, 4, 40);
    expect_size(&source, PE_RESOURCE_ACCELERATOR, "SA", 0, 608);
    expect_size(&source, PE_RESOURCE_GROUP_ICON, "SC", 0, 34);
}

/*
 * A directory of one type with one name and one language, laid out by hand:
 * root at 0, the type's directory at 0x18, the name's at 0x30, the data
 * entry at 0x48 and the name string "AB" at 0x58.
 */
static uint8_t broken[0x60];

static void put32(uint32_t offset, uint32_t value)
{
    memcpy(broken + offset, &value, sizeof(value));
}

static void put16(uint32_t offset, uint16_t value)
{
    memcpy(broken + offset, &value, sizeof(value));
}

static void build_directory(void)
{
    memset(broken, 0, sizeof(broken));
    put16(0x00 + 14, 1);
    put32(0x10, PE_RESOURCE_MENU);
    put32(0x14, 0x80000000U | 0x18);
    put16(0x18 + 12, 1);
    put32(0x28, 0x80000000U | 0x58);
    put32(0x2C, 0x80000000U | 0x30);
    put16(0x30 + 14, 1);
    put32(0x40, 0x409);
    put32(0x44, 0x48);
    put32(0x48, 0x1000);
    put32(0x4C, 0x20);
    put16(0x58, 2);
    put16(0x5A, 'A');
    put16(0x5C, 'B');
}

static bool broken_read(void *context, uint32_t rva, void *out, uint32_t size)
{
    (void) context;

    if (rva > sizeof(broken) || size > sizeof(broken) - rva) {
        return false;
    }

    memcpy(out, broken + rva, size);

    return true;
}

static pe_resource_lookup_t broken_find(const char *name)
{
    PeResourceSource source = {broken_read, NULL, 0, sizeof(broken)};
    PeResourceName type = pe_resource_id(PE_RESOURCE_MENU);
    PeResourceName resource = pe_resource_named(name);
    PeResourceData data;

    return pe_resource_find(&source, &type, &resource, &data);
}

static void test_broken(void)
{
    build_directory();
    host_expect("hand-built directory is found", broken_find("ab") == PeResourceFound);
    host_expect("another name is missing", broken_find("AC") == PeResourceMissing);

    build_directory();
    put32(0x14, 0x18);
    host_expect("a type that is not a directory", broken_find("AB") == PeResourceBroken);

    build_directory();
    put32(0x44, 0x80000000U | 0x30);
    host_expect("a language that is a directory", broken_find("AB") == PeResourceBroken);

    build_directory();
    put32(0x2C, 0x80000000U | 0x00);
    host_expect("a name pointing back at the root", broken_find("AB") == PeResourceBroken);

    build_directory();
    put16(0x18 + 12, 40);
    host_expect("entries past the directory", broken_find("ZZ") == PeResourceBroken);

    build_directory();
    put32(0x28, 0x80000000U | 0x5E);
    put16(0x5E, 2);
    host_expect("a name running past the directory", broken_find("AB") == PeResourceBroken);

    build_directory();
    put32(0x14, 0x80000000U | 0x7FFFFFF0U);
    host_expect("a directory far outside", broken_find("AB") == PeResourceBroken);

    build_directory();
    put32(0x4C, 0xFFFFFFF0U);
    host_expect("data that wraps around", broken_find("AB") == PeResourceBroken);
}

void test_pe_resource(void)
{
    test_q18res();
    test_calc();
    test_broken();
}
