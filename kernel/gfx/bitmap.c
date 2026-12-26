/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "bitmap.h"

#include "libk.h"

#include <stddef.h>

#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define BLACK GFX_RGB(0x00, 0x00, 0x00)
#define CHANNELS 0x00FFFFFFU

/* r + 2g + b of grey 127, the darkest grey Q52BMP2 found white. */
#define MONO_THRESHOLD 508U

static const GfxColor vga_colors[16] = {
    GFX_RGB(0, 0, 0),       GFX_RGB(128, 0, 0),   GFX_RGB(0, 128, 0),   GFX_RGB(128, 128, 0),
    GFX_RGB(0, 0, 128),     GFX_RGB(128, 0, 128), GFX_RGB(0, 128, 128), GFX_RGB(192, 192, 192),
    GFX_RGB(128, 128, 128), GFX_RGB(255, 0, 0),   GFX_RGB(0, 255, 0),   GFX_RGB(255, 255, 0),
    GFX_RGB(0, 0, 255),     GFX_RGB(255, 0, 255), GFX_RGB(0, 255, 255), GFX_RGB(255, 255, 255),
};

/*
 * A raster operation under one pattern colour, as what it makes of a source
 * word and a destination word: base, with the bits turned over that source
 * has where the source is set, destination where the destination is, and
 * both where the two are. Every one of the 256 operations is such a sum, so
 * one short loop does them all, a word at a time (ADR-781).
 */
typedef struct
{
    uint32_t base;
    uint32_t source;
    uint32_t destination;
    uint32_t both;
} BltRule;

/* The products of an operation's sum that one of its inputs is in, and SRCCOPY's only one. */
#define TERMS_OF_DESTINATION 0xAAU
#define TERMS_OF_SOURCE 0xCCU
#define TERMS_OF_PATTERN 0xF0U
#define TERMS_OF_SRCCOPY 0x04U

/*
 * The products of its inputs that an operation is the exclusive or of: bit
 * n for the product of those n names, the destination by 1, the source by 2
 * and the pattern by 4. The product of none, bit 0's, is every bit set.
 */
static uint32_t rop_terms(uint8_t index)
{
    uint32_t terms = index;

    terms ^= (terms & 0x55U) << 1;
    terms ^= (terms & 0x33U) << 2;
    terms ^= (terms & 0x0FU) << 4;

    return terms;
}

/* The two products of @p terms that only the pattern tells apart, under its colour. */
static uint32_t under_pattern(uint32_t terms, GfxColor pattern)
{
    return ((terms & 0x01U) != 0 ? CHANNELS : 0U) ^
           ((terms & 0x10U) != 0 ? pattern & CHANNELS : 0U);
}

static BltRule rule_of(uint32_t terms, GfxColor pattern)
{
    return (BltRule) {
        .base = under_pattern(terms, pattern),
        .source = under_pattern(terms >> 2, pattern),
        .destination = under_pattern(terms >> 1, pattern),
        .both = under_pattern(terms >> 3, pattern),
    };
}

static GfxColor rule_result(const BltRule *rule, GfxColor source, GfxColor destination)
{
    return rule->base ^ (source & rule->source) ^
           (destination & (rule->destination ^ (source & rule->both)));
}

GfxColor gfx_rop3(uint8_t index, GfxColor pattern, GfxColor source, GfxColor destination)
{
    BltRule rule = rule_of(rop_terms(index), pattern);

    return rule_result(&rule, source, destination);
}

bool gfx_rop3_uses_source(uint8_t index)
{
    return (rop_terms(index) & TERMS_OF_SOURCE) != 0;
}

bool gfx_rop3_uses_pattern(uint8_t index)
{
    return (rop_terms(index) & TERMS_OF_PATTERN) != 0;
}

bool gfx_rop3_uses_destination(uint8_t index)
{
    return (rop_terms(index) & TERMS_OF_DESTINATION) != 0;
}

bool gfx_mono_is_white(GfxColor color)
{
    uint32_t weight = GFX_COLOR_RED(color) + 2U * GFX_COLOR_GREEN(color) + GFX_COLOR_BLUE(color);

    return weight >= MONO_THRESHOLD;
}

GfxColor gfx_mono_of(GfxColor color)
{
    return gfx_mono_is_white(color) ? WHITE : BLACK;
}

void gfx_mono_quantize(GfxSurface *surface, GfxRect rect)
{
    rect = gfx_rect_intersect(rect, gfx_surface_bounds(surface));

    for (int32_t y = rect.top; y < rect.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);

        for (int32_t x = rect.left; x < rect.right; x++) {
            GfxColor color = gfx_surface_unpack(surface, row[x]);

            row[x] = gfx_surface_pack(surface, gfx_mono_of(color));
        }
    }
}

void gfx_brush_solid(GfxBrush *brush, GfxColor color)
{
    brush->patterned = false;
    brush->color = color & CHANNELS;
    brush->origin_x = 0;
    brush->origin_y = 0;
}

void gfx_brush_bits(GfxBrush *brush, const uint8_t rows[GFX_PATTERN_SIZE], GfxColor one,
                    GfxColor zero)
{
    brush->patterned = true;
    brush->color = zero & CHANNELS;
    brush->origin_x = 0;
    brush->origin_y = 0;
    for (uint32_t y = 0; y < GFX_PATTERN_SIZE; y++) {
        for (uint32_t x = 0; x < GFX_PATTERN_SIZE; x++) {
            bool set = (rows[y] & (0x80U >> x)) != 0;

            brush->cells[y * GFX_PATTERN_SIZE + x] = (set ? one : zero) & CHANNELS;
        }
    }
}

/*
 * The order an ordered dither lights the cells of an 8x8 pattern in, each
 * cell's place in it: a pattern with n cells white has those below n.
 */
static const uint8_t dither_order[GFX_PATTERN_SIZE][GFX_PATTERN_SIZE] = {
    {0, 32, 8, 40, 2, 34, 10, 42},  {48, 16, 56, 24, 50, 18, 58, 26},
    {12, 44, 4, 36, 14, 46, 6, 38}, {60, 28, 52, 20, 62, 30, 54, 22},
    {3, 35, 11, 43, 1, 33, 9, 41},  {51, 19, 59, 27, 49, 17, 57, 25},
    {15, 47, 7, 39, 13, 45, 5, 37}, {63, 31, 55, 23, 61, 29, 53, 21},
};

/*
 * A solid brush on a monochrome surface is a pattern of black and white,
 * as Windows 95 realizes one there: of its 64 cells, (I + 1) / 4 are
 * white, I being the colour's grey, (R + 2G + B) / 4, in the ordered
 * dither's order, but for a quarter and three quarters, which take the
 * diagonals every fourth cell of a row lights or darkens. That fits all 28
 * greys of Paint's black-and-white colour box (run 12's PA35) and
 * Q100GSHP's red and blue, a quarter white; the levels neither showed are
 * PROVISIONAL.
 */
void gfx_brush_dithered(GfxBrush *brush, GfxColor color)
{
    uint32_t grey =
        (GFX_COLOR_RED(color) + 2U * GFX_COLOR_GREEN(color) + GFX_COLOR_BLUE(color)) / 4U;
    uint32_t white = (grey + 1U) >> 2;

    brush->patterned = true;
    brush->color = color & CHANNELS;
    brush->origin_x = 0;
    brush->origin_y = 0;
    for (uint32_t y = 0; y < GFX_PATTERN_SIZE; y++) {
        for (uint32_t x = 0; x < GFX_PATTERN_SIZE; x++) {
            bool lit;

            if (white == GFX_PATTERN_SIZE * GFX_PATTERN_SIZE / 4U) {
                lit = (x + 2U * y) % 4U == 0U;
            } else if (white == GFX_PATTERN_SIZE * GFX_PATTERN_SIZE * 3U / 4U) {
                lit = (x + 2U * y) % 4U != 2U;
            } else {
                lit = dither_order[y][x] < white;
            }
            brush->cells[y * GFX_PATTERN_SIZE + x] = lit ? WHITE : BLACK;
        }
    }
}

bool gfx_hatch_rows(uint32_t style, uint8_t rows[GFX_PATTERN_SIZE])
{
    static const uint8_t hatches[GFX_HATCH_STYLES][GFX_PATTERN_SIZE] = {
        {0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00},
        {0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08},
        {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01},
        {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80},
        {0x08, 0x08, 0x08, 0x08, 0xFF, 0x08, 0x08, 0x08},
        {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81},
    };

    if (style >= GFX_HATCH_STYLES) {
        return false;
    }
    for (uint32_t row = 0; row < GFX_PATTERN_SIZE; row++) {
        rows[row] = hatches[style][row];
    }

    return true;
}

GfxColor gfx_brush_at(const GfxBrush *brush, int32_t x, int32_t y)
{
    if (!brush->patterned) {
        return brush->color;
    }

    uint32_t column = (uint32_t) (x - brush->origin_x) & (GFX_PATTERN_SIZE - 1U);
    uint32_t row = (uint32_t) (y - brush->origin_y) & (GFX_PATTERN_SIZE - 1U);

    return brush->cells[row * GFX_PATTERN_SIZE + column];
}

static GfxColor colour_to_mono(const GfxSource *source, GfxColor raw)
{
    switch (source->to_mono) {
    case GfxMonoWeighted:
        return gfx_mono_of(raw);
    case GfxMonoSum:
        return GFX_COLOR_RED(raw) + GFX_COLOR_GREEN(raw) + GFX_COLOR_BLUE(raw) >=
                       GFX_MONO_SUM_THRESHOLD
                   ? WHITE
                   : BLACK;
    case GfxMonoKey:
    default:
        return (raw & CHANNELS) == (source->key & CHANNELS) ? WHITE : BLACK;
    }
}

/* A source pixel as the destination sees it, once its kind has been resolved. */
static GfxColor source_color(const GfxSource *source, GfxColor raw, bool destination_mono)
{
    if (source->mono) {
        if (destination_mono) {
            return gfx_mono_of(raw);
        }
        return gfx_mono_is_white(raw) ? source->one : source->zero;
    }
    if (destination_mono) {
        return colour_to_mono(source, raw);
    }

    return raw & CHANNELS;
}

static GfxColor pattern_color(const GfxBrush *brush, int32_t x, int32_t y, bool destination_mono)
{
    if (brush == NULL) {
        return BLACK;
    }

    GfxColor color = gfx_brush_at(brush, x, y);

    return destination_mono ? gfx_mono_of(color) : color;
}

/* Pixels made ready at once, so that what holds them on the stack stays small. */
#define RUN_PIXELS 64U

/* What a source that is not there gives. */
static const GfxColor black_run[RUN_PIXELS];

/* A row's rules: one for all of it, or one for each column of an 8 by 8 pattern, by x % 8. */
typedef struct
{
    BltRule rules[GFX_PATTERN_SIZE];
    uint32_t count;
} RowRules;

static void row_rules(RowRules *row, uint32_t terms, const GfxBrush *brush, int32_t y,
                      bool destination_mono)
{
    bool patterned = brush != NULL && brush->patterned && (terms & TERMS_OF_PATTERN) != 0;

    row->count = patterned ? GFX_PATTERN_SIZE : 1U;
    for (uint32_t x = 0; x < row->count; x++) {
        row->rules[x] = rule_of(terms, pattern_color(brush, (int32_t) x, y, destination_mono));
    }
}

/* At most RUN_PIXELS pixels laid from (x, y) on, with as many colours of the source. */
static void lay_run(GfxSurface *surface, int32_t x, int32_t y, uint32_t count,
                    const GfxColor *source, const RowRules *row, bool mono)
{
    uint32_t *stored = gfx_surface_row(surface, (uint32_t) y) + x;
    GfxColor unpacked[RUN_PIXELS];
    GfxColor *to = surface->plain ? stored : unpacked;

    if (!surface->plain) {
        for (uint32_t i = 0; i < count; i++) {
            unpacked[i] = gfx_surface_unpack(surface, stored[i]);
        }
    }
    for (uint32_t first = 0; first < row->count && first < count; first++) {
        const BltRule *rule = &row->rules[((uint32_t) x + first) & (row->count - 1U)];

        for (uint32_t i = first; i < count; i += row->count) {
            to[i] = rule_result(rule, source[i], to[i]);
        }
    }
    if (mono) {
        for (uint32_t i = 0; i < count; i++) {
            to[i] = gfx_mono_of(to[i]);
        }
    }
    if (!surface->plain) {
        for (uint32_t i = 0; i < count; i++) {
            stored[i] = gfx_surface_pack(surface, unpacked[i]);
        }
    }
}

/* The colours a run of a blit takes from its source: its stored pixels, or @p run made of them. */
static const GfxColor *source_run(const GfxBlt *blt, bool as_stored, int32_t x, int32_t y,
                                  uint32_t count, GfxColor run[RUN_PIXELS])
{
    const GfxSource *source = blt->source;
    const uint32_t *stored =
        gfx_surface_row(source->surface, (uint32_t) (y + blt->source_dy)) + (x + blt->source_dx);

    if (as_stored) {
        return stored;
    }
    for (uint32_t i = 0; i < count; i++) {
        run[i] = source_color(source, gfx_surface_unpack(source->surface, stored[i]),
                              blt->destination_mono);
    }

    return run;
}

void gfx_blt(const GfxBlt *blt)
{
    uint32_t terms = rop_terms(blt->rop);
    bool uses_source =
        (terms & TERMS_OF_SOURCE) != 0 && blt->source != NULL && blt->source->surface != NULL;
    GfxRect area = gfx_rect_intersect(blt->rect, blt->clip);

    area = gfx_rect_intersect(area, gfx_surface_bounds(blt->destination));
    if (uses_source) {
        GfxRect bounds = gfx_surface_bounds(blt->source->surface);

        bounds.left -= blt->source_dx;
        bounds.right -= blt->source_dx;
        bounds.top -= blt->source_dy;
        bounds.bottom -= blt->source_dy;
        area = gfx_rect_intersect(area, bounds);
    }
    if (gfx_rect_is_empty(area)) {
        return;
    }

    /*
     * On one surface, walk away from where the source lies, so that no
     * pixel is read after it has been written: row by row, and along one
     * row run by run, each read whole before it is laid.
     */
    bool same = uses_source && blt->source->surface->pixels == blt->destination->pixels;
    bool upward = same && blt->source_dy < 0;
    bool along = same && blt->source_dy == 0 && blt->source_dx != 0;
    bool leftward = along && blt->source_dx < 0;
    bool as_stored =
        uses_source && blt->source->surface->plain && !blt->source->mono && !blt->destination_mono;
    bool copies = terms == TERMS_OF_SRCCOPY && as_stored && blt->destination->plain;
    uint32_t span = (uint32_t) (area.right - area.left);
    RowRules rules;

    row_rules(&rules, terms, blt->brush, area.top, blt->destination_mono);
    if (rules.count == 1U && (terms & (TERMS_OF_SOURCE | TERMS_OF_DESTINATION)) == 0) {
        gfx_fill_rect(blt->destination, NULL, area, rules.rules[0].base);
        return;
    }

    for (int32_t step = 0; step < area.bottom - area.top; step++) {
        int32_t y = upward ? area.bottom - 1 - step : area.top + step;
        GfxColor run[RUN_PIXELS];
        uint32_t count;

        if (copies) {
            memmove(gfx_surface_row(blt->destination, (uint32_t) y) + area.left,
                    source_run(blt, true, area.left, y, span, run), span * GFX_BYTES_PER_PIXEL);
            continue;
        }
        if (rules.count != 1U) {
            row_rules(&rules, terms, blt->brush, y, blt->destination_mono);
        }
        for (uint32_t done = 0; done < span; done += count) {
            count = span - done < RUN_PIXELS ? span - done : RUN_PIXELS;

            int32_t x =
                leftward ? area.right - (int32_t) (done + count) : area.left + (int32_t) done;

            lay_run(blt->destination, x, y, count,
                    uses_source ? source_run(blt, as_stored && !along, x, y, count, run)
                                : black_run,
                    &rules, blt->destination_mono);
        }
    }
}

/* The first pixel of a source that a shrink gives to destination pixel @p index or a later one. */
static uint32_t shrink_first(uint32_t index, uint32_t destination, uint32_t source, uint32_t begins)
{
    if (index == 0) {
        return 0;
    }

    return (index * source - begins + destination - 1U) / destination;
}

void gfx_stretch_span(uint32_t index, uint32_t destination, uint32_t source, bool rows,
                      uint32_t *first, uint32_t *count)
{
    uint32_t smaller = destination < source ? destination : source;
    uint32_t begins = smaller / 2U;

    /* One pixel of the smaller side has nothing to begin with. */
    if (!rows && begins > 0) {
        begins--;
    }
    if (destination < source) {
        *first = shrink_first(index, destination, source, begins);
        *count = shrink_first(index + 1U, destination, source, begins) - *first;
        return;
    }

    *first = (index * source + begins) / destination;
    *count = 1;
}

static uint32_t magnitude(int64_t value)
{
    return (uint32_t) (value < 0 ? -value : value);
}

/*
 * One axis of a stretch: where it goes, and where its source is. The numbers
 * are a program's, any that 32 bits hold, and it is their sums that are held
 * against the source's edges: so 64 bits here.
 */
typedef struct
{
    int64_t at;
    int64_t extent;
    int64_t source_at;
    int64_t source_extent;
    /* The source surface's size along the axis. */
    int64_t size;
    bool rows;
    /* All of a group's pixels are asked for, not the last alone. */
    bool whole_groups;
    /* The source is taken pixel by pixel, its size only one from the destination's. */
    bool copied;
} StretchAxis;

/* The source's pixels one of the destination's takes along an axis. */
typedef struct
{
    uint32_t first;
    uint32_t count;
} StretchGroup;

static int64_t last_along(int64_t at, int64_t extent)
{
    return extent < 0 ? at + extent + 1 : at + extent - 1;
}

static bool axis_turned(const StretchAxis *axis)
{
    return (axis->source_extent < 0) != (axis->extent < 0);
}

/*
 * An axis begun at its other end. A stretch's columns are counted from the
 * destination's left and its rows along the source, whichever of the two is
 * turned round (Q119MDR bitblt, Q100GCLP flipst).
 */
static void begin_at_other_end(StretchAxis *axis)
{
    axis->at = last_along(axis->at, axis->extent);
    axis->source_at = last_along(axis->source_at, axis->source_extent);
    axis->extent = -axis->extent;
    axis->source_extent = -axis->source_extent;
}

static bool axis_shrinks(const StretchAxis *axis)
{
    return magnitude(axis->source_extent) > magnitude(axis->extent);
}

/* Whether an axis's two sizes are the same or one pixel apart, and it is not turned. */
static bool nearly_even(const StretchAxis *axis)
{
    uint32_t to = magnitude(axis->extent);
    uint32_t from = magnitude(axis->source_extent);

    return !axis_turned(axis) && to <= from + 1U && from <= to + 1U;
}

static bool on_surface(const StretchAxis *axis, int64_t at)
{
    return at >= 0 && at < axis->size;
}

static bool source_on_surface(const StretchAxis *axis)
{
    return on_surface(axis, axis->source_at) &&
           on_surface(axis, last_along(axis->source_at, axis->source_extent));
}

/*
 * What the destination's pixel @p to takes along an axis. Past the source's
 * edge there is nothing to take, and the pixel stays as it was: false. But
 * where a source is turned round, the pixel just past its edge is the edge's
 * once more (Q119MDR from). PROVISIONAL: none further out was measured, and
 * in two of the fifteen copies that were it is another row's: in one turned
 * from left to right at its own size, the edge's a row further down.
 */
static bool group_of(const StretchAxis *axis, int32_t to, StretchGroup *group_out)
{
    uint32_t index = (uint32_t) (axis->extent < 0 ? axis->at - to : to - axis->at);
    bool back = axis->source_extent < 0;
    uint32_t offset;
    uint32_t count;

    if (axis->copied) {
        uint32_t last = magnitude(axis->source_extent) - 1U;

        offset = index < last ? index : last;
        count = 1;
    } else {
        gfx_stretch_span(index, magnitude(axis->extent), magnitude(axis->source_extent), axis->rows,
                         &offset, &count);
    }

    int64_t first =
        back ? axis->source_at - (int64_t) (offset + count - 1U) : axis->source_at + offset;

    if (!axis->whole_groups) {
        first = back ? first : first + count - 1;
        count = 1;
    }
    if (!on_surface(axis, first)) {
        if (!axis_turned(axis) || first < -1 || first > axis->size) {
            return false;
        }
        first = first < 0 ? 0 : axis->size - 1;
    }
    group_out->first = (uint32_t) first;
    group_out->count = count;

    return true;
}

/*
 * The colours of a run of the destination's pixels, each from its column's
 * group of the source and its row's. A group is one pixel but in a shrink
 * that puts all of its pixels together.
 */
static void stretch_run(const GfxStretch *stretch, const StretchGroup *columns, uint32_t count,
                        StretchGroup rows, bool whole_groups, GfxColor *run)
{
    const GfxSurface *from = stretch->source->surface;
    const uint32_t *stored = gfx_surface_row(from, rows.first);

    for (uint32_t i = 0; i < count; i++) {
        run[i] = stored[columns[i].first];
    }
    for (uint32_t i = 0; !from->plain && i < count; i++) {
        run[i] = gfx_surface_unpack(from, run[i]);
    }
    /* The first of a group once more does nothing to it. */
    for (uint32_t row = 0; whole_groups && row < rows.count; row++) {
        stored = gfx_surface_row(from, rows.first + row);
        for (uint32_t i = 0; i < count; i++) {
            for (uint32_t more = 0; more < columns[i].count; more++) {
                GfxColor next = gfx_surface_unpack(from, stored[columns[i].first + more]);

                run[i] = stretch->mode == GFX_STRETCH_ORSCANS ? run[i] | next : run[i] & next;
            }
        }
    }
}

/* A strip of a stretch: @p count columns of the destination from @p x on, down all its rows. */
static void stretch_strip(const GfxStretch *stretch, uint32_t terms, const StretchAxis *down,
                          GfxRect area, int32_t x, const StretchGroup *columns, uint32_t count)
{
    GfxSurface *to = stretch->destination;
    bool mono = stretch->source->mono || stretch->destination_mono;
    bool copies = terms == TERMS_OF_SRCCOPY && !mono && to->plain;
    RowRules rules;

    row_rules(&rules, terms, stretch->brush, area.top, stretch->destination_mono);
    for (int32_t y = area.top; y < area.bottom; y++) {
        GfxColor run[RUN_PIXELS];
        StretchGroup rows;

        if (!group_of(down, y, &rows)) {
            continue;
        }
        if (copies) {
            stretch_run(stretch, columns, count, rows, down->whole_groups,
                        gfx_surface_row(to, (uint32_t) y) + x);
            continue;
        }
        stretch_run(stretch, columns, count, rows, down->whole_groups, run);
        for (uint32_t i = 0; mono && i < count; i++) {
            run[i] = source_color(stretch->source, run[i], stretch->destination_mono);
        }
        if (rules.count != 1U) {
            row_rules(&rules, terms, stretch->brush, y, stretch->destination_mono);
        }
        lay_run(to, x, y, count, run, &rules, stretch->destination_mono);
    }
}

void gfx_stretch(const GfxStretch *stretch)
{
    uint32_t terms = rop_terms(stretch->rop);
    const GfxSurface *from = stretch->source != NULL ? stretch->source->surface : NULL;
    bool uses_source = (terms & TERMS_OF_SOURCE) != 0 && from != NULL;
    int32_t left = stretch->width < 0 ? stretch->x + stretch->width + 1 : stretch->x;
    int32_t top = stretch->height < 0 ? stretch->y + stretch->height + 1 : stretch->y;
    GfxRect cover = gfx_rect(left, top, left + (int32_t) magnitude(stretch->width),
                             top + (int32_t) magnitude(stretch->height));

    if (uses_source && (stretch->source_width == 0 || stretch->source_height == 0)) {
        return;
    }
    if (!uses_source ||
        (stretch->source_width == stretch->width && stretch->source_height == stretch->height)) {
        GfxBlt blt = {stretch->destination,
                      stretch->destination_mono,
                      cover,
                      stretch->clip,
                      stretch->source,
                      stretch->source_x - stretch->x,
                      stretch->source_y - stretch->y,
                      stretch->brush,
                      stretch->rop};

        gfx_blt(&blt);
        return;
    }

    StretchAxis across = {.at = stretch->x,
                          .extent = stretch->width,
                          .source_at = stretch->source_x,
                          .source_extent = stretch->source_width,
                          .size = from->width};
    StretchAxis down = {.at = stretch->y,
                        .extent = stretch->height,
                        .source_at = stretch->source_y,
                        .source_extent = stretch->source_height,
                        .size = from->height,
                        .rows = true};
    bool whole = (axis_shrinks(&across) || axis_shrinks(&down)) &&
                 (stretch->mode == GFX_STRETCH_ANDSCANS || stretch->mode == GFX_STRETCH_ORSCANS);

    if ((axis_shrinks(&across) && !source_on_surface(&across)) ||
        (axis_shrinks(&down) && !source_on_surface(&down))) {
        return;
    }
    across.whole_groups = whole;
    down.whole_groups = whole;
    /*
     * A stretch by one pixel is none: the source is copied as it is, its
     * last pixel once more where one is missing (Q66GDI c2to1, c3to2, c2to3,
     * r2to1, r3to2; PROVISIONAL: no longer side was measured, nor one axis
     * like that beside a real stretch).
     */
    across.copied = nearly_even(&across) && nearly_even(&down);
    down.copied = across.copied;
    if (stretch->width < 0) {
        begin_at_other_end(&across);
    }
    if (stretch->source_height < 0) {
        begin_at_other_end(&down);
    }

    GfxRect area = gfx_rect_intersect(gfx_rect_intersect(cover, stretch->clip),
                                      gfx_surface_bounds(stretch->destination));

    /* In strips as wide as a run, so that where a column comes from is worked out once. */
    for (int32_t x = area.left; x < area.right;) {
        StretchGroup columns[RUN_PIXELS];
        uint32_t count = 0;

        while (count < RUN_PIXELS && x + (int32_t) count < area.right &&
               group_of(&across, x + (int32_t) count, &columns[count])) {
            count++;
        }
        if (count != 0) {
            stretch_strip(stretch, terms, &down, area, x, columns, count);
        }
        x += count != 0 ? (int32_t) count : 1;
    }
}

uint32_t gfx_ddb_stride(uint32_t width, uint32_t bits)
{
    return ((width * bits + 15U) / 16U) * 2U;
}

uint32_t gfx_dib_stride(uint32_t width, uint32_t bits)
{
    return ((width * bits + 31U) / 32U) * 4U;
}

/* A pixel set in a decoded RLE row, if it is inside the bitmap. */
static void rle_put(uint8_t *out, uint32_t stride, uint32_t bits, uint32_t width, uint32_t height,
                    uint32_t x, uint32_t y, uint32_t index)
{
    uint8_t *at;

    if (x >= width || y >= height) {
        return;
    }
    if (bits == 8U) {
        out[y * stride + x] = (uint8_t) index;
        return;
    }
    at = &out[y * stride + x / 2U];
    *at = (x & 1U) == 0 ? (uint8_t) ((*at & 0x0FU) | (index << 4))
                        : (uint8_t) ((*at & 0xF0U) | (index & 0x0FU));
}

bool gfx_rle_decode(const uint8_t *in, uint32_t in_size, uint32_t bits, uint32_t width,
                    uint32_t height, uint8_t *out, uint32_t stride)
{
    uint32_t at = 0;
    uint32_t x = 0;
    uint32_t y = 0;

    while (at + 2U <= in_size) {
        uint32_t count = in[at];
        uint32_t value = in[at + 1U];

        at += 2U;
        if (count != 0) {
            for (uint32_t index = 0; index < count; index++) {
                uint32_t pixel = bits == 8U          ? value
                                 : (index & 1U) == 0 ? value >> 4
                                                     : value & 0x0FU;

                rle_put(out, stride, bits, width, height, x++, y, pixel);
            }
        } else if (value == 0) {
            x = 0;
            y++;
        } else if (value == 1) {
            return true;
        } else if (value == 2) {
            if (at + 2U > in_size) {
                return false;
            }
            x += in[at];
            y += in[at + 1U];
            at += 2U;
        } else {
            uint32_t bytes = bits == 8U ? value : (value + 1U) / 2U;

            if (at + bytes > in_size) {
                return false;
            }
            for (uint32_t index = 0; index < value; index++) {
                uint32_t pixel = bits == 8U          ? in[at + index]
                                 : (index & 1U) == 0 ? in[at + index / 2U] >> 4
                                                     : in[at + index / 2U] & 0x0FU;

                rle_put(out, stride, bits, width, height, x++, y, pixel);
            }
            at += (bytes + 1U) & ~1U;
        }
    }

    /* A stream may end with its last line rather than an end of bitmap. */
    return at == in_size;
}

static uint32_t expand_five(uint32_t value)
{
    return value == 31U ? 255U : value << 3;
}

/* A bit-field channel of @p width bits read back: the middle of its step, but 0 stays black. */
static uint32_t field_read(uint32_t value, uint32_t width)
{
    uint32_t level = (value + 1U) << (8U - width);

    if (value == 0) {
        return 0;
    }

    return level > 255U ? 255U : level;
}

/* A channel stored in @p width bits: the step whose middle is nearest. */
static uint32_t field_write(uint32_t channel, uint32_t width)
{
    uint32_t half = 1U << (7U - width);

    return channel < half ? 0U : (channel - half) >> (8U - width);
}

/* The colour an index of 1, 4 or 8 bits stands for: past the table, black. */
static GfxColor indexed_color(const GfxRowFormat *format, uint32_t index)
{
    return format->table != NULL && index < format->table_count ? format->table[index] & CHANNELS
                                                                : BLACK;
}

GfxColor gfx_row_read(const uint8_t *row, uint32_t x, const GfxRowFormat *format)
{
    switch (format->bits) {
    case 1:
        return indexed_color(format, (row[x / 8U] >> (7U - x % 8U)) & 1U);
    case 4:
        return indexed_color(format, (row[x / 2U] >> ((x % 2U) != 0 ? 0U : 4U)) & 0x0FU);
    case 8:
        return indexed_color(format, row[x]);
    case 16: {
        uint32_t word = (uint32_t) row[x * 2U] | ((uint32_t) row[x * 2U + 1U] << 8);

        if (format->fields == GfxFields565) {
            return GFX_RGB(field_read((word >> 11) & 31U, 5U), field_read((word >> 5) & 63U, 6U),
                           field_read(word & 31U, 5U));
        }
        if (format->fields == GfxFields555) {
            return GFX_RGB(field_read((word >> 10) & 31U, 5U), field_read((word >> 5) & 31U, 5U),
                           field_read(word & 31U, 5U));
        }

        return GFX_RGB(expand_five((word >> 10) & 31U), expand_five((word >> 5) & 31U),
                       expand_five(word & 31U));
    }
    case 24:
        return GFX_RGB(row[x * 3U + 2U], row[x * 3U + 1U], row[x * 3U]);
    case 32:
        return GFX_RGB(row[x * 4U + 2U], row[x * 4U + 1U], row[x * 4U]);
    default:
        return BLACK;
    }
}

uint32_t gfx_row_index(const GfxRowFormat *format, GfxColor color)
{
    int32_t red = (int32_t) GFX_COLOR_RED(color);
    int32_t green = (int32_t) GFX_COLOR_GREEN(color);
    int32_t blue = (int32_t) GFX_COLOR_BLUE(color);
    uint32_t best = 0;
    uint32_t best_distance = UINT32_MAX;

    if (format->table == NULL || format->table_count == 0) {
        return 0;
    }
    if (format->table_count == 2 && (format->table[0] & CHANNELS) == BLACK &&
        (format->table[1] & CHANNELS) == WHITE) {
        return gfx_mono_is_white(color) ? 1U : 0U;
    }

    /* A channel at a time: most colours are too far by the first already. */
    for (uint32_t index = 0; index < format->table_count && best_distance != 0; index++) {
        GfxColor entry = format->table[index];
        int32_t gap = green - (int32_t) GFX_COLOR_GREEN(entry);
        uint32_t distance = (uint32_t) (gap * gap);

        if (distance >= best_distance) {
            continue;
        }
        gap = red - (int32_t) GFX_COLOR_RED(entry);
        distance += (uint32_t) (gap * gap);
        if (distance >= best_distance) {
            continue;
        }
        gap = blue - (int32_t) GFX_COLOR_BLUE(entry);
        distance += (uint32_t) (gap * gap);
        if (distance < best_distance) {
            best = index;
            best_distance = distance;
        }
    }

    return best;
}

/* A turn of GfxFoundColors, in a key's top byte: a colour kept in an earlier one is forgotten. */
#define FOUND_TURN 0x01000000U

/* As many colours as a table has fill half the places, so a search for a free one always ends. */
#define FOUND_MOST (GFX_FOUND_PLACES / 2U)

void gfx_found_forget(GfxFoundColors *found)
{
    found->count = 0;
    found->turn += FOUND_TURN;
    if (found->turn == 0) {
        memset(found->keys, 0, sizeof(found->keys));
        found->turn = FOUND_TURN;
    }
}

/* What gfx_row_index says of a colour, asked once a turn. */
static uint32_t found_index(const GfxRowFormat *format, GfxColor color, GfxFoundColors *found)
{
    color &= CHANNELS;

    /* Every channel has a part in it, so a ramp's colours and a cube's all lie apart. */
    uint32_t first = (color + (color >> 5) + (color >> 11)) % GFX_FOUND_PLACES;
    uint32_t place = first;

    while (found->keys[place] != (color | found->turn)) {
        if ((found->keys[place] & ~CHANNELS) == found->turn) {
            place = (place + 1U) % GFX_FOUND_PLACES;
            continue;
        }
        if (found->count == FOUND_MOST) {
            gfx_found_forget(found);
            place = first;
        }
        found->indexes[place] = (uint8_t) gfx_row_index(format, color);
        found->keys[place] = color | found->turn;
        found->count++;
    }

    return found->indexes[place];
}

/* What a pixel of 1, 4 or 8 bits holds of an index: one bit, whether it is the first. */
static uint32_t kept_index(uint32_t bits, uint32_t index)
{
    if (bits == 1U) {
        return index != 0 ? 1U : 0U;
    }

    return index & ((1U << bits) - 1U);
}

static void put_index(uint8_t *row, uint32_t x, uint32_t bits, uint32_t index)
{
    if (bits == 8U) {
        row[x] = (uint8_t) index;
    } else {
        uint32_t shift = 8U - bits - (x * bits) % 8U;
        uint32_t mask = ((1U << bits) - 1U) << shift;
        uint8_t *byte = &row[x * bits / 8U];

        *byte = (uint8_t) ((*byte & ~mask) | (index << shift));
    }
}

void gfx_row_write(uint8_t *row, uint32_t x, const GfxRowFormat *format, GfxColor color)
{
    uint32_t red = GFX_COLOR_RED(color);
    uint32_t green = GFX_COLOR_GREEN(color);
    uint32_t blue = GFX_COLOR_BLUE(color);

    switch (format->bits) {
    case 1:
    case 4:
    case 8:
        put_index(row, x, format->bits, kept_index(format->bits, gfx_row_index(format, color)));
        break;
    case 16: {
        uint32_t word = ((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3);

        if (format->fields == GfxFields565) {
            word = (field_write(red, 5U) << 11) | (field_write(green, 6U) << 5) |
                   field_write(blue, 5U);
        } else if (format->fields == GfxFields555) {
            word = (field_write(red, 5U) << 10) | (field_write(green, 5U) << 5) |
                   field_write(blue, 5U);
        }
        row[x * 2U] = (uint8_t) word;
        row[x * 2U + 1U] = (uint8_t) (word >> 8);
        break;
    }
    case 24:
        row[x * 3U] = (uint8_t) blue;
        row[x * 3U + 1U] = (uint8_t) green;
        row[x * 3U + 2U] = (uint8_t) red;
        break;
    case 32:
        row[x * 4U] = (uint8_t) blue;
        row[x * 4U + 1U] = (uint8_t) green;
        row[x * 4U + 2U] = (uint8_t) red;
        break;
    default:
        break;
    }
}

void gfx_row_read_run(const uint8_t *row, uint32_t first, uint32_t count,
                      const GfxRowFormat *format, GfxColor *out)
{
    uint32_t done = 0;

    if (format->bits == 8U && format->table != NULL) {
        const GfxColor *table = format->table;
        const uint8_t *in = row + first;
        uint32_t colors = format->table_count;

        /* A full table has a colour for every byte. */
        for (; colors > UINT8_MAX && done < count; done++) {
            out[done] = table[in[done]] & CHANNELS;
        }
        for (; done < count; done++) {
            out[done] = in[done] < colors ? table[in[done]] & CHANNELS : BLACK;
        }
    } else if (format->bits == 24U || format->bits == 32U) {
        uint32_t step = format->bits / 8U;
        const uint8_t *in = row + first * step;

        /* By words: past three bytes lies the next pixel's first, so the last goes by itself. */
        for (; done + 1U < count; done++, in += step) {
            out[done] = ((GfxColor) in[0] | ((GfxColor) in[1] << 8) | ((GfxColor) in[2] << 16) |
                         ((GfxColor) in[3] << 24)) &
                        CHANNELS;
        }
    }
    for (; done < count; done++) {
        out[done] = gfx_row_read(row, first + done, format);
    }
}

void gfx_row_write_run(uint8_t *row, uint32_t first, uint32_t count, const GfxRowFormat *format,
                       const GfxColor *colors, GfxFoundColors *found)
{
    if (format->bits == 24U || format->bits == 32U) {
        uint32_t step = format->bits / 8U;
        uint8_t *out = row + first * step;

        for (uint32_t i = 0; i < count; i++, out += step) {
            out[0] = (uint8_t) colors[i];
            out[1] = (uint8_t) (colors[i] >> 8);
            out[2] = (uint8_t) (colors[i] >> 16);
        }
        return;
    }
    if (format->bits == 16U) {
        for (uint32_t i = 0; i < count; i++) {
            gfx_row_write(row, first + i, format, colors[i]);
        }
        return;
    }

    GfxColor before = 0;
    uint32_t kept = 0;

    for (uint32_t i = 0; i < count; i++) {
        GfxColor color = colors[i];

        /* Most of a drawing's pixels are of the colour before them. */
        if (i == 0 || color != before) {
            before = color;
            kept = kept_index(format->bits, found_index(format, color, found));
        }
        put_index(row, first + i, format->bits, kept);
    }
}

/* What a row of fewer than 24 bits a pixel gives back of a colour. */
static GfxColor settled_color(const GfxRowFormat *format, GfxColor color, GfxFoundColors *found)
{
    if (format->bits == 16U) {
        uint8_t kept[2];

        gfx_row_write(kept, 0, format, color);

        return gfx_row_read(kept, 0, format);
    }

    return indexed_color(format, kept_index(format->bits, found_index(format, color, found)));
}

void gfx_row_settle(GfxColor *colors, uint32_t count, const GfxRowFormat *format,
                    GfxFoundColors *found)
{
    GfxColor before = 0;
    GfxColor settled = 0;

    if (format->bits >= 24U) {
        return;
    }
    for (uint32_t i = 0; i < count; i++) {
        GfxColor color = colors[i];

        if (i == 0 || color != before) {
            before = color;
            settled = settled_color(format, color, found);
        }
        colors[i] = settled;
    }
}

/* The cube's red and green levels: i * 0x20, the top one pushed to 0xFF. */
static uint32_t cube_level(uint32_t level)
{
    return level == 7U ? 0xFFU : level * 0x20U;
}

uint32_t gfx_dib_default_table(uint32_t bits, GfxColor table[GFX_DIB_TABLE_MAX])
{
    static const uint32_t blue_levels[4] = {0x00, 0x40, 0x80, 0xFF};

    switch (bits) {
    case 1:
        table[0] = BLACK;
        table[1] = WHITE;
        return 2;
    case 4:
        for (uint32_t index = 0; index < 16; index++) {
            table[index] = vga_colors[index];
        }
        return 16;
    case 8:
        for (uint32_t index = 0; index < 256; index++) {
            table[index] = GFX_RGB(cube_level((index >> 5) & 7U), cube_level((index >> 2) & 7U),
                                   blue_levels[index & 3U]);
        }
        return 256;
    default:
        return 0;
    }
}
