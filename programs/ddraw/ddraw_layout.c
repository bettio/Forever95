/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_layout.h"

#include <stddef.h>

#define LOCK_FLAGS                                                                                 \
    (DDRAW_LOCK_WAIT | DDRAW_LOCK_READONLY | DDRAW_LOCK_WRITEONLY | DDRAW_LOCK_NOSYSLOCK)

/*
 * Rows start on four bytes, as a DIB's do. PROVISIONAL until Q106SURF's
 * pitches, widths 1 to 20 and on both sides of 32, 64 ... 640 at each depth.
 */
bool ddraw_layout_make(uint32_t width, uint32_t height, uint32_t bytes_per_pixel,
                       DdrawLayout *layout)
{
    uint32_t pitch;

    if (width == 0 || height == 0 || width > DDRAW_LAYOUT_SIDE_MAX ||
        height > DDRAW_LAYOUT_SIDE_MAX || bytes_per_pixel == 0 || bytes_per_pixel > 4U) {
        return false;
    }
    pitch = (width * bytes_per_pixel + 3U) & ~3U;
    if (pitch > DDRAW_LAYOUT_BYTES_MAX / height) {
        return false;
    }
    layout->width = width;
    layout->height = height;
    layout->bytes_per_pixel = bytes_per_pixel;
    layout->pitch = pitch;
    layout->size = pitch * height;
    return true;
}

bool ddraw_layout_rect_inside(const DdrawLayout *layout, const DdrawRect *rect)
{
    return rect->left >= 0 && rect->top >= 0 && rect->left < rect->right &&
           rect->top < rect->bottom && (uint32_t) rect->right <= layout->width &&
           (uint32_t) rect->bottom <= layout->height;
}

uint32_t ddraw_layout_offset(const DdrawLayout *layout, int32_t x, int32_t y)
{
    return (uint32_t) y * layout->pitch + (uint32_t) x * layout->bytes_per_pixel;
}

/*
 * One lock at a time, of the whole surface or of a part. A second, a part
 * outside the surface or an event to wait on are refused. PROVISIONAL until
 * Q106SURF's lock cases: DirectX 3 may take parts that do not overlap.
 */
ddraw_lock_answer_t ddraw_lock_take(DdrawLockState *state, const DdrawLayout *layout,
                                    const DdrawRect *rect, uint32_t flags, uint32_t *offset)
{
    if ((flags & ~LOCK_FLAGS) != 0) {
        return DdrawLockBadFlags;
    }
    if (rect != NULL && !ddraw_layout_rect_inside(layout, rect)) {
        return DdrawLockBadRect;
    }
    if (state->locked) {
        return DdrawLockBusy;
    }
    state->locked = true;
    state->offset = rect != NULL ? ddraw_layout_offset(layout, rect->left, rect->top) : 0;
    *offset = state->offset;
    return DdrawLockTaken;
}

/* NULL gives back the one lock there is; a pointer must be the one it handed out. */
ddraw_unlock_answer_t ddraw_lock_give(DdrawLockState *state, bool named, bool inside,
                                      uint32_t offset)
{
    if (!state->locked) {
        return DdrawUnlockNotLocked;
    }
    if (named && (!inside || offset != state->offset)) {
        return DdrawUnlockWrongPointer;
    }
    state->locked = false;
    return DdrawUnlockDone;
}
