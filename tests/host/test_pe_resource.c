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
#define Q37ICON_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/../../BIN/Q37ICON.EXE"
#define CALC_PATH STRINGIFY(FOREVER95_LOCAL_DIR) "/CALC.EXE"
#define COMCTL32_PATH STRINGIFY(FOREVER95_LOCAL_DIR) "/sys/COMCTL32.DLL"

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

static bool load_image(const char *path, pe_image_kind_t kind, Image *image,
                       PeResourceSource *source)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return false;
    }

    static uint8_t raw[1 << 20];
    size_t size = fread(raw, 1, sizeof(raw), file);

    fclose(file);

    PeHeaders headers;

    if (pe_validate(raw, (uint32_t) size, kind, &headers) != PeOk) {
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

    host_expect("Q18RES.EXE loads",
                load_image(Q18RES_PATH, PeImageWindowsExecutable, &image, &source));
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
    if (!load_image(CALC_PATH, PeImageWindowsExecutable, &image, &source)) {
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

/*
 * Windows 95's COMCTL32, a local copy only, has its resources in 24
 * languages, Arabic first: its hot key's "None" is the US English string.
 */
static void test_comctl32(void)
{
    static Image image;
    PeResourceSource source;

    if (!load_image(COMCTL32_PATH, PeImageLibrary, &image, &source)) {
        return;
    }

    expect_string(&source, 1026, "None");
}

/*
 * One type with one resource in the languages given, laid out by hand: root
 * at 0, the type's directory at 0x18, the languages' at 0x30, their data
 * entries from 0x80, each sized by its language plus one so that the one
 * found says which it is, and a named language's string at 0xF0, its data
 * entry at 0xC0.
 */
static uint8_t languages[0x100];

static void languages_put32(uint32_t offset, uint32_t value)
{
    memcpy(languages + offset, &value, sizeof(value));
}

static void languages_put16(uint32_t offset, uint16_t value)
{
    memcpy(languages + offset, &value, sizeof(value));
}

static void build_languages(bool with_named, const uint16_t *ids, uint32_t count)
{
    uint32_t entry = 0x30 + 16;

    memset(languages, 0, sizeof(languages));
    languages_put16(0x00 + 14, 1);
    languages_put32(0x10, 10);
    languages_put32(0x14, 0x80000000U | 0x18);
    languages_put16(0x18 + 14, 1);
    languages_put32(0x28, 1);
    languages_put32(0x2C, 0x80000000U | 0x30);
    languages_put16(0x30 + 12, with_named ? 1 : 0);
    languages_put16(0x30 + 14, (uint16_t) count);
    if (with_named) {
        languages_put32(entry, 0x80000000U | 0xF0);
        languages_put32(entry + 4, 0xC0);
        languages_put32(0xC0, 0x1000);
        languages_put32(0xC4, 0xFFFF);
        languages_put16(0xF0, 1);
        languages_put16(0xF2, 'X');
        entry += 8;
    }
    for (uint32_t i = 0; i < count; i++) {
        languages_put32(entry + 8 * i, ids[i]);
        languages_put32(entry + 8 * i + 4, 0x80 + 16 * i);
        languages_put32(0x80 + 16 * i, 0x1000);
        languages_put32(0x80 + 16 * i + 4, ids[i] + 1U);
    }
}

static bool languages_read(void *context, uint32_t rva, void *out, uint32_t size)
{
    (void) context;

    if (rva > sizeof(languages) || size > sizeof(languages) - rva) {
        return false;
    }

    memcpy(out, languages + rva, size);

    return true;
}

/* The language of the entry found, or 0xFFFFFFFF when none is. */
static uint32_t language_found(bool with_named, const uint16_t *ids, uint32_t count)
{
    PeResourceSource source = {languages_read, NULL, 0, sizeof(languages)};
    PeResourceName type = pe_resource_id(10);
    PeResourceName name = pe_resource_id(1);
    PeResourceData data;

    build_languages(with_named, ids, count);

    return pe_resource_find(&source, &type, &name, &data) == PeResourceFound ? data.size - 1
                                                                             : 0xFFFFFFFFU;
}

/*
 * Windows 95's order for a request of no language: neutral, the user's
 * default, the system's default, US English, English, then the first
 * numbered language; a language named by a string is never taken.
 */
static void test_languages(void)
{
    static const uint16_t arabic_us[] = {0x401, 0x409};
    static const uint16_t us_default[] = {0x409, 0x800};
    static const uint16_t english_user[] = {0x009, 0x400};
    static const uint16_t english_us[] = {0x009, 0x409};
    static const uint16_t french_british[] = {0x40C, 0x809};
    static const uint16_t neutral_us[] = {0x000, 0x409};
    static const uint16_t french[] = {0x40C};

    host_expect_u32("US English over Arabic", language_found(false, arabic_us, 2), 0x409);
    host_expect_u32("the system default over US English", language_found(false, us_default, 2),
                    0x800);
    host_expect_u32("the user default over English", language_found(false, english_user, 2), 0x400);
    host_expect_u32("US English over English", language_found(false, english_us, 2), 0x409);
    host_expect_u32("none wanted, the first", language_found(false, french_british, 2), 0x40C);
    host_expect_u32("neutral first", language_found(false, neutral_us, 2), 0x000);
    host_expect_u32("a named language is passed over", language_found(true, french, 1), 0x40C);
    host_expect_u32("a named language alone is no language", language_found(true, french, 0),
                    0xFFFFFFFFU);
}

/* The language of the entry a request for @p asked finds, or 0xFFFFFFFF when none is. */
static uint32_t language_asked(uint16_t asked, const uint16_t *ids, uint32_t count)
{
    PeResourceSource source = {languages_read, NULL, 0, sizeof(languages)};
    PeResourceName type = pe_resource_id(10);
    PeResourceName name = pe_resource_id(1);
    PeResourceData data;

    build_languages(false, ids, count);

    return pe_resource_find_language(&source, &type, &name, asked, &data) == PeResourceFound
               ? data.size - 1
               : 0xFFFFFFFFU;
}

/*
 * FindResourceExA's order (PROVISIONAL): the language asked for, its primary
 * language, then the list a request of no language takes; only a neutral
 * primary language goes on to the first numbered one.
 */
static void test_languages_asked(void)
{
    static const uint16_t arabic_us[] = {0x401, 0x409};
    static const uint16_t french_british[] = {0x40C, 0x809};
    static const uint16_t neutral_french[] = {0x00C, 0x401};
    static const uint16_t us_default[] = {0x409, 0x800};

    host_expect_u32("the language asked for over US English", language_asked(0x401, arabic_us, 2),
                    0x401);
    host_expect_u32("US English for a language it lacks", language_asked(0x407, arabic_us, 2),
                    0x409);
    host_expect_u32("the language asked for, the first of none wanted",
                    language_asked(0x809, french_british, 2), 0x809);
    host_expect_u32("no first numbered one for a language it lacks",
                    language_asked(0x407, french_british, 2), 0xFFFFFFFFU);
    host_expect_u32("the primary language for a sublanguage it lacks",
                    language_asked(0x80C, neutral_french, 2), 0x00C);
    host_expect_u32("a neutral request is FindResourceA's", language_asked(0, us_default, 2),
                    0x800);
    host_expect_u32("the system default asked for", language_asked(0x800, us_default, 2), 0x800);
    host_expect_u32("a neutral primary goes on to the first",
                    language_asked(0x400, french_british, 2), 0x40C);
}

/*
 * Q37ICON's icon groups read from its file, not loaded: the same groups, in
 * the directory's order, with the same bytes as its loaded image holds.
 */
static void test_file_source(void)
{
    static uint8_t raw[1 << 20];
    static Image image;
    PeResourceSource mapped;
    PeHeaders headers;
    FILE *file = fopen(Q37ICON_PATH, "rb");

    host_expect("Q37ICON.EXE opens", file != NULL);
    if (file == NULL) {
        return;
    }

    size_t size = fread(raw, 1, sizeof(raw), file);

    fclose(file);
    host_expect("Q37ICON.EXE loads",
                pe_validate(raw, (uint32_t) size, PeImageWindowsExecutable, &headers) == PeOk &&
                    load_image(Q37ICON_PATH, PeImageWindowsExecutable, &image, &mapped));

    PeResourceFile bytes = {raw, (uint32_t) size, &headers};
    PeResourceSource from_file = pe_resource_file_source(&bytes);
    PeResourceName groups = pe_resource_id(PE_RESOURCE_GROUP_ICON);
    uint32_t count = pe_resource_count(&from_file, &groups);

    host_expect("its icon groups are counted from the file",
                count >= 2 && count == pe_resource_count(&mapped, &groups));

    for (uint32_t index = 0; index < count; index++) {
        PeResourceName name;
        PeResourceData in_file;
        PeResourceData in_image;
        uint8_t file_bytes[64];
        uint8_t image_bytes[64];

        host_expect("each group is named in turn",
                    pe_resource_nth(&from_file, &groups, index, &name) == PeResourceFound);
        host_expect("  and found in both",
                    pe_resource_find(&from_file, &groups, &name, &in_file) == PeResourceFound &&
                        pe_resource_find(&mapped, &groups, &name, &in_image) == PeResourceFound &&
                        in_file.rva == in_image.rva && in_file.size == in_image.size &&
                        in_file.size <= sizeof(file_bytes));
        host_expect("  with the same bytes",
                    from_file.read(from_file.context, in_file.rva, file_bytes, in_file.size) &&
                        mapped.read(mapped.context, in_image.rva, image_bytes, in_image.size) &&
                        memcmp(file_bytes, image_bytes, in_file.size) == 0);
    }

    PeResourceName first;
    PeResourceName second;

    host_expect("the groups are named apart",
                pe_resource_nth(&from_file, &groups, 0, &first) == PeResourceFound &&
                    pe_resource_nth(&from_file, &groups, 1, &second) == PeResourceFound &&
                    (first.by_id != second.by_id || first.id != second.id ||
                     strcmp(first.name, second.name) != 0));

    PeResourceName past;

    host_expect("past the last there is none",
                pe_resource_nth(&from_file, &groups, count, &past) == PeResourceMissing);
    host_expect("an RVA past a section's file bytes is not read",
                !from_file.read(from_file.context, headers.size_of_image, raw, 4));
}

void test_pe_resource(void)
{
    test_q18res();
    test_calc();
    test_comctl32();
    test_broken();
    test_languages();
    test_languages_asked();
    test_file_source();
}
