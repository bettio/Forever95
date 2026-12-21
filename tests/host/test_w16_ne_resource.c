/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit module's resource table read as a file (ADR-515), against NE files
 * built here: numbered and named types and resources, the alignment shift,
 * the table's order, the pe_resource_ calls handing such a source on, and
 * tables and headers made to be wrong.
 */

#include "host_test.h"

#include <string.h>

#include "ne_resource.h"
#include "resource.h"

#define NE_AT 0x40U
#define TABLE_AT 0x80U
#define SHIFT 4U
#define SUN_AT 0x100U
#define SEVEN_AT 0x120U
#define CUSTOM_AT 0x140U
#define PICTURE_AT 0x160U
#define FILE_BYTES 0x200U

static uint8_t file[FILE_BYTES];
static uint32_t table_end;
/* Where each entry lies, from the file's start. */
static uint32_t sun_entry;
static uint32_t seven_entry;

static void put16(uint32_t at, uint32_t value)
{
    file[at] = (uint8_t) value;
    file[at + 1] = (uint8_t) (value >> 8);
}

static void put_type(uint32_t *at, uint16_t type, uint16_t count)
{
    put16(*at, type);
    put16(*at + 2, count);
    *at += 8;
}

static uint32_t put_entry(uint32_t *at, uint32_t data, uint32_t bytes, uint16_t id)
{
    uint32_t entry = *at;

    put16(entry, data >> SHIFT);
    put16(entry + 2, (bytes + (1U << SHIFT) - 1U) >> SHIFT);
    put16(entry + 6, id);
    *at += 12;

    return entry;
}

static void put_name(uint32_t *at, const char *name)
{
    file[(*at)++] = (uint8_t) strlen(name);
    memcpy(&file[*at], name, strlen(name));
    *at += (uint32_t) strlen(name);
}

/*
 * An NE file whose table holds two icon groups, the named SUN first and then
 * 7, a named type CUSTOM with resource 1, and icon 2; the names follow the
 * types, as a linker writes them.
 */
static void build(void)
{
    uint32_t at = TABLE_AT + 2;
    uint32_t names;
    uint32_t sun_name;
    uint32_t custom_name;

    memset(file, 0, sizeof(file));
    file[0] = 'M';
    file[1] = 'Z';
    put16(0x3C, NE_AT);
    file[NE_AT] = 'N';
    file[NE_AT + 1] = 'E';
    put16(TABLE_AT, SHIFT);

    put_type(&at, 0x800E, 2);
    sun_entry = put_entry(&at, SUN_AT, 0x20, 0);
    seven_entry = put_entry(&at, SEVEN_AT, 0x10, 0x8007);
    put_type(&at, 0, 1);
    uint32_t custom_type = at - 8;
    (void) put_entry(&at, CUSTOM_AT, 0x10, 0x8001);
    put_type(&at, 0x8003, 1);
    (void) put_entry(&at, PICTURE_AT, 0x28, 0x8002);
    put16(at, 0);
    at += 2;

    names = at;
    sun_name = names - TABLE_AT;
    put_name(&at, "SUN");
    custom_name = at - TABLE_AT;
    put_name(&at, "CUSTOM");
    file[at++] = 0;
    put16(sun_entry + 6, sun_name);
    put16(custom_type, custom_name);

    table_end = at;
    put16(NE_AT + 0x24, TABLE_AT - NE_AT);
    put16(NE_AT + 0x26, table_end - NE_AT);
}

static bool source_of(NeResourceFile *ne, uint32_t size, PeResourceSource *source)
{
    ne->bytes = file;
    ne->size = size;

    return ne_resource_file_source(ne, source);
}

static void test_table(void)
{
    NeResourceFile ne;
    PeResourceSource source;
    PeResourceName groups = pe_resource_id(14);
    PeResourceName icons = pe_resource_id(3);
    PeResourceName custom = pe_resource_named("custom");
    PeResourceName one = pe_resource_id(1);
    PeResourceName seven = pe_resource_id(7);
    PeResourceName sun = pe_resource_named("sun");
    PeResourceName name;
    PeResourceData data;

    build();
    host_expect("ne_resource: an NE file gives a source", source_of(&ne, FILE_BYTES, &source));
    host_expect("ne_resource: the source says it is an NE module's", ne_resource_is_ne(&source));
    host_expect_u32("ne_resource: the table lies where the header names it", source.directory_rva,
                    TABLE_AT);
    host_expect_u32("ne_resource: two icon groups", pe_resource_count(&source, &groups), 2);
    host_expect_u32("ne_resource: one icon", pe_resource_count(&source, &icons), 1);
    host_expect_u32("ne_resource: a named type counted", pe_resource_count(&source, &custom), 1);

    host_expect("ne_resource: the first group in the table's order is the named one",
                pe_resource_nth(&source, &groups, 0, &name) == PeResourceFound && !name.by_id);
    host_expect_string("ne_resource: its name", name.name, "SUN");
    host_expect("ne_resource: the second is 7",
                pe_resource_nth(&source, &groups, 1, &name) == PeResourceFound && name.by_id &&
                    name.id == 7);
    host_expect("ne_resource: nothing past the last",
                pe_resource_nth(&source, &groups, 2, &name) == PeResourceMissing);

    host_expect("ne_resource: a name found without regard to case",
                pe_resource_find(&source, &groups, &sun, &data) == PeResourceFound);
    host_expect_u32("ne_resource: its data at the offset times the alignment", data.rva, SUN_AT);
    host_expect_u32("ne_resource: its length in the alignment's units", data.size, 0x20);
    host_expect_u32("ne_resource: the entry itself", data.entry_rva, sun_entry);
    host_expect("ne_resource: a number found",
                pe_resource_find(&source, &groups, &seven, &data) == PeResourceFound &&
                    data.rva == SEVEN_AT && data.size == 0x10);
    host_expect("ne_resource: a language asked for is no matter",
                pe_resource_find_language(&source, &groups, &seven, 0x0409, &data) ==
                        PeResourceFound &&
                    data.rva == SEVEN_AT);
    host_expect("ne_resource: a named type's resource found",
                pe_resource_find(&source, &custom, &one, &data) == PeResourceFound &&
                    data.rva == CUSTOM_AT);
    host_expect("ne_resource: the entry read back",
                pe_resource_entry(&source, seven_entry, &data) == PeResourceFound &&
                    data.rva == SEVEN_AT && data.entry_rva == seven_entry);

    PeResourceName eight = pe_resource_id(8);
    PeResourceName bitmaps = pe_resource_id(2);
    PeResourceName moon = pe_resource_named("MOON");
    PeResourceName su = pe_resource_named("SU");
    uint32_t text_rva;
    uint16_t length;

    host_expect("ne_resource: a number it lacks is missing",
                pe_resource_find(&source, &groups, &eight, &data) == PeResourceMissing);
    host_expect("ne_resource: a name it lacks is missing",
                pe_resource_find(&source, &groups, &moon, &data) == PeResourceMissing);
    host_expect("ne_resource: a name's beginning is not the name",
                pe_resource_find(&source, &groups, &su, &data) == PeResourceMissing);
    host_expect("ne_resource: a number is never a name",
                pe_resource_find(&source, &custom, &sun, &data) == PeResourceMissing);
    host_expect("ne_resource: a type it lacks is missing",
                pe_resource_find(&source, &bitmaps, &seven, &data) == PeResourceMissing &&
                    pe_resource_count(&source, &bitmaps) == 0);
    host_expect("ne_resource: no strings are read from a 16-bit table",
                pe_resource_string(&source, 1, &text_rva, &length) == PeResourceMissing);
}

static void test_wrong(void)
{
    NeResourceFile ne;
    PeResourceSource source;
    PeResourceName groups = pe_resource_id(14);
    PeResourceName seven = pe_resource_id(7);
    PeResourceData data;

    build();
    file[NE_AT + 1] = 'X';
    host_expect("ne_resource: no NE signature, no source", !source_of(&ne, FILE_BYTES, &source));
    build();
    file[0] = 'X';
    host_expect("ne_resource: no MZ, no source", !source_of(&ne, FILE_BYTES, &source));
    build();
    put16(0x3C, FILE_BYTES - 0x20);
    host_expect("ne_resource: a header past the file's end, no source",
                !source_of(&ne, FILE_BYTES, &source));
    build();
    put16(0x3C, 0x20);
    host_expect("ne_resource: a header inside the DOS header, no source",
                !source_of(&ne, FILE_BYTES, &source));

    build();
    put16(NE_AT + 0x26, TABLE_AT - NE_AT);
    host_expect("ne_resource: a module with no resources gives an empty source",
                source_of(&ne, FILE_BYTES, &source) && pe_resource_count(&source, &groups) == 0 &&
                    pe_resource_find(&source, &groups, &seven, &data) == PeResourceMissing);

    build();
    put16(NE_AT + 0x26, TABLE_AT + 2 + 8 + 12 - NE_AT);
    host_expect("ne_resource: a type whose entries run past the table is broken, and counts none",
                source_of(&ne, FILE_BYTES, &source) &&
                    pe_resource_find(&source, &groups, &seven, &data) == PeResourceBroken &&
                    pe_resource_count(&source, &groups) == 0);

    build();
    put16(NE_AT + 0x26, TABLE_AT + 2 + 8 + 24 - NE_AT);
    host_expect("ne_resource: a table with no end stops at its last byte",
                source_of(&ne, FILE_BYTES, &source) && pe_resource_count(&source, &groups) == 2 &&
                    pe_resource_find(&source, &seven, &seven, &data) == PeResourceBroken);

    build();
    put16(TABLE_AT, 17);
    host_expect("ne_resource: a shift that would carry an offset out of 32 bits is broken",
                source_of(&ne, FILE_BYTES, &source) &&
                    pe_resource_find(&source, &groups, &seven, &data) == PeResourceBroken);

    build();
    host_expect("ne_resource: an entry outside the table is broken",
                source_of(&ne, FILE_BYTES, &source) &&
                    pe_resource_entry(&source, table_end, &data) == PeResourceBroken);
}

void test_w16_ne_resource(void)
{
    test_table();
    test_wrong();
}
