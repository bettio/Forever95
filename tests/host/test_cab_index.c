/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cab.h"
#include "cab_index.h"
#include "components.h"
#include "sha256.h"

#define CABINET_ROOM 1024
/* A header that says more bytes than there are: only its list is here. */
#define CLAIMED_SIZE 100000U
#define NO_FOLDER 0xFFFFU

typedef struct
{
    const char *name;
    uint16_t folder;
    uint32_t offset;
    uint32_t size;
} TestFile;

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static uint32_t put_name(uint8_t *at, const char *name)
{
    uint32_t length = (uint32_t) strlen(name) + 1;

    memcpy(at, name, length);

    return length;
}

/* A cabinet's header, folders and files' list, with no data blocks: what the index reads. */
static uint32_t make_header(uint8_t *out, uint16_t folders, const TestFile *files, uint16_t count,
                            const char *previous, const char *next)
{
    uint32_t at = 36;
    uint32_t flags = (previous != NULL ? 1U : 0U) | (next != NULL ? 2U : 0U);

    memset(out, 0, CABINET_ROOM);
    memcpy(out, "MSCF", 4);
    put32(out + 8, CLAIMED_SIZE);
    out[24] = 3;
    out[25] = 1;
    put16(out + 26, folders);
    put16(out + 28, count);
    put16(out + 30, flags);
    if (previous != NULL) {
        at += put_name(out + at, previous);
        at += put_name(out + at, "DISK");
    }
    if (next != NULL) {
        at += put_name(out + at, next);
        at += put_name(out + at, "DISK");
    }
    at += folders * 8U;
    put32(out + 16, at);
    for (uint16_t i = 0; i < count; i++) {
        put32(out + at, files[i].size);
        put32(out + at + 4, files[i].offset);
        put16(out + at + 8, files[i].folder);
        at += 16 + put_name(out + at + 16, files[i].name);
    }

    return at;
}

static const TestFile first_files[] = {
    {"ONE.TXT", 0, 0, 10},
    {"TWO.TXT", 1, 0, 5},
    {"SPAN.DLL", CAB_FOLDER_TO_NEXT, 5, 100},
};
static const TestFile second_files[] = {
    {"SPAN.DLL", CAB_FOLDER_FROM_PREVIOUS, 5, 100},
    {"THREE.TXT", 1, 0, 3},
    {"PASSING.DAT", CAB_FOLDER_BOTH, 0, 9},
};

static void check_header_only(void)
{
    static uint8_t bytes[CABINET_ROOM];
    uint32_t size = make_header(bytes, 2, first_files, 3, NULL, "TWO.CAB");
    CabCabinet cabinet;
    CabFile file;
    uint32_t cursor = 0;

    host_expect("header.whole_refused", cab_open(bytes, size, &cabinet) == CabTruncated);
    host_expect("header.list_read", cab_open_header(bytes, size, &cabinet) == CabOk);
    host_expect_string("header.next", cabinet.next, "TWO.CAB");
    host_expect("header.first_file", cab_file(&cabinet, &cursor, &file) == CabOk);
    host_expect_string("header.first_name", file.name, "ONE.TXT");
    host_expect("header.cut_list", cab_open_header(bytes, 40, &cabinet) == CabTruncated);
}

static void check_index(void)
{
    static uint8_t first[CABINET_ROOM];
    static uint8_t second[CABINET_ROOM];
    static CabIndexEntry room[8];
    CabCabinet a;
    CabCabinet b;
    CabIndex index;
    const CabIndexEntry *found;

    host_expect("index.open_first",
                cab_open_header(first, make_header(first, 2, first_files, 3, NULL, "TWO.CAB"),
                                &a) == CabOk);
    host_expect("index.open_second",
                cab_open_header(second,
                                make_header(second, 2, second_files, 3, "ONE.CAB", "THREE.CAB"),
                                &b) == CabOk);
    cab_index_start(&index, room, 8);
    host_expect("index.add_first", cab_index_add(&index, &a, 7) == CabOk);
    host_expect("index.add_second", cab_index_add(&index, &b, 8) == CabOk);
    host_expect_u32("index.count", index.count, 4);

    found = cab_index_find(&index, "span.dll");
    host_expect("index.span_found", found != NULL);
    if (found != NULL) {
        host_expect_u32("index.span_cabinet", found->cabinet, 7);
        host_expect_u32("index.span_last_folder", found->folder, 1);
        host_expect_u32("index.span_offset", found->offset, 5);
    }
    found = cab_index_find(&index, "Three.Txt");
    host_expect("index.case", found != NULL && found->cabinet == 8 && found->folder == 1);
    host_expect("index.passing_skipped", cab_index_find(&index, "PASSING.DAT") == NULL);
    host_expect("index.missing", cab_index_find(&index, "FOUR.TXT") == NULL);

    cab_index_start(&index, room, 2);
    (void) cab_index_add(&index, &a, 0);
    host_expect("index.overrun", index.overrun && index.count == 2);
}

static void check_order(void)
{
    static const CabIndexEntry three = {"THREE.TXT", 1, 1, 0, 3};
    static const CabIndexEntry span = {"SPAN.DLL", 0, 1, 5, 100};
    static const CabIndexEntry one = {"ONE.TXT", 0, 0, 0, 10};
    static const CabIndexEntry two = {"TWO.TXT", 0, 1, 0, 5};
    const CabIndexEntry *files[] = {&three, &span, &one, &two};

    cab_index_order(files, 4);
    host_expect("order.by_cabinet_folder_offset",
                files[0] == &one && files[1] == &two && files[2] == &span && files[3] == &three);
}

/*
 * Windows 95's own cabinets, where the machine has them (tools/win95-cabinets.sh
 * --cd, local only): every one indexed from its first bytes, Calculator taken
 * from where the index says, held to the copy the tree pins, and every file of
 * Setup's components there, of the size their table says, but for those a
 * component does without, which came with programs.
 */
#ifdef FOREVER95_LOCAL_DIR
#define INDEX_STRINGIFY_VALUE(value) #value
#define INDEX_STRINGIFY(value) INDEX_STRINGIFY_VALUE(value)
#define WIN95_CD INDEX_STRINGIFY(FOREVER95_LOCAL_DIR) "/f95/win95cd/WIN95/"
#define HEADER_READ 0x10000U
#define CABINETS_MOST 64
#define CALC_SHA256 "b064b0ac430264eff7b79b91e743bcd36d7b3707857f5bcdc4db146911dd0e28"

static char cabinet_names[CABINETS_MOST][16];

static uint8_t *read_file(const char *name, uint32_t most, uint32_t *size)
{
    char path[512];
    FILE *file;
    uint8_t *data = malloc(most);

    snprintf(path, sizeof(path), "%s%s", WIN95_CD, name);
    file = fopen(path, "rb");
    if (file == NULL || data == NULL) {
        free(data);
        if (file != NULL) {
            fclose(file);
        }
        return NULL;
    }
    *size = (uint32_t) fread(data, 1, most, file);
    fclose(file);

    return data;
}

/* A cabinet's name as its neighbour gives it, in the capitals mcopy left it in. */
static bool open_next(void *context, const char *name, CabCabinet *out)
{
    char upper[16];
    uint32_t size = 0;
    uint8_t *data;
    uint32_t i = 0;

    (void) context;
    for (; name[i] != '\0' && i + 1 < sizeof(upper); i++) {
        upper[i] = (char) (name[i] >= 'a' && name[i] <= 'z' ? name[i] - 'a' + 'A' : name[i]);
    }
    upper[i] = '\0';
    data = read_file(upper, 4U << 20, &size);

    return data != NULL && cab_open(data, size, out) == CabOk;
}

static bool take_digest(const CabIndexEntry *entry, char hex[SHA256_HEX_SIZE])
{
    static uint8_t window[1U << 21];
    static uint8_t block[CAB_BLOCK_SIZE];
    static CabStream stream;
    static CabDecoder decoder;
    CabCabinet cabinet;
    Sha256 hash;
    uint8_t digest[SHA256_DIGEST_SIZE];
    uint32_t at = 0;
    uint32_t size = 0;
    uint8_t *data = read_file(cabinet_names[entry->cabinet], 4U << 20, &size);

    if (data == NULL || cab_open(data, size, &cabinet) != CabOk ||
        cab_stream_start(&stream, &cabinet, entry->folder, &decoder, window, sizeof(window)) !=
            CabOk) {
        return false;
    }
    sha256_init(&hash);
    while (at < entry->offset + entry->size) {
        uint32_t made = 0;

        if (cab_stream_next(&stream, open_next, NULL, block, &made) != CabOk || made == 0) {
            return false;
        }
        for (uint32_t i = 0; i < made; i++) {
            if (at + i >= entry->offset && at + i < entry->offset + entry->size) {
                sha256_update(&hash, block + i, 1);
            }
        }
        at += made;
    }
    sha256_final(&hash, digest);
    sha256_to_hex(digest, hex);

    return true;
}

static void check_windows_95(void)
{
    static CabIndexEntry room[4096];
    static const char *const set[] = {"MINI.CAB", "PRECOPY1.CAB", "PRECOPY2.CAB"};
    CabIndex index;
    uint32_t cabinets = 0;
    char hex[SHA256_HEX_SIZE];
    const CabIndexEntry *found;
    FILE *probe = fopen(WIN95_CD "WIN95_02.CAB", "rb");

    if (probe == NULL) {
        return;
    }
    fclose(probe);
    for (uint32_t i = 0; i < 3; i++) {
        snprintf(cabinet_names[cabinets++], sizeof(cabinet_names[0]), "%s", set[i]);
    }
    for (uint32_t number = 2; number <= 28; number++) {
        snprintf(cabinet_names[cabinets++], sizeof(cabinet_names[0]), "WIN95_%02u.CAB", number);
    }
    cab_index_start(&index, room, 4096);
    for (uint32_t i = 0; i < cabinets; i++) {
        uint32_t size = 0;
        uint8_t *head = read_file(cabinet_names[i], HEADER_READ, &size);
        CabCabinet cabinet;

        host_expect("win95.header", head != NULL &&
                                        cab_open_header(head, size, &cabinet) == CabOk &&
                                        cab_index_add(&index, &cabinet, i) == CabOk);
    }
    host_expect("win95.room", !index.overrun);

    found = cab_index_find(&index, "CALC.EXE");
    host_expect("win95.calc", found != NULL);
    if (found != NULL) {
        host_expect_string("win95.calc_cabinet", cabinet_names[found->cabinet], "WIN95_03.CAB");
        host_expect_u32("win95.calc_size", found->size, 59392);
        host_expect("win95.calc_taken", take_digest(found, hex));
        host_expect_string("win95.calc_bytes", hex, CALC_SHA256);
    }
    found = cab_index_find(&index, "mfc30.dll");
    host_expect("win95.mfc30_starts_in_02",
                found != NULL && strcmp(cabinet_names[found->cabinet], "WIN95_02.CAB") == 0);
    for (uint32_t i = 0; i < setup_components_len; i++) {
        const SetupComponent *component = &setup_components[i];

        for (uint32_t file = 0; file < component->files_len; file++) {
            bool optional = setup_components_optional(component, file);

            found = cab_index_find(&index, component->files[file].name);
            host_expect_u32(component->files[file].name, found != NULL ? found->size : 0,
                            optional ? 0 : component->files[file].bytes);
        }
    }
}
#endif

void test_cab_index(void)
{
    check_header_only();
    check_index();
    check_order();
#ifdef FOREVER95_LOCAL_DIR
    check_windows_95();
#endif
}
