/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_dialog.h"

#include "codepage.h"
#include "libk.h"

#define CODE_PAGE_ANSI 1252U

/* DLGTEMPLATEEX starts with its version 1 and the signature 0xFFFF. */
#define EXTENDED_SIGNATURE 0xFFFF0001U

/* An ordinal where a string could be: 0xFFFF, then the number. */
#define ORDINAL_MARK 0xFFFFU

typedef struct
{
    const uint8_t *bytes;
    uint32_t size;
    uint32_t offset;
} Reader;

static bool read_u16(Reader *reader, uint16_t *out)
{
    if (reader->offset > reader->size || reader->size - reader->offset < 2) {
        return false;
    }

    memcpy(out, reader->bytes + reader->offset, sizeof(*out));
    reader->offset += 2;

    return true;
}

static bool read_u32(Reader *reader, uint32_t *out)
{
    uint16_t low;
    uint16_t high;

    if (!read_u16(reader, &low) || !read_u16(reader, &high)) {
        return false;
    }

    *out = (uint32_t) low | ((uint32_t) high << 16);

    return true;
}

static bool read_s16(Reader *reader, int16_t *out)
{
    uint16_t value;

    if (!read_u16(reader, &value)) {
        return false;
    }

    *out = (int16_t) value;

    return true;
}

/* A NUL-terminated UTF-16 string, kept in 1252 as far as it fits. */
static bool read_text(Reader *reader, char *out, uint32_t out_size)
{
    uint32_t length = 0;

    for (;;) {
        uint16_t character;
        uint8_t byte;

        if (!read_u16(reader, &character)) {
            return false;
        }
        if (character == 0) {
            break;
        }
        if (!codepage_from_unicode(CODE_PAGE_ANSI, character, &byte)) {
            byte = '?';
        }
        if (length + 1 < out_size) {
            out[length++] = (char) byte;
        }
    }

    out[length] = '\0';

    return true;
}

/* A string or an ordinal, as a class, menu or title field holds either. */
static bool read_name(Reader *reader, GuiDialogName *out)
{
    uint16_t first;

    memset(out, 0, sizeof(*out));

    if (reader->offset > reader->size || reader->size - reader->offset < 2) {
        return false;
    }
    memcpy(&first, reader->bytes + reader->offset, sizeof(first));

    if (first == ORDINAL_MARK) {
        reader->offset += 2;
        out->by_id = true;
        return read_u16(reader, &out->id);
    }

    return read_text(reader, out->text, sizeof(out->text));
}

bool gui_dialog_header(const uint8_t *bytes, uint32_t size, GuiDialogTemplate *out,
                       uint32_t *offset_out)
{
    Reader reader = {bytes, size, 0};

    memset(out, 0, sizeof(*out));

    if (!read_u32(&reader, &out->style) || out->style == EXTENDED_SIGNATURE ||
        !read_u32(&reader, &out->ex_style) || !read_u16(&reader, &out->count) ||
        !read_s16(&reader, &out->x) || !read_s16(&reader, &out->y) ||
        !read_s16(&reader, &out->cx) || !read_s16(&reader, &out->cy) ||
        !read_name(&reader, &out->menu) || !read_name(&reader, &out->window_class) ||
        !read_name(&reader, &out->title)) {
        return false;
    }

    if ((out->style & GUI_DS_SETFONT) != 0 && (!read_u16(&reader, &out->point_size) ||
                                               !read_text(&reader, out->face, sizeof(out->face)))) {
        return false;
    }

    *offset_out = reader.offset;

    return true;
}

bool gui_dialog_item(const uint8_t *bytes, uint32_t size, uint32_t *offset, GuiDialogItem *out)
{
    /* Every item starts on a DWORD boundary of the template. */
    Reader reader = {bytes, size, (*offset + 3U) & ~3U};
    uint16_t extra;

    memset(out, 0, sizeof(*out));

    if (!read_u32(&reader, &out->style) || !read_u32(&reader, &out->ex_style) ||
        !read_s16(&reader, &out->x) || !read_s16(&reader, &out->y) ||
        !read_s16(&reader, &out->cx) || !read_s16(&reader, &out->cy) ||
        !read_u16(&reader, &out->id) || !read_name(&reader, &out->window_class) ||
        !read_name(&reader, &out->title) || !read_u16(&reader, &extra)) {
        return false;
    }

    /*
     * The creation data a control may be given is skipped: nothing reads it
     * yet. Its size counts the size word already read.
     */
    uint32_t skipped = extra >= 2 ? extra - 2U : 0;

    if (skipped > reader.size - reader.offset) {
        return false;
    }

    *offset = reader.offset + skipped;

    return true;
}

int32_t gui_dialog_x(int32_t units, int32_t base)
{
    return (units * base + 2) / 4;
}

int32_t gui_dialog_y(int32_t units, int32_t base)
{
    return (units * base + 4) / 8;
}
