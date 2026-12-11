/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_dialog.h"

#include "codepage.h"
#include "libk.h"

#define CODE_PAGE_ANSI 1252U

/* DLGTEMPLATEEX starts with its version and the signature 0xFFFF; only version 1 exists. */
#define EXTENDED_SIGNATURE 0xFFFFU
#define EXTENDED_VERSION 1U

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
static bool read_text_counted(Reader *reader, char *out, uint32_t out_size, uint32_t *whole)
{
    uint32_t length = 0;

    *whole = 0;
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
        (*whole)++;
    }

    out[length] = '\0';

    return true;
}

static bool read_text(Reader *reader, char *out, uint32_t out_size)
{
    uint32_t whole;

    return read_text_counted(reader, out, out_size, &whole);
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

    out->at = reader->offset;

    return read_text_counted(reader, out->text, sizeof(out->text), &out->length);
}

uint32_t gui_dialog_name_copy(const uint8_t *bytes, uint32_t size, const GuiDialogName *name,
                              char *out, uint32_t out_size)
{
    Reader reader = {bytes, size, name->at};
    uint32_t whole;

    if (out_size == 0) {
        return 0;
    }
    if (name->by_id || !read_text_counted(&reader, out, out_size, &whole)) {
        out[0] = '\0';
        return 0;
    }

    return whole < out_size ? whole : out_size - 1U;
}

static bool read_u8(Reader *reader, uint8_t *out)
{
    if (reader->offset >= reader->size) {
        return false;
    }

    *out = reader->bytes[reader->offset++];

    return true;
}

static bool read_geometry(Reader *reader, int16_t *x, int16_t *y, int16_t *cx, int16_t *cy)
{
    return read_s16(reader, x) && read_s16(reader, y) && read_s16(reader, cx) &&
           read_s16(reader, cy);
}

static bool read_names(Reader *reader, GuiDialogTemplate *out)
{
    return read_name(reader, &out->menu) && read_name(reader, &out->window_class) &&
           read_name(reader, &out->title);
}

/* DLGTEMPLATEEX: help id and extended style before the style, and a font with weight and italic. */
static bool read_extended(Reader *reader, GuiDialogTemplate *out)
{
    out->extended = true;
    if (!read_u32(reader, &out->help_id) || !read_u32(reader, &out->ex_style) ||
        !read_u32(reader, &out->style) || !read_u16(reader, &out->count) ||
        !read_geometry(reader, &out->x, &out->y, &out->cx, &out->cy) || !read_names(reader, out)) {
        return false;
    }

    return (out->style & GUI_DS_SETFONT) == 0 ||
           (read_u16(reader, &out->point_size) && read_u16(reader, &out->weight) &&
            read_u8(reader, &out->italic) && read_u8(reader, &out->charset) &&
            read_text(reader, out->face, sizeof(out->face)));
}

bool gui_dialog_header(const uint8_t *bytes, uint32_t size, uint32_t start, GuiDialogTemplate *out,
                       uint32_t *offset_out)
{
    Reader reader = {bytes, size, start};
    uint16_t version;
    uint16_t signature;

    memset(out, 0, sizeof(*out));

    if (!read_u16(&reader, &version) || !read_u16(&reader, &signature)) {
        return false;
    }

    if (signature == EXTENDED_SIGNATURE) {
        if (version != EXTENDED_VERSION || !read_extended(&reader, out)) {
            return false;
        }
        *offset_out = reader.offset;
        return true;
    }

    out->style = (uint32_t) version | ((uint32_t) signature << 16);
    if (!read_u32(&reader, &out->ex_style) || !read_u16(&reader, &out->count) ||
        !read_geometry(&reader, &out->x, &out->y, &out->cx, &out->cy) ||
        !read_names(&reader, out)) {
        return false;
    }

    if ((out->style & GUI_DS_SETFONT) != 0 && (!read_u16(&reader, &out->point_size) ||
                                               !read_text(&reader, out->face, sizeof(out->face)))) {
        return false;
    }

    *offset_out = reader.offset;

    return true;
}

/* An extended item: help id, extended style, style, place, a DWORD id. */
static bool read_item_extended(Reader *reader, GuiDialogItem *out)
{
    return read_u32(reader, &out->help_id) && read_u32(reader, &out->ex_style) &&
           read_u32(reader, &out->style) &&
           read_geometry(reader, &out->x, &out->y, &out->cx, &out->cy) &&
           read_u32(reader, &out->id);
}

static bool read_item_plain(Reader *reader, GuiDialogItem *out)
{
    uint16_t id;

    if (!read_u32(reader, &out->style) || !read_u32(reader, &out->ex_style) ||
        !read_geometry(reader, &out->x, &out->y, &out->cx, &out->cy) || !read_u16(reader, &id)) {
        return false;
    }

    out->id = id;

    return true;
}

bool gui_dialog_item(const GuiDialogTemplate *header, const uint8_t *bytes, uint32_t size,
                     uint32_t *offset, GuiDialogItem *out)
{
    Reader reader = {bytes, size, (*offset + 3U) & ~3U};
    uint16_t extra;

    memset(out, 0, sizeof(*out));

    if (!(header->extended ? read_item_extended(&reader, out) : read_item_plain(&reader, out)) ||
        !read_name(&reader, &out->window_class) || !read_name(&reader, &out->title) ||
        !read_u16(&reader, &extra)) {
        return false;
    }

    /*
     * The creation data a control may be given is skipped: nothing reads it
     * yet. Its size counts only the data after the size word, in both kinds
     * of template (Q31DLGX, ind_cdata: a size counting itself ran past the
     * next item, and Windows 95 made no dialog).
     */
    if (extra > reader.size - reader.offset) {
        return false;
    }

    *offset = reader.offset + extra;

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
