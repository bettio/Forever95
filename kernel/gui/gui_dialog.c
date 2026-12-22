/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_dialog.h"

#include "libk.h"

/* DLGTEMPLATEEX starts with its version and the signature 0xFFFF; only version 1 exists. */
#define EXTENDED_SIGNATURE 0xFFFFU
#define EXTENDED_VERSION 1U

/* An ordinal where a string could be: 0xFFFF, then the number. */
#define ORDINAL_MARK 0xFFFFU

static bool read_s16(GuiTemplateReader *reader, int16_t *out)
{
    uint16_t value;

    if (!gui_template_u16(reader, &value)) {
        return false;
    }

    *out = (int16_t) value;

    return true;
}

/* A string or an ordinal, as a class, menu or title field holds either. */
static bool read_name(GuiTemplateReader *reader, GuiDialogName *out)
{
    uint32_t address = reader->address;
    uint16_t first;

    memset(out, 0, sizeof(*out));

    if (!gui_template_u16(reader, &first)) {
        return false;
    }
    if (first == ORDINAL_MARK) {
        out->by_id = true;
        return gui_template_u16(reader, &out->id);
    }

    reader->address = address;
    out->address = address;

    return gui_template_text(reader, out->text, sizeof(out->text), &out->length);
}

uint32_t gui_dialog_name_copy(const GuiTemplate *source, const GuiDialogName *name, char *out,
                              uint32_t out_size)
{
    GuiTemplateReader reader;
    uint32_t length;

    if (out_size == 0) {
        return 0;
    }

    gui_template_reader_init(&reader, source, name->address);
    if (name->by_id || !gui_template_text(&reader, out, out_size, &length)) {
        out[0] = '\0';
        return 0;
    }

    return length < out_size ? length : out_size - 1U;
}

static bool read_geometry(GuiTemplateReader *reader, int16_t *x, int16_t *y, int16_t *cx,
                          int16_t *cy)
{
    return read_s16(reader, x) && read_s16(reader, y) && read_s16(reader, cx) &&
           read_s16(reader, cy);
}

static bool read_names(GuiTemplateReader *reader, GuiDialogTemplate *out)
{
    return read_name(reader, &out->menu) && read_name(reader, &out->window_class) &&
           read_name(reader, &out->title);
}

/* DLGTEMPLATEEX: help id and extended style before the style, and a font with weight and italic. */
static bool read_extended(GuiTemplateReader *reader, GuiDialogTemplate *out)
{
    out->extended = true;
    if (!gui_template_u32(reader, &out->help_id) || !gui_template_u32(reader, &out->ex_style) ||
        !gui_template_u32(reader, &out->style) || !gui_template_u16(reader, &out->count) ||
        !read_geometry(reader, &out->x, &out->y, &out->cx, &out->cy) || !read_names(reader, out)) {
        return false;
    }

    return (out->style & GUI_DS_SETFONT) == 0 ||
           (gui_template_u16(reader, &out->point_size) && gui_template_u16(reader, &out->weight) &&
            gui_template_u8(reader, &out->italic) && gui_template_u8(reader, &out->charset) &&
            gui_template_text(reader, out->face, sizeof(out->face), NULL));
}

bool gui_dialog_header(const GuiTemplate *source, GuiDialogTemplate *out, uint32_t *items_out)
{
    GuiTemplateReader reader;
    uint16_t version;
    uint16_t signature;

    memset(out, 0, sizeof(*out));
    gui_template_reader_init(&reader, source, source->start);

    if (!gui_template_u16(&reader, &version) || !gui_template_u16(&reader, &signature)) {
        return false;
    }

    if (signature == EXTENDED_SIGNATURE) {
        if (version != EXTENDED_VERSION || !read_extended(&reader, out)) {
            return false;
        }
        *items_out = reader.address;
        return true;
    }

    out->style = (uint32_t) version | ((uint32_t) signature << 16);
    if (!gui_template_u32(&reader, &out->ex_style) || !gui_template_u16(&reader, &out->count) ||
        !read_geometry(&reader, &out->x, &out->y, &out->cx, &out->cy) ||
        !read_names(&reader, out)) {
        return false;
    }

    if ((out->style & GUI_DS_SETFONT) != 0 &&
        (!gui_template_u16(&reader, &out->point_size) ||
         !gui_template_text(&reader, out->face, sizeof(out->face), NULL))) {
        return false;
    }

    *items_out = reader.address;

    return true;
}

/* An extended item: help id, extended style, style, place, a DWORD id. */
static bool read_item_extended(GuiTemplateReader *reader, GuiDialogItem *out)
{
    return gui_template_u32(reader, &out->help_id) && gui_template_u32(reader, &out->ex_style) &&
           gui_template_u32(reader, &out->style) &&
           read_geometry(reader, &out->x, &out->y, &out->cx, &out->cy) &&
           gui_template_u32(reader, &out->id);
}

static bool read_item_plain(GuiTemplateReader *reader, GuiDialogItem *out)
{
    uint16_t id;

    if (!gui_template_u32(reader, &out->style) || !gui_template_u32(reader, &out->ex_style) ||
        !read_geometry(reader, &out->x, &out->y, &out->cx, &out->cy) ||
        !gui_template_u16(reader, &id)) {
        return false;
    }

    out->id = id;

    return true;
}

bool gui_dialog_item(const GuiDialogTemplate *header, const GuiTemplate *source, uint32_t *address,
                     GuiDialogItem *out)
{
    GuiTemplateReader reader;
    uint16_t extra;

    memset(out, 0, sizeof(*out));
    gui_template_reader_init(&reader, source, *address);
    gui_template_align(&reader);

    if (!(header->extended ? read_item_extended(&reader, out) : read_item_plain(&reader, out)) ||
        !read_name(&reader, &out->window_class) || !read_name(&reader, &out->title) ||
        !gui_template_u16(&reader, &extra)) {
        return false;
    }

    /*
     * The creation data a control may be given is skipped: nothing reads it
     * yet. Its size counts only the data after the size word, in both kinds
     * of template (Q31DLGX, ind_cdata: a size counting itself ran past the
     * next item, and Windows 95 made no dialog).
     */
    if (!gui_template_skip(&reader, extra)) {
        return false;
    }

    *address = reader.address;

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
