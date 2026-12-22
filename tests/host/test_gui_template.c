/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <string.h>

#include "gui_template.h"
#include "host_test.h"

/* A program's memory from address 0x1000 on, readable up to a place. */
#define MEMORY_BASE 0x1000U
#define MEMORY_SIZE 1024U

typedef struct
{
    uint8_t bytes[MEMORY_SIZE];
    uint32_t readable;
    uint32_t reads;
} Memory;

static Memory memory;

static bool memory_read(void *context, uint32_t address, void *out, uint32_t size)
{
    Memory *from = context;
    uint32_t at = address - MEMORY_BASE;

    from->reads++;
    if (address < MEMORY_BASE || at > from->readable || from->readable - at < size) {
        return false;
    }
    memcpy(out, from->bytes + at, size);

    return true;
}

static GuiTemplate fill_memory(uint32_t readable, uint32_t size)
{
    for (uint32_t at = 0; at < MEMORY_SIZE; at++) {
        memory.bytes[at] = (uint8_t) (at * 7U + 1U);
    }
    memory.readable = readable;
    memory.reads = 0;

    return (GuiTemplate) {memory_read, &memory, MEMORY_BASE, MEMORY_BASE + size};
}

static uint32_t expected(uint32_t at, uint32_t size)
{
    uint32_t value = 0;

    memcpy(&value, memory.bytes + at, size);

    return value;
}

/* Every field has its own bytes, also those that lie across two pieces. */
static void test_fields(void)
{
    GuiTemplate source = fill_memory(MEMORY_SIZE, MEMORY_SIZE);
    GuiTemplateReader reader;
    uint32_t at = 0;
    bool right = true;

    gui_template_reader_init(&reader, &source, source.start);
    while (MEMORY_SIZE - at >= 7) {
        uint8_t byte;
        uint16_t word;
        uint32_t dword;

        right = right && gui_template_u8(&reader, &byte) && byte == expected(at, 1) &&
                gui_template_u16(&reader, &word) && word == expected(at + 1, 2) &&
                gui_template_u32(&reader, &dword) && dword == expected(at + 3, 4);
        at += 7;
    }
    host_expect("fields of every size, one after another", right);
    host_expect("read a piece at a time", memory.reads <= MEMORY_SIZE / 56U);

    uint32_t dword;

    gui_template_reader_init(&reader, &source, source.start + 200);
    host_expect("from the middle", gui_template_u32(&reader, &dword) && dword == expected(200, 4));
    reader.address = source.start + 8;
    host_expect("back to an earlier place",
                gui_template_u32(&reader, &dword) && dword == expected(8, 4));
}

/* A template whose memory stops where it does, and one cut before its last field. */
static void test_ends(void)
{
    GuiTemplate source = fill_memory(70, 0);
    GuiTemplateReader reader;
    uint32_t dword;
    uint16_t word;
    uint8_t byte;

    source.end = UINT32_MAX;
    gui_template_reader_init(&reader, &source, source.start + 62);
    host_expect("a field before memory that cannot be read",
                gui_template_u32(&reader, &dword) && dword == expected(62, 4));
    host_expect("the last field before it",
                gui_template_u32(&reader, &dword) && dword == expected(66, 4));
    host_expect("nothing after it", !gui_template_u8(&reader, &byte));

    source = fill_memory(MEMORY_SIZE, 10);
    gui_template_reader_init(&reader, &source, source.start + 8);
    host_expect("a field past the end is refused", !gui_template_u32(&reader, &dword));
    host_expect("and the reader stays", reader.address == source.start + 8);
    host_expect("one that fits is read",
                gui_template_u16(&reader, &word) && word == expected(8, 2));
    host_expect("and no more", !gui_template_u8(&reader, &byte));

    gui_template_reader_init(&reader, &source, source.start + 1000);
    host_expect("nothing from past the end", !gui_template_u8(&reader, &byte));
}

static void test_moves(void)
{
    GuiTemplate source = fill_memory(MEMORY_SIZE, 100);
    GuiTemplateReader reader;
    uint8_t byte;

    gui_template_reader_init(&reader, &source, source.start + 5);
    gui_template_align(&reader);
    host_expect_u32("on to the next DWORD", reader.address, MEMORY_BASE + 8);
    gui_template_align(&reader);
    host_expect_u32("on one already", reader.address, MEMORY_BASE + 8);
    host_expect("past bytes nothing reads", gui_template_skip(&reader, 91) &&
                                                gui_template_u8(&reader, &byte) &&
                                                byte == expected(99, 1));
    host_expect("not past the end", !gui_template_skip(&reader, 1));
    host_expect("nothing more is no bytes at all", gui_template_skip(&reader, 0));
}

static void put_text(uint32_t at, const uint16_t *text, uint32_t length)
{
    memcpy(memory.bytes + at, text, length * sizeof(*text));
}

static void test_text(void)
{
    static const uint16_t text[] = {'S', 'k', 0x00E9, 0x2019, 0x4E00, 'z', 0};
    GuiTemplate source = fill_memory(MEMORY_SIZE, MEMORY_SIZE);
    GuiTemplateReader reader;
    char out[8];
    char small[4];
    uint32_t length = 0;
    uint32_t after = MEMORY_BASE + (uint32_t) sizeof(text) + 3U;

    put_text(3, text, 7);
    gui_template_reader_init(&reader, &source, source.start + 3);
    host_expect("a string", gui_template_text(&reader, out, sizeof(out), &length));
    host_expect_string("in code page 1252, a mark for what it lacks", out, "Sk\xE9\x92?z");
    host_expect_u32("its length", length, 6);
    host_expect_u32("and the reader past it", reader.address, after);

    gui_template_reader_init(&reader, &source, source.start + 3);
    host_expect("a string too long", gui_template_text(&reader, small, sizeof(small), &length));
    host_expect_string("cut to fit", small, "Sk\xE9");
    host_expect_u32("its whole length told", length, 6);
    host_expect_u32("the reader past all of it", reader.address, after);

    gui_template_reader_init(&reader, &source, source.start + 3);
    host_expect("nobody asks for the length",
                gui_template_text(&reader, out, sizeof(out), NULL) && reader.address == after);

    source.end = source.start + 3 + 12;
    gui_template_reader_init(&reader, &source, source.start + 3);
    host_expect("one with no terminator is refused",
                !gui_template_text(&reader, out, sizeof(out), &length));
}

void test_gui_template(void)
{
    test_fields();
    test_ends();
    test_moves();
    test_text();
}
