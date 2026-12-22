/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_template.h"

#include "codepage.h"
#include "libk.h"

#define CODE_PAGE_ANSI 1252U

void gui_template_reader_init(GuiTemplateReader *reader, const GuiTemplate *source,
                              uint32_t address)
{
    reader->source = source;
    reader->address = address;
    reader->piece_address = address;
    reader->piece_size = 0;
}

static uint32_t left_of(const GuiTemplateReader *reader)
{
    uint32_t end = reader->source->end;

    return reader->address < end ? end - reader->address : 0;
}

static bool in_piece(const GuiTemplateReader *reader, uint32_t size)
{
    uint32_t into = reader->address - reader->piece_address;

    return into <= reader->piece_size && reader->piece_size - into >= size;
}

/*
 * The piece that starts at the reader's place. A template in memory may end
 * right before memory that cannot be read, so when a whole piece cannot be,
 * the field alone is tried.
 */
static bool read_piece(GuiTemplateReader *reader, uint32_t size, uint32_t left)
{
    const GuiTemplate *source = reader->source;
    uint32_t wanted = left < sizeof(reader->piece) ? left : (uint32_t) sizeof(reader->piece);

    reader->piece_address = reader->address;
    reader->piece_size = 0;
    if (!source->read(source->context, reader->address, reader->piece, wanted)) {
        wanted = size;
        if (!source->read(source->context, reader->address, reader->piece, wanted)) {
            return false;
        }
    }
    reader->piece_size = wanted;

    return true;
}

static bool read_field(GuiTemplateReader *reader, void *out, uint32_t size)
{
    uint32_t left = left_of(reader);

    if (left < size || (!in_piece(reader, size) && !read_piece(reader, size, left))) {
        return false;
    }

    memcpy(out, reader->piece + (reader->address - reader->piece_address), size);
    reader->address += size;

    return true;
}

bool gui_template_u8(GuiTemplateReader *reader, uint8_t *out)
{
    return read_field(reader, out, sizeof(*out));
}

bool gui_template_u16(GuiTemplateReader *reader, uint16_t *out)
{
    return read_field(reader, out, sizeof(*out));
}

bool gui_template_u32(GuiTemplateReader *reader, uint32_t *out)
{
    return read_field(reader, out, sizeof(*out));
}

bool gui_template_skip(GuiTemplateReader *reader, uint32_t size)
{
    if (left_of(reader) < size) {
        return false;
    }

    reader->address += size;

    return true;
}

void gui_template_align(GuiTemplateReader *reader)
{
    reader->address = (reader->address + 3U) & ~3U;
}

bool gui_template_text(GuiTemplateReader *reader, char *out, uint32_t out_size,
                       uint32_t *length_out)
{
    uint32_t length = 0;
    uint32_t kept = 0;

    for (;;) {
        uint16_t character;
        uint8_t byte;

        if (!gui_template_u16(reader, &character)) {
            return false;
        }
        if (character == 0) {
            break;
        }
        length++;
        if (kept + 1 >= out_size) {
            continue;
        }
        if (!codepage_from_unicode(CODE_PAGE_ANSI, character, &byte)) {
            byte = '?';
        }
        out[kept++] = (char) byte;
    }

    out[kept] = '\0';
    if (length_out != NULL) {
        *length_out = length;
    }

    return true;
}
