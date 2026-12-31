/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "w16_ne.h"
#include "w16_ne_image.h"

static uint8_t file[8192];
static W16Ne ne;

static const uint8_t code[] = {0xB8, 0x00, 0x4C, 0xCD, 0x21, 0x90, 0x90, 0x90,
                               0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00};
static const uint8_t data[] = {'D', 'A', 'T', 'A'};
static const uint8_t icon[] = {1, 2, 3, 4, 5};
static W16NeRelocation relocations[] = {
    {W16_NE_SOURCE_FAR, W16_NE_TARGET_ORDINAL, 0x0008, 1, 91},
    {W16_NE_SOURCE_FAR, W16_NE_TARGET_NAME, 0x000C, 2, 0},
};

/* A program much as a linker lays one out: code with its imports, DGROUP, entries, a resource. */
static uint32_t program(NeImageSpec *spec)
{
    memset(spec, 0, sizeof(*spec));
    spec->name = "W16TEST";
    spec->flags = W16_NE_MULTIPLE_DATA;
    spec->autodata = 2;
    spec->heap = 0x1000;
    spec->stack = 0x4000;
    spec->cs = 1;
    spec->ip = 0;
    spec->ss = 2;
    spec->sp = 0;
    spec->segments[0] = (NeImageSegment) {
        W16_NE_SEGMENT_MOVEABLE, code, sizeof(code), sizeof(code), relocations, 2};
    spec->segments[1] = (NeImageSegment) {W16_NE_SEGMENT_DATA, data, sizeof(data), 0x260, NULL, 0};
    spec->segment_count = 2;
    spec->modules[0] = "KERNEL";
    spec->modules[1] = "USER";
    spec->module_count = 2;
    spec->imported[0] = "MESSAGEBOX";
    spec->imported_count = 1;
    relocations[1].target2 = ne_image_imported_offset(spec, 0);
    spec->entries[0] = (NeImageEntry) {1, 1, W16_NE_ENTRY_EXPORTED, 0x0004, "WNDPROC"};
    spec->entries[1] = (NeImageEntry) {3, 2, 0, 0x0010, NULL};
    spec->entries[2] = (NeImageEntry) {4, W16_NE_ENTRY_CONSTANT, 0, 0x2C29, "__FLAGS"};
    spec->entry_count = 3;
    spec->resources[0] = (NeImageResource) {0x8003, 0x8007, icon, sizeof(icon)};
    spec->resource_count = 1;

    return ne_image_build(spec, file, sizeof(file));
}

static bool names(const char *text, uint32_t length, const char *expected)
{
    return length == strlen(expected) && memcmp(text, expected, length) == 0;
}

static void ne_header(void)
{
    NeImageSpec spec;
    uint32_t size = program(&spec);
    const char *text = NULL;
    uint32_t length = 0;

    host_expect("built", size != 0);
    host_expect("read", w16_ne_read(file, size, &ne) == W16NeOk);
    host_expect_u32("two segments", ne.segment_count, 2);
    host_expect_u32("DGROUP the second", ne.autodata, 2);
    host_expect_u32("its stack", ne.stack, 0x4000);
    host_expect_u32("its heap", ne.heap, 0x1000);
    host_expect_u32("CS:IP's segment", ne.cs, 1);
    host_expect_u32("marked 3.10", ne.expected_version, 0x030A);
    host_expect("its name",
                w16_ne_module_name(&ne, &text, &length) && names(text, length, "W16TEST"));
    host_expect_u32("the code's bytes", ne.segments[0].length, sizeof(code));
    host_expect("the code at its offset",
                memcmp(&file[ne.segments[0].offset], code, sizeof(code)) == 0);
    host_expect_u32("DGROUP's size in memory", ne.segments[1].minalloc, 0x260);
    host_expect("moveable code", (ne.segments[0].flags & W16_NE_SEGMENT_MOVEABLE) != 0);
}

static void ne_imports(void)
{
    const char *text = NULL;
    uint32_t length = 0;
    W16NeRelocation relocation;

    host_expect("module 1",
                w16_ne_import_module(&ne, 1, &text, &length) && names(text, length, "KERNEL"));
    host_expect("module 2",
                w16_ne_import_module(&ne, 2, &text, &length) && names(text, length, "USER"));
    host_expect("no module 3", !w16_ne_import_module(&ne, 3, &text, &length));
    host_expect("no module 0", !w16_ne_import_module(&ne, 0, &text, &length));
    host_expect_u32("two relocations", w16_ne_relocation_count(&ne, 1), 2);
    host_expect_u32("none in DGROUP", w16_ne_relocation_count(&ne, 2), 0);
    host_expect("the first", w16_ne_relocation(&ne, 1, 0, &relocation));
    host_expect_u32("a far address", relocation.source, W16_NE_SOURCE_FAR);
    host_expect_u32("by ordinal", relocation.flags, W16_NE_TARGET_ORDINAL);
    host_expect_u32("at 8", relocation.offset, 0x0008);
    host_expect_u32("KERNEL.91", relocation.target2, 91);
    host_expect("the second", w16_ne_relocation(&ne, 1, 1, &relocation));
    host_expect("by name", relocation.flags == W16_NE_TARGET_NAME);
    host_expect("MESSAGEBOX", w16_ne_imported_name(&ne, relocation.target2, &text, &length) &&
                                  names(text, length, "MESSAGEBOX"));
    host_expect("no third", !w16_ne_relocation(&ne, 1, 2, &relocation));
}

static void ne_entries(void)
{
    W16NeEntry entry;

    host_expect("entry 1", w16_ne_entry(&ne, 1, &entry));
    host_expect_u32("in the moveable code", entry.segment, 1);
    host_expect_u32("at 4", entry.offset, 0x0004);
    host_expect_u32("exported", entry.flags, W16_NE_ENTRY_EXPORTED);
    host_expect("no entry 2", !w16_ne_entry(&ne, 2, &entry));
    host_expect("entry 3",
                w16_ne_entry(&ne, 3, &entry) && entry.segment == 2 && entry.offset == 0x10);
    host_expect("entry 4, a constant", w16_ne_entry(&ne, 4, &entry) &&
                                           entry.segment == W16_NE_ENTRY_CONSTANT &&
                                           entry.offset == 0x2C29);
    host_expect("none past the table", !w16_ne_entry(&ne, 5, &entry));
    host_expect("none at 0", !w16_ne_entry(&ne, 0, &entry));
    host_expect_u32("WNDPROC is 1", w16_ne_ordinal_named(&ne, "WndProc", 7), 1);
    host_expect_u32("__FLAGS is 4", w16_ne_ordinal_named(&ne, "__FLAGS", 7), 4);
    host_expect_u32("the module's own name is none", w16_ne_ordinal_named(&ne, "W16TEST", 7), 0);
    host_expect_u32("a prefix is none", w16_ne_ordinal_named(&ne, "WNDPRO", 6), 0);
}

static void ne_resources(void)
{
    W16NeResource resource;

    host_expect("the icon", w16_ne_resource(&ne, 0x8003, NULL, 0, 0x8007, NULL, 0, &resource));
    host_expect("its bytes", resource.whole && resource.length >= sizeof(icon) &&
                                 memcmp(&file[resource.offset], icon, sizeof(icon)) == 0);
    host_expect("no other id", !w16_ne_resource(&ne, 0x8003, NULL, 0, 0x8008, NULL, 0, &resource));
    host_expect("no other type",
                !w16_ne_resource(&ne, 0x8006, NULL, 0, 0x8007, NULL, 0, &resource));
}

/* A file that lies about itself is refused before anything follows it. */
static void ne_refused(void)
{
    NeImageSpec spec;
    uint32_t size = program(&spec);

    host_expect("too short", w16_ne_read(file, 0x20, &ne) == W16NeNoMz);
    file[ne.header] = 'P';
    host_expect("no NE", w16_ne_read(file, size, &ne) == W16NeNoNe);

    size = program(&spec);
    file[0x40 + 0x36] = 1;
    host_expect("OS/2's", w16_ne_read(file, size, &ne) == W16NeNotWindows);

    size = program(&spec);
    file[0x40 + 0x0D] |= 0x08;
    host_expect("one that loads itself", w16_ne_read(file, size, &ne) == W16NeLoadsItself);

    size = program(&spec);
    host_expect("cut before its segments",
                w16_ne_read(file, ne.segments[1].offset, &ne) != W16NeOk);

    size = program(&spec);
    file[0x40 + 0x1C] = 0xFF;
    host_expect("a segment table past the file", w16_ne_read(file, size, &ne) == W16NeBadTable);

    size = program(&spec);
    (void) w16_ne_read(file, size, &ne);
    file[ne.segments[0].offset + ne.segments[0].length] = 0xFF;
    file[ne.segments[0].offset + ne.segments[0].length + 1U] = 0x7F;
    host_expect("relocations past the file", w16_ne_read(file, size, &ne) == W16NeBadSegment);

    size = program(&spec);
    file[0x3C] = 0xF0;
    file[0x3D] = 0xFF;
    host_expect("a header past the file", w16_ne_read(file, size, &ne) == W16NeTruncated);
}

void test_w16_ne(void)
{
    ne_header();
    ne_imports();
    ne_entries();
    ne_resources();
    ne_refused();
}
