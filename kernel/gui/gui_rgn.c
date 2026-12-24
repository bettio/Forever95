/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993, 1994, 1995 Alexandre Julliard (functions marked "From Wine")
 * Copyright 1998 Huw Davies (functions marked "From Wine")
 * Copyright 1999 Alex Korobka (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "gui_rgn.h"

#include <stddef.h>

#include "libk.h"

/*
 * Bands are written one after another; once one is complete, it is folded
 * into the band before it if the two touch and have the same spans, which
 * is what keeps a region in its one form.
 */
typedef struct Builder
{
    GuiRgn *out;
    uint32_t count;
    uint32_t previous;
    uint32_t current;
    bool full;
} Builder;

static void builder_init(Builder *builder, GuiRgn *out)
{
    builder->out = out;
    builder->count = 0;
    builder->previous = 0;
    builder->current = 0;
    builder->full = false;
}

static void put(Builder *builder, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (builder->full || builder->count == builder->out->capacity) {
        builder->full = true;
        return;
    }

    RECT *rect = &builder->out->rects[builder->count++];

    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static bool same_spans(const RECT *a, const RECT *b, uint32_t count)
{
    for (uint32_t index = 0; index < count; index++) {
        if (a[index].left != b[index].left || a[index].right != b[index].right) {
            return false;
        }
    }

    return true;
}

static void finish_band(Builder *builder)
{
    if (builder->full) {
        return;
    }

    RECT *rects = builder->out->rects;
    uint32_t size = builder->count - builder->current;
    uint32_t previous_size = builder->current - builder->previous;

    if (size == 0) {
        return;
    }
    if (previous_size == size && rects[builder->previous].bottom == rects[builder->current].top &&
        same_spans(&rects[builder->previous], &rects[builder->current], size)) {
        for (uint32_t index = 0; index < size; index++) {
            rects[builder->previous + index].bottom = rects[builder->current + index].bottom;
        }
        builder->count = builder->current;
        return;
    }

    builder->previous = builder->current;
    builder->current = builder->count;
}

static void update_box(GuiRgn *rgn)
{
    RECT box = {0, 0, 0, 0};

    if (rgn->count > 0) {
        box = rgn->rects[0];
        box.bottom = rgn->rects[rgn->count - 1].bottom;
        for (uint32_t index = 1; index < rgn->count; index++) {
            if (rgn->rects[index].left < box.left) {
                box.left = rgn->rects[index].left;
            }
            if (rgn->rects[index].right > box.right) {
                box.right = rgn->rects[index].right;
            }
        }
    }

    rgn->box = box;
}

static bool builder_end(Builder *builder)
{
    GuiRgn *out = builder->out;

    out->count = builder->full ? 0U : builder->count;
    update_box(out);

    return !builder->full;
}

void gui_rgn_init(GuiRgn *rgn, RECT *storage, uint32_t capacity)
{
    rgn->rects = storage;
    rgn->capacity = capacity;
    rgn->count = 0;
    update_box(rgn);
}

static int32_t min_i32(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

static RECT normalized(RECT rect)
{
    RECT result = rect;

    if (result.left > result.right) {
        result.left = rect.right;
        result.right = rect.left;
    }
    if (result.top > result.bottom) {
        result.top = rect.bottom;
        result.bottom = rect.top;
    }

    return result;
}

bool gui_rgn_set_rect(GuiRgn *rgn, RECT rect)
{
    Builder builder;
    RECT shape = normalized(rect);

    builder_init(&builder, rgn);
    if (shape.left < shape.right && shape.top < shape.bottom) {
        put(&builder, shape.left, shape.top, shape.right, shape.bottom);
    }

    return builder_end(&builder);
}

/*
 * An ellipse leaves out the box's last column and row, as a rectangle
 * region leaves out its right and bottom edges, so it is W - 1 by H - 1.
 */
uint32_t gui_rgn_ellipse_rows(RECT box)
{
    RECT shape = normalized(box);
    int32_t height = shape.bottom - shape.top - 1;

    return height > 0 ? (uint32_t) height : 1U;
}

/*
 * A box whose corners are the quarters of an ellipse; an ellipse is the box
 * whose corners take all of it.
 *
 * Each row's inset from the box's left and from its right (Q36RGN's three
 * ellipses, 9x7, 30x20 and 120x80, 104 rows). The upper half is the ellipse
 * Wine draws, after Alois Zingl's algorithm, for the middle row down and
 * then mirrored. Each row of the lower half reaches a pixel further out on
 * both sides than the row the same distance from the top, but never past
 * the row above that one. PROVISIONAL: why Windows 95's lower half is wider
 * is not known; the rule holds every measured row. A box under 3 pixels in
 * either direction is a rectangle, as Wine makes it (unmeasured). PROVISIONAL
 * too: corners smaller than the box, whose straight sides go with the
 * ellipse's middle row, and corners given less than nothing, which leave the
 * box square.
 *
 * The rows are worked out in the region's own storage: the computed half's
 * insets in the lower rows' left, then every row's final inset in its right,
 * and only then the rectangles, written over them in order.
 */
/* From Wine's NtGdiCreateRoundRectRgn (win32u/region.c), changed December 2026. */
bool gui_rgn_set_round_rect(GuiRgn *rgn, RECT box, int32_t corner_width, int32_t corner_height)
{
    RECT shape = normalized(box);
    int32_t right = shape.right - 1;
    int32_t bottom = shape.bottom - 1;
    int32_t width = min_i32(corner_width, right - shape.left);
    int32_t height = min_i32(corner_height, bottom - shape.top);

    if (width < 2 || height < 2) {
        RECT rect = {shape.left, shape.top, right, bottom};

        return gui_rgn_set_rect(rgn, rect);
    }
    if ((uint32_t) height > rgn->capacity) {
        rgn->count = 0;
        update_box(rgn);
        return false;
    }

    RECT *rows = rgn->rects;
    int64_t a = width - 1;
    int64_t b = height - 1;
    int64_t odd = (height - 1) & 1;
    int64_t a_step = 8 * a * a;
    int64_t b_step = 8 * b * b;
    int64_t dx = 4 * b * b * (1 - a);
    int64_t dy = 4 * a * a * (1 + odd);
    int64_t error = dx + dy + a * a * odd;
    int32_t x = 0;
    int32_t y = height / 2;
    int32_t last = height - 1;

    for (int32_t row = y; row <= last; row++) {
        rows[row].left = 0;
    }
    while (x <= width / 2) {
        int64_t twice = 2 * error;

        if (twice >= dx) {
            x++;
            dx += b_step;
            error += dx;
        }
        if (twice <= dy) {
            y++;
            dy += a_step;
            error += dy;
            if (y <= last) {
                rows[y].left = x;
            }
        }
    }

    /* The symmetric inset of row k is the computed half's, k or its mirror. */
    for (int32_t row = height / 2; row <= last; row++) {
        int32_t from_bottom = last - row;
        int32_t next = from_bottom + 1;
        int32_t own = rows[row].left;
        int32_t inner = rows[next > last - next ? next : last - next].left;

        rows[row].right = own - 1 > inner ? own - 1 : inner;
    }
    for (int32_t row = 0; row < height / 2; row++) {
        rows[row].right = rows[last - row].left;
    }

    Builder builder;

    builder_init(&builder, rgn);
    /* The straight sides between the corners go with the lower half's first row. */
    int32_t straight = bottom - shape.top - height;

    for (int32_t row = 0; row <= last; row++) {
        int32_t inset = rows[row].right;
        int32_t top = shape.top + row + (row > height / 2 ? straight : 0);
        int32_t end = shape.top + row + 1 + (row >= height / 2 ? straight : 0);

        put(&builder, shape.left + inset, top, right - inset, end);
        finish_band(&builder);
    }

    return builder_end(&builder);
}

bool gui_rgn_set_ellipse(GuiRgn *rgn, RECT box)
{
    RECT shape = normalized(box);

    return gui_rgn_set_round_rect(rgn, shape, shape.right - shape.left, shape.bottom - shape.top);
}

/* The index just past the band that starts at @p start. */
static uint32_t band_end(const GuiRgn *rgn, uint32_t start)
{
    uint32_t end = start;

    while (end < rgn->count && rgn->rects[end].top == rgn->rects[start].top) {
        end++;
    }

    return end;
}

static bool holds(uint32_t mode, bool in_a, bool in_b)
{
    switch (mode) {
    case GUI_RGN_AND:
        return in_a && in_b;
    case GUI_RGN_OR:
        return in_a || in_b;
    case GUI_RGN_XOR:
        return in_a != in_b;
    case GUI_RGN_DIFF:
        return in_a && !in_b;
    default:
        return in_a;
    }
}

/*
 * One band's spans, from @p top to @p bottom: wherever the mode holds over
 * the two lists of spans, each in order and never touching within itself.
 */
static void merge_band(Builder *builder, int32_t top, int32_t bottom, const RECT *a,
                       uint32_t a_count, const RECT *b, uint32_t b_count, uint32_t mode)
{
    uint32_t i = 0;
    uint32_t j = 0;
    bool in_a = false;
    bool in_b = false;
    bool open = false;
    int32_t start = 0;

    while (i < a_count || j < b_count) {
        int32_t next_a = i < a_count ? (in_a ? a[i].right : a[i].left) : INT32_MAX;
        int32_t next_b = j < b_count ? (in_b ? b[j].right : b[j].left) : INT32_MAX;
        int32_t x = next_a < next_b ? next_a : next_b;

        if (next_a == x) {
            if (in_a) {
                i++;
            }
            in_a = !in_a;
        }
        if (next_b == x) {
            if (in_b) {
                j++;
            }
            in_b = !in_b;
        }

        bool inside = holds(mode, in_a, in_b);

        if (inside && !open) {
            open = true;
            start = x;
        } else if (!inside && open) {
            open = false;
            put(builder, start, top, x, bottom);
        }
    }
}

bool gui_rgn_combine(GuiRgn *out, const GuiRgn *a, const GuiRgn *b, uint32_t mode)
{
    if (mode == GUI_RGN_COPY) {
        return gui_rgn_copy(out, a);
    }

    Builder builder;
    uint32_t ia = 0;
    uint32_t ib = 0;
    int32_t y = INT32_MIN;

    builder_init(&builder, out);
    for (;;) {
        while (ia < a->count && a->rects[ia].bottom <= y) {
            ia = band_end(a, ia);
        }
        while (ib < b->count && b->rects[ib].bottom <= y) {
            ib = band_end(b, ib);
        }
        if (ia >= a->count && ib >= b->count) {
            break;
        }

        const RECT *band_a = ia < a->count ? &a->rects[ia] : NULL;
        const RECT *band_b = ib < b->count ? &b->rects[ib] : NULL;
        int32_t top = INT32_MAX;
        int32_t bottom = INT32_MAX;

        if (band_a != NULL) {
            top = band_a->top > y ? band_a->top : y;
        }
        if (band_b != NULL) {
            int32_t from = band_b->top > y ? band_b->top : y;

            top = from < top ? from : top;
        }
        if (band_a != NULL) {
            bottom = band_a->top > top ? band_a->top : band_a->bottom;
        }
        if (band_b != NULL) {
            int32_t edge = band_b->top > top ? band_b->top : band_b->bottom;

            bottom = edge < bottom ? edge : bottom;
        }

        uint32_t a_count = band_a != NULL && band_a->top <= top ? band_end(a, ia) - ia : 0U;
        uint32_t b_count = band_b != NULL && band_b->top <= top ? band_end(b, ib) - ib : 0U;

        merge_band(&builder, top, bottom, band_a, a_count, band_b, b_count, mode);
        finish_band(&builder);
        y = bottom;
    }

    return builder_end(&builder);
}

bool gui_rgn_copy(GuiRgn *out, const GuiRgn *source)
{
    if (out == source) {
        return true;
    }
    if (source->count > out->capacity) {
        out->count = 0;
        update_box(out);
        return false;
    }

    memcpy(out->rects, source->rects, source->count * sizeof(RECT));
    out->count = source->count;
    out->box = source->box;

    return true;
}

/*
 * Band by band down the pieces' edges: a band's spans are the pieces that
 * cover it, put in order and joined where they touch.
 */
bool gui_rgn_from_pieces(GuiRgn *out, const RECT *pieces, uint32_t count)
{
    Builder builder;
    int32_t y = INT32_MIN;

    builder_init(&builder, out);
    for (;;) {
        int32_t top = INT32_MAX;
        int32_t bottom = INT32_MAX;

        for (uint32_t index = 0; index < count; index++) {
            const RECT *piece = &pieces[index];

            if (piece->left < piece->right && piece->top < piece->bottom && piece->bottom > y) {
                int32_t from = piece->top > y ? piece->top : y;

                top = from < top ? from : top;
            }
        }
        if (top == INT32_MAX) {
            break;
        }
        for (uint32_t index = 0; index < count; index++) {
            const RECT *piece = &pieces[index];

            if (piece->left < piece->right && piece->top < piece->bottom && piece->bottom > top) {
                int32_t edge = piece->top > top ? piece->top : piece->bottom;

                bottom = edge < bottom ? edge : bottom;
            }
        }

        uint32_t first = builder.count;

        for (uint32_t index = 0; index < count; index++) {
            const RECT *piece = &pieces[index];

            if (piece->left < piece->right && piece->top <= top && piece->bottom > top) {
                put(&builder, piece->left, top, piece->right, bottom);
            }
        }
        if (builder.full) {
            break;
        }

        RECT *band = &out->rects[first];
        uint32_t size = builder.count - first;

        for (uint32_t index = 1; index < size; index++) {
            RECT moving = band[index];
            uint32_t at = index;

            while (at > 0 && band[at - 1].left > moving.left) {
                band[at] = band[at - 1];
                at--;
            }
            band[at] = moving;
        }

        uint32_t kept = 0;

        for (uint32_t index = 0; index < size; index++) {
            if (kept > 0 && band[kept - 1].right >= band[index].left) {
                if (band[index].right > band[kept - 1].right) {
                    band[kept - 1].right = band[index].right;
                }
            } else {
                band[kept++] = band[index];
            }
        }
        builder.count = first + kept;
        finish_band(&builder);
        y = bottom;
    }

    return builder_end(&builder);
}

void gui_rgn_offset(GuiRgn *rgn, int32_t dx, int32_t dy)
{
    for (uint32_t index = 0; index < rgn->count; index++) {
        rgn->rects[index].left += dx;
        rgn->rects[index].right += dx;
        rgn->rects[index].top += dy;
        rgn->rects[index].bottom += dy;
    }

    if (rgn->count != 0) {
        rgn->box.left += dx;
        rgn->box.right += dx;
        rgn->box.top += dy;
        rgn->box.bottom += dy;
    }
}

uint32_t gui_rgn_type(const GuiRgn *rgn)
{
    if (rgn->count == 0) {
        return GUI_RGN_NULL;
    }

    return rgn->count == 1 ? GUI_RGN_SIMPLE : GUI_RGN_COMPLEX;
}

bool gui_rgn_equal(const GuiRgn *a, const GuiRgn *b)
{
    if (a->count != b->count) {
        return false;
    }

    for (uint32_t index = 0; index < a->count; index++) {
        const RECT *x = &a->rects[index];
        const RECT *y = &b->rects[index];

        if (x->left != y->left || x->top != y->top || x->right != y->right ||
            x->bottom != y->bottom) {
            return false;
        }
    }

    return true;
}

bool gui_rgn_contains(const GuiRgn *rgn, int32_t x, int32_t y)
{
    for (uint32_t index = 0; index < rgn->count; index++) {
        const RECT *rect = &rgn->rects[index];

        if (x >= rect->left && x < rect->right && y >= rect->top && y < rect->bottom) {
            return true;
        }
    }

    return false;
}

bool gui_rgn_overlaps(const GuiRgn *rgn, RECT rect)
{
    for (uint32_t index = 0; index < rgn->count; index++) {
        const RECT *piece = &rgn->rects[index];

        if (rect.left < piece->right && rect.right > piece->left && rect.top < piece->bottom &&
            rect.bottom > piece->top) {
            return true;
        }
    }

    return false;
}
