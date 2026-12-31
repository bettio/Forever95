/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_global.h"
#include "w16_load.h"
#include "w16_ne.h"
#include "w16_ne_image.h"

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static Vm vm;
static uint8_t file[8192];
static W16Ne ne;
static uint8_t code[0x100];
static const uint8_t data[] = {'D', 'G', 'R', 'O', 'U', 'P'};

/* The resolver's answers: KERNEL.91 and USER's MESSAGEBOX far, KERNEL.178 a constant. */
static bool resolve(void *context, const char *module, uint32_t module_length, uint16_t ordinal,
                    const char *name, uint32_t name_length, W16Target *out)
{
    (void) context;
    out->constant = false;
    if (module_length == 6 && memcmp(module, "KERNEL", 6) == 0 && ordinal == 91) {
        out->selector = 0x1234;
        out->offset = 0x0008;
        return true;
    }
    if (module_length == 6 && memcmp(module, "KERNEL", 6) == 0 && ordinal == 178) {
        out->constant = true;
        out->value = 0x2C29;
        return true;
    }
    if (module_length == 4 && memcmp(module, "USER", 4) == 0 && ordinal == 0 && name_length == 10 &&
        memcmp(name, "MESSAGEBOX", 10) == 0) {
        out->selector = 0x1234;
        out->offset = 0x0010;
        return true;
    }

    return false;
}

static const W16Imports imports = {resolve, NULL};
static W16NeRelocation relocations[10];

static void put16(uint32_t at, uint16_t value)
{
    code[at] = (uint8_t) (value & 0xFFU);
    code[at + 1] = (uint8_t) (value >> 8);
}

/* A program's code with a site for each kind of relocation, and four prologs. */
static uint32_t module(bool library, bool with_missing)
{
    NeImageSpec spec;
    uint16_t count = 0;

    memset(code, 0x90, sizeof(code));
    put16(0x10, 0x0020); /* a chain: 10h, then 20h */
    put16(0x12, 0x0000);
    put16(0x20, 0xFFFF);
    put16(0x22, 0x0000);
    put16(0x30, 0xFFFF);
    put16(0x40, 0xFFFF);
    put16(0x44, 0xFFFF);
    put16(0x48, 0x0005); /* additive: 5 plus the target */
    put16(0x50, 0xFFFF);
    put16(0x52, 0x0000);
    code[0x60] = 0x9B;
    code[0x61] = 0xDB;
    code[0x62] = 0x90;
    code[0x63] = 0x9B;
    put16(0x68, 0xFFFF);
    memcpy(&code[0x70], "\x1E\x58\x90", 3);
    memcpy(&code[0x74], "\x8C\xD8\x90", 3);
    memcpy(&code[0x78], "\x8C\xD0\x90", 3);
    memcpy(&code[0x7C], "\x1E\x58\x90", 3);

    relocations[count++] =
        (W16NeRelocation) {W16_NE_SOURCE_FAR, W16_NE_TARGET_ORDINAL, 0x10, 1, 91};
    relocations[count++] =
        (W16NeRelocation) {W16_NE_SOURCE_OFFSET, W16_NE_TARGET_ORDINAL, 0x30, 1, 178};
    relocations[count++] =
        (W16NeRelocation) {W16_NE_SOURCE_SEGMENT, W16_NE_TARGET_INTERNAL, 0x40, 2, 0};
    relocations[count++] =
        (W16NeRelocation) {W16_NE_SOURCE_OFFSET, W16_NE_TARGET_INTERNAL, 0x44, 0xFF, 2};
    relocations[count++] = (W16NeRelocation) {
        W16_NE_SOURCE_OFFSET, W16_NE_TARGET_INTERNAL | W16_NE_ADDITIVE, 0x48, 1, 0x100};
    relocations[count++] =
        (W16NeRelocation) {W16_NE_SOURCE_LOBYTE, W16_NE_TARGET_INTERNAL, 0x4C, 1, 0x1234};
    relocations[count++] = (W16NeRelocation) {W16_NE_SOURCE_FAR, W16_NE_TARGET_NAME, 0x50, 2, 0};
    relocations[count++] = (W16NeRelocation) {0, W16_NE_TARGET_OSFIXUP, 0x60, 5, 0};
    relocations[count++] = (W16NeRelocation) {0, W16_NE_TARGET_OSFIXUP, 0x62, 6, 0};
    if (with_missing) {
        relocations[count++] =
            (W16NeRelocation) {W16_NE_SOURCE_FAR, W16_NE_TARGET_ORDINAL, 0x68, 3, 1};
    }

    memset(&spec, 0, sizeof(spec));
    spec.name = library ? "W16LIB" : "W16PROG";
    spec.flags = library ? (W16_NE_LIBRARY | W16_NE_SINGLE_DATA) : W16_NE_MULTIPLE_DATA;
    spec.autodata = 2;
    spec.heap = 0x1000;
    spec.stack = library ? 0 : 0x4000;
    spec.cs = 1;
    spec.ss = library ? 0 : 2;
    spec.segments[0] = (NeImageSegment) {
        W16_NE_SEGMENT_MOVEABLE, code, sizeof(code), sizeof(code), relocations, count};
    spec.segments[1] = (NeImageSegment) {W16_NE_SEGMENT_DATA, data, sizeof(data), 0x260, NULL, 0};
    spec.segment_count = 2;
    spec.modules[0] = "KERNEL";
    spec.modules[1] = "USER";
    spec.modules[2] = "COMMDLG";
    spec.module_count = 3;
    spec.imported[0] = "MESSAGEBOX";
    spec.imported_count = 1;
    relocations[6].target2 = ne_image_imported_offset(&spec, 0);
    spec.entries[0] = (NeImageEntry) {1, 1, W16_NE_ENTRY_EXPORTED, 0x70, "PROC1"};
    spec.entries[1] = (NeImageEntry) {2, 1, W16_NE_ENTRY_EXPORTED, 0x74, "PROC2"};
    spec.entries[2] = (NeImageEntry) {3, 1, W16_NE_ENTRY_EXPORTED, 0x78, "SMART"};
    spec.entries[3] = (NeImageEntry) {4, 1, 0, 0x7C, NULL};
    spec.entry_count = 4;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    w16_global_start(&global, &vm);

    uint32_t size = ne_image_build(&spec, file, sizeof(file));

    return size != 0 && w16_ne_read(file, size, &ne) == W16NeOk ? size : 0;
}

static uint16_t word_at(uint16_t selector, uint16_t offset)
{
    uint16_t value = 0;

    (void) cpu_read16(&vm, selector, offset, &value);

    return value;
}

static bool bytes_at(uint16_t selector, uint16_t offset, const char *expected, uint32_t size)
{
    uint8_t read[8];

    return cpu_read(&vm, selector, offset, read, size) && memcmp(read, expected, size) == 0;
}

static void test_program(void)
{
    W16Loaded loaded;

    host_expect("a program", module(false, false) != 0);
    host_expect("loaded", w16_load(&global, &ne, &imports, &loaded) == W16LoadOk);

    uint16_t text = loaded.selectors[0];

    host_expect_u32("DGROUP's selector", loaded.dgroup, loaded.selectors[1]);
    host_expect_u32("DGROUP as W1's: 260h, 4000h, 1000h",
                    w16_global_size(&global, loaded.handles[1]), 0x5280);
    host_expect_u32("its heap from 4280h", loaded.heap_start, 0x4280);
    host_expect_u32("to 527Fh", loaded.heap_end, 0x527F);
    host_expect_u32("the stack's top 4260h", loaded.stack_top, 0x4260);
    host_expect("its data", bytes_at(loaded.dgroup, 0, "DGROUP", 6));
    host_expect_u32("the code's segment its size", w16_global_size(&global, loaded.handles[0]),
                    0x100);

    host_expect_u32("the chain's first site: offset", word_at(text, 0x10), 0x0008);
    host_expect_u32("and selector", word_at(text, 0x12), 0x1234);
    host_expect_u32("its second site too", word_at(text, 0x20), 0x0008);
    host_expect_u32("selector", word_at(text, 0x22), 0x1234);
    host_expect_u32("a constant written", word_at(text, 0x30), 0x2C29);
    host_expect_u32("DGROUP's selector written", word_at(text, 0x40), loaded.dgroup);
    host_expect_u32("a moveable entry's offset", word_at(text, 0x44), 0x0074);
    host_expect_u32("an additive one added", word_at(text, 0x48), 0x0105);
    host_expect_u32("a low byte", word_at(text, 0x4C) & 0xFFU, 0x34);
    host_expect_u32("an import by name", word_at(text, 0x50), 0x0010);
    host_expect("the wait before ESC 3 a NOP", bytes_at(text, 0x60, "\x90\xDB", 2));
    host_expect("a wait of its own INT 3Dh", bytes_at(text, 0x62, "\xCD\x3D", 2));

    host_expect("PUSH DS; POP AX; NOP made NOPs", bytes_at(text, 0x70, "\x90\x90\x90", 3));
    host_expect("MOV AX,DS; NOP too", bytes_at(text, 0x74, "\x90\x90\x90", 3));
    host_expect("MOV AX,SS left", bytes_at(text, 0x78, "\x8C\xD0\x90", 3));
    host_expect("an entry not exported left", bytes_at(text, 0x7C, "\x1E\x58\x90", 3));

    W16Target target;

    host_expect("entry 2", w16_load_entry(&ne, &loaded, 2, &target));
    host_expect("at its segment's selector",
                !target.constant && target.selector == text && target.offset == 0x74);
    host_expect("its database the NE header", bytes_at(loaded.module, 0, "NE", 2));
    host_expect("hModule a selector, not a handle", (loaded.module & 1U) != 0);
    w16_unload(&global, &ne, &loaded);
    host_expect("its segments freed", w16_global_block(&global, loaded.handles[0]) == NULL &&
                                          w16_global_block(&global, loaded.handles[1]) == NULL);
    host_expect("its database freed", w16_global_block(&global, loaded.module) == NULL);
}

static void test_library(void)
{
    W16Loaded loaded;

    host_expect("a library", module(true, false) != 0);
    host_expect("loaded", w16_load(&global, &ne, &imports, &loaded) == W16LoadOk);

    char expected[3] = {(char) 0xB8, (char) (loaded.dgroup & 0xFFU), (char) (loaded.dgroup >> 8)};

    host_expect("its prolog loads DGROUP", bytes_at(loaded.selectors[0], 0x70, expected, 3));
    host_expect("the other kind too", bytes_at(loaded.selectors[0], 0x74, expected, 3));
}

/* A library with no DGROUP to name: its prologs stay as they were written. */
static void test_library_without_data(void)
{
    W16Loaded loaded;

    host_expect("a library", module(true, false) != 0);
    ne.autodata = 0;
    host_expect("loaded", w16_load(&global, &ne, &imports, &loaded) == W16LoadOk);
    host_expect_u32("no DGROUP", loaded.dgroup, 0);
    host_expect("its prolog as it was", bytes_at(loaded.selectors[0], 0x70, "\x1E\x58\x90", 3));
    host_expect("the other kind too", bytes_at(loaded.selectors[0], 0x74, "\x8C\xD8\x90", 3));
}

static void test_missing(void)
{
    W16Loaded loaded;

    host_expect("a program with an import from nowhere", module(false, true) != 0);
    host_expect("its load says so", w16_load(&global, &ne, &imports, &loaded) == W16LoadNoImport);
    host_expect_u32("one", loaded.unresolved, 1);
}

/*
 * A data segment kept as pieces: "ab" three times, "c" once, a piece of
 * nothing, 0x55 four times; and pieces that would run out of the file or past
 * the segment's size.
 */
static void test_iterated(void)
{
    static const uint8_t pieces[] = {3,   0, 2, 0, 'a', 'b', 1, 0, 1, 0,
                                     'c', 9, 0, 0, 0,   4,   0, 1, 0, 0x55};
    uint8_t *segment;
    W16Loaded loaded;

    host_expect("a program", module(false, false) != 0);
    segment = &file[ne.segments[1].offset];
    memcpy(segment, pieces, sizeof(pieces));
    ne.segments[1].flags |= W16_NE_SEGMENT_ITERATED;
    ne.segments[1].length = sizeof(pieces);
    host_expect("loaded", w16_load(&global, &ne, &imports, &loaded) == W16LoadOk);
    host_expect("each piece as often as it says",
                bytes_at(loaded.dgroup, 0, "abababcU", 8) &&
                    bytes_at(loaded.dgroup, 8, "UUU\0\0\0\0\0", 8));
    w16_unload(&global, &ne, &loaded);

    segment[2] = 200;
    host_expect("a piece longer than the file has",
                w16_load(&global, &ne, &imports, &loaded) != W16LoadOk);
    segment[2] = 2;
    segment[1] = 2;
    host_expect("pieces for more than the segment",
                w16_load(&global, &ne, &imports, &loaded) != W16LoadOk);
}

void test_w16_load(void)
{
    test_iterated();
    test_program();
    test_library();
    test_library_without_data();
    test_missing();
}
