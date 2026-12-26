/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "icon.h"

#include <stddef.h>

#include "draw.h"

#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define BLACK GFX_RGB(0x00, 0x00, 0x00)

/* A DIB's header: BITMAPINFOHEADER, the only one a picture is read with. */
#define DIB_HEADER_BYTES 40U
#define BI_RGB 0U

/* The fixed point of a bilinear resize: a weight is 8 bits. */
#define WEIGHT_BITS 8U
#define WEIGHT_ONE (1U << WEIGHT_BITS)

/* A row of a DIB, as wide as GFX_ICON_SIDE_MAX pixels of 32 bits. */
static uint8_t row_bytes[GFX_ICON_SIDE_MAX * 4U];
static GfxColor table[GFX_DIB_TABLE_MAX];

/*
 * The build converts the pictures, so the kernel never reads an icon file
 * (as font.c's font). They are never written; the tables only point at them.
 */
#include "gfx_icons_system.inc"

const GfxIconImage *gfx_icon_system(gfx_icon_id_t id, uint32_t size)
{
    if (id >= GfxIconCount || (size != 32U && size != 16U)) {
        return NULL;
    }

    const GfxIconImage *image = &system_icons[id][size == 32U ? 0 : 1];

    return image->width != 0 ? image : NULL;
}

const GfxIconImage *gfx_cursor_system(gfx_cursor_id_t id)
{
    return id < GfxCursorCount ? &system_cursors[id] : NULL;
}

uint32_t gfx_icon_plane_stride(uint32_t width)
{
    return (width + 7U) / 8U;
}

/* A bit plane's bytes, rounded so the colours after it are aligned. */
static uint32_t plane_bytes(uint32_t width, uint32_t height)
{
    return (gfx_icon_plane_stride(width) * height + 3U) & ~3U;
}

uint32_t gfx_icon_bytes(uint32_t width, uint32_t height, bool mono)
{
    return plane_bytes(width, height) +
           (mono ? plane_bytes(width, height) : width * height * (uint32_t) sizeof(GfxColor));
}

void gfx_icon_layout(GfxIconImage *image, uint32_t width, uint32_t height, bool mono, void *storage)
{
    uint8_t *bytes = storage;
    uint32_t mask_bytes = plane_bytes(width, height);

    image->width = width;
    image->height = height;
    image->hot_x = (int32_t) (width / 2U);
    image->hot_y = (int32_t) (height / 2U);
    image->mono = mono;
    image->bits = mono ? 1U : 32U;
    image->mask = bytes;
    image->mono_xor = mono ? bytes + mask_bytes : NULL;
    image->color = mono ? NULL : (GfxColor *) (void *) (bytes + mask_bytes);

    for (uint32_t index = 0; index < mask_bytes; index++) {
        bytes[index] = 0xFFU;
    }
    for (uint32_t index = mask_bytes; index < gfx_icon_bytes(width, height, mono); index++) {
        bytes[index] = 0;
    }
}

static bool row_bit(const uint8_t *row, uint32_t x)
{
    return ((row[x / 8U] >> (7U - x % 8U)) & 1U) != 0;
}

static bool plane_bit(const uint8_t *plane, uint32_t width, uint32_t x, uint32_t y)
{
    return row_bit(plane + y * gfx_icon_plane_stride(width), x);
}

static void plane_put(uint8_t *plane, uint32_t width, uint32_t x, uint32_t y, bool set)
{
    uint8_t *byte = &plane[y * gfx_icon_plane_stride(width) + x / 8U];
    uint8_t bit = (uint8_t) (0x80U >> (x % 8U));

    *byte = set ? (uint8_t) (*byte | bit) : (uint8_t) (*byte & ~bit);
}

bool gfx_icon_masked(const GfxIconImage *image, uint32_t x, uint32_t y)
{
    return plane_bit(image->mask, image->width, x, y);
}

GfxColor gfx_icon_xor(const GfxIconImage *image, uint32_t x, uint32_t y)
{
    if (image->mono) {
        return plane_bit(image->mono_xor, image->width, x, y) ? WHITE : BLACK;
    }

    return image->color[y * image->width + x];
}

void gfx_icon_set(GfxIconImage *image, uint32_t x, uint32_t y, bool masked, GfxColor xor_color)
{
    plane_put(image->mask, image->width, x, y, masked);
    if (image->mono) {
        plane_put(image->mono_xor, image->width, x, y, gfx_mono_is_white(xor_color));
    } else {
        image->color[y * image->width + x] = xor_color & 0x00FFFFFFU;
    }
}

static uint32_t distance(uint32_t a, uint32_t b)
{
    return a > b ? a - b : b - a;
}

/* The depth an entry's colour count says, or its own depth when it gives none. */
static uint32_t counted_bits(const GfxIconEntry *entry)
{
    uint32_t bits = 0;

    if (entry->colors == 0) {
        return entry->bits;
    }
    while ((2U << bits) <= entry->colors) {
        bits++;
    }

    return bits;
}

uint32_t gfx_icon_choose(const GfxIconEntry *entries, uint32_t count, uint32_t width,
                         uint32_t height, uint32_t depth)
{
    uint32_t best = count;

    if (count == 0) {
        return count;
    }
    if (width == 0) {
        width = entries[0].width;
    }
    if (height == 0) {
        height = entries[0].height;
    }

    for (uint32_t index = 0; index < count; index++) {
        if (best == count) {
            best = index;
            continue;
        }

        uint32_t size =
            distance(entries[index].width, width) + distance(entries[index].height, height);
        uint32_t best_size =
            distance(entries[best].width, width) + distance(entries[best].height, height);

        uint32_t bits = distance(entries[index].bits, depth);
        uint32_t best_bits = distance(entries[best].bits, depth);

        if (size < best_size || (size == best_size && bits < best_bits) ||
            (size == best_size && bits == best_bits &&
             distance(counted_bits(&entries[index]), depth) <
                 distance(counted_bits(&entries[best]), depth))) {
            best = index;
        }
    }

    return best;
}

static uint32_t read32(const uint8_t *bytes)
{
    return (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8) | ((uint32_t) bytes[2] << 16) |
           ((uint32_t) bytes[3] << 24);
}

static uint16_t read16(const uint8_t *bytes)
{
    return (uint16_t) (bytes[0] | (bytes[1] << 8));
}

typedef struct DibShape
{
    uint32_t header_bytes;
    uint32_t width;
    uint32_t height;
    uint32_t bits;
    uint32_t colors;
} DibShape;

static gfx_icon_status_t read_shape(gfx_icon_read_t read, void *context, uint32_t size,
                                    DibShape *shape)
{
    uint8_t header[DIB_HEADER_BYTES];

    if (size < DIB_HEADER_BYTES || !read(context, 0, header, DIB_HEADER_BYTES)) {
        return GfxIconUnreadable;
    }

    uint32_t header_bytes = read32(&header[0]);
    int32_t width = (int32_t) read32(&header[4]);
    int32_t height = (int32_t) read32(&header[8]);
    uint32_t planes = read16(&header[12]);
    uint32_t bits = read16(&header[14]);
    uint32_t compression = read32(&header[16]);
    uint32_t used = read32(&header[32]);

    if (header_bytes < DIB_HEADER_BYTES || width <= 0 || height <= 0 || (height % 2) != 0 ||
        planes != 1 || compression != BI_RGB || (uint32_t) width > GFX_ICON_SIDE_MAX ||
        (uint32_t) height / 2U > GFX_ICON_SIDE_MAX ||
        (bits != 1 && bits != 4 && bits != 8 && bits != 24 && bits != 32)) {
        return GfxIconRefused;
    }

    shape->header_bytes = header_bytes;
    shape->width = (uint32_t) width;
    shape->height = (uint32_t) height / 2U;
    shape->bits = bits;
    shape->colors = bits <= 8 ? (used != 0 && used < (1U << bits) ? used : 1U << bits) : 0;

    return GfxIconOk;
}

gfx_icon_status_t gfx_icon_dib_shape(gfx_icon_read_t read, void *context, uint32_t size,
                                     uint32_t *width_out, uint32_t *height_out, uint32_t *bits_out)
{
    DibShape shape;
    gfx_icon_status_t status = read_shape(read, context, size, &shape);

    if (status == GfxIconOk) {
        *width_out = shape.width;
        *height_out = shape.height;
        *bits_out = shape.bits;
    }

    return status;
}

gfx_icon_status_t gfx_icon_dib_decode(gfx_icon_read_t read, void *context, uint32_t size,
                                      GfxIconImage *image)
{
    DibShape shape;
    gfx_icon_status_t status = read_shape(read, context, size, &shape);

    if (status != GfxIconOk) {
        return status;
    }

    uint32_t table_at = shape.header_bytes;
    uint32_t xor_at = table_at + 4U * shape.colors;
    uint32_t xor_stride = gfx_dib_stride(shape.width, shape.bits);
    uint32_t and_at = xor_at + xor_stride * shape.height;
    uint32_t and_stride = gfx_dib_stride(shape.width, 1);

    if (and_at + and_stride * shape.height > size) {
        return GfxIconUnreadable;
    }
    for (uint32_t index = 0; index < shape.colors; index++) {
        uint8_t quad[4];

        if (!read(context, table_at + 4U * index, quad, sizeof(quad))) {
            return GfxIconUnreadable;
        }
        table[index] = GFX_RGB(quad[2], quad[1], quad[0]);
    }

    GfxRowFormat format = {shape.bits, table, shape.colors, GfxFieldsNone};

    image->bits = shape.bits;
    for (uint32_t stored = 0; stored < shape.height; stored++) {
        /* A DIB is stored bottom row first. */
        uint32_t y = shape.height - 1U - stored;

        if (!read(context, xor_at + stored * xor_stride, row_bytes, xor_stride)) {
            return GfxIconUnreadable;
        }
        for (uint32_t x = 0; x < shape.width; x++) {
            gfx_icon_set(image, x, y, false, gfx_row_read(row_bytes, x, &format));
        }
        if (!read(context, and_at + stored * and_stride, row_bytes, and_stride)) {
            return GfxIconUnreadable;
        }
        for (uint32_t x = 0; x < shape.width; x++) {
            plane_put(image->mask, image->width, x, y,
                      ((row_bytes[x / 8U] >> (7U - x % 8U)) & 1U) != 0);
        }
    }

    return GfxIconOk;
}

/* The pixel a stretch keeps for destination pixel @p index of one axis. */
static uint32_t kept(uint32_t index, uint32_t destination, uint32_t source, bool rows)
{
    uint32_t first;
    uint32_t count;

    /* At its own size, as most are drawn, each pixel is its own. */
    if (destination == source) {
        return index;
    }
    gfx_stretch_span(index, destination, source, rows, &first, &count);

    return first + count - 1U;
}

static GfxColor channel_mix(GfxColor color, uint32_t shift, uint32_t value)
{
    return color | ((value & 0xFFU) << shift);
}

/* Where destination pixel @p index samples, corner to corner, in WEIGHT_BITS fixed point. */
static uint32_t sample(uint32_t index, uint32_t destination, uint32_t source)
{
    return destination <= 1U ? 0U : index * (source - 1U) * WEIGHT_ONE / (destination - 1U);
}

/* Two colours mixed, @p weight of the second in WEIGHT_BITS, rounded down. */
static GfxColor mix(GfxColor a, GfxColor b, uint32_t weight)
{
    GfxColor out = 0;

    for (uint32_t shift = 0; shift <= 16U; shift += 8U) {
        uint32_t value =
            (((a >> shift) & 0xFFU) * (WEIGHT_ONE - weight) + ((b >> shift) & 0xFFU) * weight) >>
            WEIGHT_BITS;

        out = channel_mix(out, shift, value);
    }

    return out;
}

/* One row's value at a sample point. */
static GfxColor across(const GfxIconImage *from, uint32_t y, uint32_t at)
{
    uint32_t left = at >> WEIGHT_BITS;
    uint32_t right = left + 1U < from->width ? left + 1U : left;

    return mix(gfx_icon_xor(from, left, y), gfx_icon_xor(from, right, y), at & (WEIGHT_ONE - 1U));
}

static GfxColor bilinear(const GfxIconImage *from, uint32_t x, uint32_t y, uint32_t width,
                         uint32_t height)
{
    uint32_t at_x = sample(x, width, from->width);
    uint32_t at_y = sample(y, height, from->height);
    uint32_t top = at_y >> WEIGHT_BITS;
    uint32_t bottom = top + 1U < from->height ? top + 1U : top;

    return mix(across(from, top, at_x), across(from, bottom, at_x), at_y & (WEIGHT_ONE - 1U));
}

static GfxColor block_average(const GfxIconImage *from, uint32_t x, uint32_t y, uint32_t across_x,
                              uint32_t across_y)
{
    uint32_t sums[3] = {0, 0, 0};
    GfxColor out = 0;

    for (uint32_t j = 0; j < across_y; j++) {
        for (uint32_t i = 0; i < across_x; i++) {
            GfxColor color = gfx_icon_xor(from, x * across_x + i, y * across_y + j);

            sums[0] += color & 0xFFU;
            sums[1] += (color >> 8) & 0xFFU;
            sums[2] += (color >> 16) & 0xFFU;
        }
    }
    for (uint32_t channel = 0; channel < 3U; channel++) {
        out = channel_mix(out, 8U * channel, sums[channel] / (across_x * across_y));
    }

    return out;
}

/*
 * A block's mask when a colour picture shrinks by a whole ratio: transparent
 * only where the whole block is, so one opaque pixel keeps it (FreeCell's and
 * Minesweeper's caption icons, made from their 32x32 pictures: run 4's shots
 * F01 and M01, every pixel).
 */
static bool block_masked(const GfxIconImage *from, uint32_t x, uint32_t y, uint32_t across_x,
                         uint32_t across_y)
{
    for (uint32_t j = 0; j < across_y; j++) {
        for (uint32_t i = 0; i < across_x; i++) {
            if (!gfx_icon_masked(from, x * across_x + i, y * across_y + j)) {
                return false;
            }
        }
    }

    return true;
}

static int32_t scaled_hot(int32_t hot, uint32_t to, uint32_t from)
{
    return (int32_t) (((uint32_t) hot * to + from / 2U) / from);
}

void gfx_icon_overlay(GfxIconImage *picture, const GfxIconImage *over)
{
    uint32_t width = picture->width < over->width ? picture->width : over->width;
    uint32_t height = picture->height < over->height ? picture->height : over->height;

    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            if (!gfx_icon_masked(over, x, y)) {
                gfx_icon_set(picture, x, y, false, gfx_icon_xor(over, x, y));
            }
        }
    }
}

void gfx_icon_resize(const GfxIconImage *from, GfxIconImage *to, bool cursor)
{
    bool box = !from->mono && from->width % to->width == 0 && from->height % to->height == 0;

    for (uint32_t y = 0; y < to->height; y++) {
        uint32_t source_y = kept(y, to->height, from->height, true);

        for (uint32_t x = 0; x < to->width; x++) {
            uint32_t source_x = kept(x, to->width, from->width, false);
            bool masked =
                box ? block_masked(from, x, y, from->width / to->width, from->height / to->height)
                    : gfx_icon_masked(from, source_x, source_y);
            GfxColor color;

            if (from->mono) {
                color = gfx_icon_xor(from, source_x, source_y);
            } else if (box) {
                color =
                    block_average(from, x, y, from->width / to->width, from->height / to->height);
            } else {
                color = bilinear(from, x, y, to->width, to->height);
            }
            gfx_icon_set(to, x, y, masked, color);
        }
    }

    to->bits = from->bits;
    if (cursor) {
        to->hot_x = scaled_hot(from->hot_x, to->width, from->width);
        to->hot_y = scaled_hot(from->hot_y, to->height, from->height);
    } else {
        to->hot_x = (int32_t) (to->width / 2U);
        to->hot_y = (int32_t) (to->height / 2U);
    }
}

/* How many columns are drawn at a time: where each comes from is worked out once for all rows. */
#define STRIP_COLUMNS 64U

/*
 * A row of a strip as what is ANDed onto the ground and what is XORed over
 * that. A part drawn alone is copied: nothing of the ground stays under it.
 */
static void strip_row(const GfxIconImage *image, uint32_t parts, const uint32_t *columns,
                      uint32_t count, uint32_t y, GfxColor *through, GfxColor *over)
{
    uint32_t stride = gfx_icon_plane_stride(image->width);
    const uint8_t *mask = image->mask + y * stride;
    GfxColor *masks = (parts & GFX_ICON_DRAW_IMAGE) != 0 ? through : over;

    for (uint32_t i = 0; i < count; i++) {
        through[i] = BLACK;
    }
    for (uint32_t i = 0; (parts & GFX_ICON_DRAW_MASK) != 0 && i < count; i++) {
        masks[i] = row_bit(mask, columns[i]) ? WHITE : BLACK;
    }
    if ((parts & GFX_ICON_DRAW_IMAGE) == 0) {
        return;
    }
    if (image->mono) {
        const uint8_t *bits = image->mono_xor + y * stride;

        for (uint32_t i = 0; i < count; i++) {
            over[i] = row_bit(bits, columns[i]) ? WHITE : BLACK;
        }
    } else {
        const GfxColor *colors = image->color + y * image->width;

        for (uint32_t i = 0; i < count; i++) {
            over[i] = colors[columns[i]];
        }
    }
}

/* The row of a strip that a group of the picture's rows makes, all of them ANDed. */
static void strip_rows(const GfxIconImage *image, uint32_t parts, const uint32_t *columns,
                       uint32_t count, uint32_t first, uint32_t rows, GfxColor *through,
                       GfxColor *over)
{
    strip_row(image, parts, columns, count, first, through, over);
    for (uint32_t row = 1; row < rows; row++) {
        GfxColor more_through[STRIP_COLUMNS];
        GfxColor more_over[STRIP_COLUMNS];

        strip_row(image, parts, columns, count, first + row, more_through, more_over);
        for (uint32_t i = 0; i < count; i++) {
            through[i] &= more_through[i];
            over[i] &= more_over[i];
        }
    }
}

/*
 * The column of a picture that is drawn at destination column @p index. A
 * monochrome one's shrink keeps the first of a group; the groups are the
 * others' where the picture is turned round, and begin with the column at or
 * past index * source / destination where it is not (Q119MDR icon: of 16
 * columns drawn as 15, one of the first four is lost only when upright).
 */
static uint32_t drawn_column(const GfxIconImage *image, uint32_t parts, uint32_t index,
                             uint32_t width)
{
    uint32_t first;
    uint32_t count;

    if (!image->mono || width >= image->width) {
        return kept(index, width, image->width, false);
    }
    if ((parts & (GFX_ICON_DRAW_MIRRORED | GFX_ICON_DRAW_FLIPPED)) == 0) {
        return (index * image->width + width - 1U) / width;
    }
    gfx_stretch_span(index, width, image->width, false, &first, &count);

    return first;
}

void gfx_icon_draw(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y, uint32_t width,
                   uint32_t height, const GfxIconImage *image, uint32_t parts,
                   const GfxBrush *ground, bool mono_destination)
{
    GfxRect limit = gfx_rect_intersect(*clip, gfx_surface_bounds(surface));
    bool as_stored = surface->plain && !mono_destination;

    if ((parts & (GFX_ICON_DRAW_MASK | GFX_ICON_DRAW_IMAGE)) == 0 || image->width == 0 ||
        image->height == 0) {
        return;
    }
    limit.left = x > limit.left ? x : limit.left;
    limit.top = y > limit.top ? y : limit.top;

    /* Counted from the picture's corner without a sign, as its size is, which may be any. */
    for (int32_t left = limit.left; left < limit.right; left += (int32_t) STRIP_COLUMNS) {
        uint32_t first = (uint32_t) left - (uint32_t) x;
        uint32_t columns[STRIP_COLUMNS];
        uint32_t count = 0;

        while (count < STRIP_COLUMNS && left + (int32_t) count < limit.right &&
               first + count < width) {
            uint32_t column = drawn_column(image, parts, first + count, width);

            columns[count] =
                (parts & GFX_ICON_DRAW_MIRRORED) != 0 ? image->width - 1U - column : column;
            count++;
        }
        for (int32_t at_y = limit.top; count != 0 && at_y < limit.bottom; at_y++) {
            uint32_t row = (uint32_t) at_y - (uint32_t) y;
            uint32_t *to = gfx_surface_row(surface, (uint32_t) at_y) + left;
            GfxColor through[STRIP_COLUMNS];
            GfxColor over[STRIP_COLUMNS];

            if (row >= height) {
                break;
            }

            uint32_t down = (parts & GFX_ICON_DRAW_FLIPPED) != 0 ? height - 1U - row : row;
            uint32_t from = 0;
            uint32_t rows = 1;

            if (image->mono && height < image->height) {
                gfx_stretch_span(down, height, image->height, false, &from, &rows);
            } else {
                from = kept(down, height, image->height, true);
            }
            strip_rows(image, parts, columns, count, from, rows, through, over);
            for (uint32_t i = 0; i < count; i++) {
                GfxColor under = to[i];

                if (ground != NULL) {
                    under = gfx_brush_at(ground, (int32_t) (first + i), (int32_t) row);
                } else if (!as_stored) {
                    under = gfx_surface_unpack(surface, under);
                }
                under = (under & through[i]) ^ over[i];
                to[i] = as_stored ? under
                                  : gfx_surface_pack(surface,
                                                     mono_destination ? gfx_mono_of(under) : under);
            }
        }
    }
}
