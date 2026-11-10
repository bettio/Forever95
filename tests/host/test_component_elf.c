/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "component_elf.h"

#define IMAGE_SIZE 0x4000U
#define TEXT 0x00400000U
#define DATA 0x00402000U

#define LOAD 1U
#define DYNAMIC 2U
#define INTERP 3U
#define NOTE 4U
#define TLS 7U
#define GNU_STACK 0x6474E551U

#define FLAG_X 1U
#define FLAG_W 2U
#define FLAG_R 4U

typedef struct
{
    uint32_t type;
    uint32_t offset;
    uint32_t address;
    uint32_t file_size;
    uint32_t memory_size;
    uint32_t flags;
} TestSegment;

static uint8_t image[IMAGE_SIZE];

static void put_u16(size_t offset, uint16_t value)
{
    memcpy(image + offset, &value, sizeof(value));
}

static void put_u32(size_t offset, uint32_t value)
{
    memcpy(image + offset, &value, sizeof(value));
}

/* An image as component.ld lays one out: headers, then each segment's bytes on a page. */
static void build(const TestSegment *segments, size_t count, uint32_t entry)
{
    memset(image, 0, sizeof(image));
    image[0] = 0x7F;
    image[1] = 'E';
    image[2] = 'L';
    image[3] = 'F';
    image[4] = 1;
    image[5] = 1;
    image[6] = 1;
    put_u16(16, 2);
    put_u16(18, 3);
    put_u32(20, 1);
    put_u32(24, entry);
    put_u32(28, 52);
    put_u16(40, 52);
    put_u16(42, 32);
    put_u16(44, (uint16_t) count);
    for (size_t i = 0; i < count; i++) {
        size_t header = 52 + i * 32;

        put_u32(header, segments[i].type);
        put_u32(header + 4, segments[i].offset);
        put_u32(header + 8, segments[i].address);
        put_u32(header + 12, segments[i].address);
        put_u32(header + 16, segments[i].file_size);
        put_u32(header + 20, segments[i].memory_size);
        put_u32(header + 24, segments[i].flags);
        put_u32(header + 28, 0x1000);
    }
}

static const TestSegment text = {LOAD, 0x1000, TEXT, 0x100, 0x100, FLAG_R | FLAG_X};
static const TestSegment data = {LOAD, 0x2000, DATA, 0x10, 0x80, FLAG_R | FLAG_W};

static component_elf_error_t read_two(TestSegment first, TestSegment second, uint32_t entry)
{
    TestSegment segments[2] = {first, second};
    ComponentElf elf;

    build(segments, 2, entry);

    return component_elf_read(image, sizeof(image), &elf);
}

static component_elf_error_t read_one(TestSegment segment, uint32_t entry)
{
    ComponentElf elf;

    build(&segment, 1, entry);

    return component_elf_read(image, sizeof(image), &elf);
}

static void test_component_elf_plans_a_component(void)
{
    TestSegment segments[3] = {data, {NOTE, 0, 0, 0, 0, FLAG_R}, text};
    ComponentElf elf;

    build(segments, 3, TEXT + 0x10);
    host_expect_u32("a component's image is read", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfOk);
    host_expect_u32("its entry", elf.entry, TEXT + 0x10);
    host_expect_u32("a note is not loaded", (uint32_t) elf.segments_len, 2);
    host_expect_u32("the segments come in address order", elf.segments[0].address, TEXT);
    host_expect("code is executed, not written",
                elf.segments[0].executable && !elf.segments[0].writable);
    host_expect("data is written, not executed",
                elf.segments[1].writable && !elf.segments[1].executable);
    host_expect_u32("the file's part", elf.segments[1].file_size, 0x10);
    host_expect_u32("the memory's part", elf.segments[1].memory_size, 0x80);
    host_expect_u32("where it is in the file", elf.segments[1].file_offset, 0x2000);
    host_expect_u32("the image starts at its lowest page", elf.base, TEXT);
    host_expect_u32("and ends on the page after its last byte", elf.end, DATA + 0x1000);

    TestSegment stack = {GNU_STACK, 0, 0, 0, 0, FLAG_R | FLAG_W};

    host_expect_u32("a stack note is passed over", read_two(text, stack, TEXT), ComponentElfOk);
}

static void test_component_elf_refuses_headers(void)
{
    ComponentElf elf;

    build(&text, 1, TEXT);
    host_expect_u32("shorter than a header", component_elf_read(image, 51, &elf),
                    ComponentElfTruncated);

    build(&text, 1, TEXT);
    image[3] = 'G';
    host_expect_u32("no magic", component_elf_read(image, sizeof(image), &elf), ComponentElfNotElf);

    build(&text, 1, TEXT);
    image[4] = 2;
    host_expect_u32("64 bits", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfWrongClass);

    build(&text, 1, TEXT);
    image[5] = 2;
    host_expect_u32("big-endian", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfWrongClass);

    build(&text, 1, TEXT);
    put_u32(20, 2);
    host_expect_u32("another version", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfWrongClass);

    build(&text, 1, TEXT);
    put_u16(16, 3);
    host_expect_u32("a shared object", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfNotExecutable);

    build(&text, 1, TEXT);
    put_u16(18, 62);
    host_expect_u32("another machine", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfWrongMachine);

    build(&text, 1, TEXT);
    put_u16(42, 56);
    host_expect_u32("program headers of another size",
                    component_elf_read(image, sizeof(image), &elf), ComponentElfBadHeaders);

    build(&text, 0, TEXT);
    host_expect_u32("no program headers", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfBadHeaders);

    build(&text, 1, TEXT);
    put_u16(44, COMPONENT_ELF_SEGMENTS_MAX + 1);
    host_expect_u32("too many program headers", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfBadHeaders);

    build(&text, 1, TEXT);
    put_u32(28, IMAGE_SIZE - 16);
    host_expect_u32("program headers past the end", component_elf_read(image, sizeof(image), &elf),
                    ComponentElfTruncated);
}

static void test_component_elf_refuses_segments(void)
{
    TestSegment dynamic = {DYNAMIC, 0, 0, 0, 0, FLAG_R};
    TestSegment interp = {INTERP, 0, 0, 0, 0, FLAG_R};
    TestSegment tls = {TLS, 0, 0, 0, 0, FLAG_R};
    TestSegment note = {NOTE, 0, 0, 0, 0, FLAG_R};

    host_expect_u32("a dynamic segment", read_two(text, dynamic, TEXT), ComponentElfRefusedSegment);
    host_expect_u32("an interpreter", read_two(text, interp, TEXT), ComponentElfRefusedSegment);
    host_expect_u32("thread-local storage", read_two(text, tls, TEXT), ComponentElfRefusedSegment);
    host_expect_u32("nothing to load", read_one(note, TEXT), ComponentElfNothingToLoad);

    TestSegment segment = text;

    segment.memory_size = 0;
    segment.file_size = 0;
    host_expect_u32("an empty segment", read_one(segment, TEXT), ComponentElfBadSegment);

    segment = text;
    segment.address = TEXT + 0x10;
    host_expect_u32("off a page", read_one(segment, TEXT + 0x10), ComponentElfBadSegment);

    segment = text;
    segment.offset = 0x1010;
    host_expect_u32("off a page in the file", read_one(segment, TEXT), ComponentElfBadSegment);

    segment = text;
    segment.file_size = 0x200;
    host_expect_u32("more in the file than in memory", read_one(segment, TEXT),
                    ComponentElfBadSegment);

    segment = text;
    segment.flags |= 0x100;
    host_expect_u32("an unknown flag", read_one(segment, TEXT), ComponentElfBadSegment);

    segment = text;
    segment.flags = FLAG_X;
    host_expect_u32("code that cannot be read", read_one(segment, TEXT), ComponentElfBadSegment);

    segment = text;
    segment.offset = 0x3000;
    segment.file_size = 0x1001;
    segment.memory_size = 0x1001;
    host_expect_u32("past the end of the file", read_one(segment, TEXT), ComponentElfTruncated);

    segment = text;
    segment.address = 0x00300000;
    host_expect_u32("below the arena", read_one(segment, 0x00300000), ComponentElfOutsideArena);

    segment = data;
    segment.address = 0x7FFCF000;
    segment.memory_size = 0x2000;
    host_expect_u32("over the component's page", read_two(text, segment, TEXT),
                    ComponentElfOutsideArena);

    segment = data;
    segment.address = 0x7FFCF000;
    segment.memory_size = 0xFFFFF000;
    host_expect_u32("wrapping round", read_two(text, segment, TEXT), ComponentElfOutsideArena);

    segment = text;
    segment.flags = FLAG_R | FLAG_W | FLAG_X;
    host_expect_u32("written and executed", read_one(segment, TEXT), ComponentElfWrittenCode);

    segment = text;
    segment.memory_size = 0x1100;
    TestSegment close = data;
    close.address = TEXT + 0x1000;
    host_expect_u32("a page shared", read_two(segment, close, TEXT), ComponentElfSharedPage);
    close.address = TEXT + 0x2000;
    host_expect_u32("the next page is its own", read_two(segment, close, TEXT), ComponentElfOk);
}

static void test_component_elf_refuses_entries(void)
{
    host_expect_u32("entered in its data", read_two(text, data, DATA), ComponentElfBadEntry);
    host_expect_u32("entered past its code", read_two(text, data, TEXT + 0x100),
                    ComponentElfBadEntry);
    host_expect_u32("entered at its code's last byte", read_two(text, data, TEXT + 0xFF),
                    ComponentElfOk);
}

static void test_component_elf_names_errors(void)
{
    for (int error = ComponentElfTruncated; error <= ComponentElfBadEntry; error++) {
        host_expect("every refusal has its words",
                    strcmp(component_elf_error_text((component_elf_error_t) error), "unknown") !=
                        0);
    }
}

void test_component_elf(void)
{
    test_component_elf_plans_a_component();
    test_component_elf_refuses_headers();
    test_component_elf_refuses_segments();
    test_component_elf_refuses_entries();
    test_component_elf_names_errors();
}
