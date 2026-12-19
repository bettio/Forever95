/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A surface's layout and its lock: rows on four bytes, the sizes refused,
 * the parts a lock hands out, and the lock's rules.
 */

#include "host_test.h"

#include "ddraw_layout.h"

#include <stddef.h>

static void test_make(void)
{
    DdrawLayout layout;

    host_expect("1 by 1", ddraw_layout_make(1, 1, 1, &layout));
    host_expect_u32("a byte's row", layout.pitch, 4);
    host_expect_u32("a byte's size", layout.size, 4);
    host_expect("3 by 1 at 3 bytes", ddraw_layout_make(3, 1, 3, &layout));
    host_expect_u32("nine bytes' row", layout.pitch, 12);
    host_expect("5 by 2", ddraw_layout_make(5, 2, 1, &layout));
    host_expect_u32("five bytes' row", layout.pitch, 8);
    host_expect_u32("two rows", layout.size, 16);
    host_expect("640 by 480 at 2 bytes", ddraw_layout_make(640, 480, 2, &layout));
    host_expect_u32("its row", layout.pitch, 1280);
    host_expect_u32("its size", layout.size, 614400);
    host_expect_u32("its width", layout.width, 640);
    host_expect_u32("its height", layout.height, 480);
    host_expect_u32("its pixel", layout.bytes_per_pixel, 2);
    host_expect("the most bytes", ddraw_layout_make(2048, 2048, 4, &layout));
    host_expect_u32("16 MiB", layout.size, DDRAW_LAYOUT_BYTES_MAX);
}

static void test_refused(void)
{
    DdrawLayout layout = {7, 7, 7, 7, 7};

    host_expect("no width", !ddraw_layout_make(0, 1, 1, &layout));
    host_expect("no height", !ddraw_layout_make(1, 0, 1, &layout));
    host_expect("too wide", !ddraw_layout_make(DDRAW_LAYOUT_SIDE_MAX + 1U, 1, 1, &layout));
    host_expect("too tall", !ddraw_layout_make(1, DDRAW_LAYOUT_SIDE_MAX + 1U, 1, &layout));
    host_expect("no bytes", !ddraw_layout_make(1, 1, 0, &layout));
    host_expect("five bytes", !ddraw_layout_make(1, 1, 5, &layout));
    host_expect("a row past the most", !ddraw_layout_make(2048, 2049, 4, &layout));
    host_expect("the largest sides", !ddraw_layout_make(8192, 8192, 4, &layout));
    host_expect_u32("nothing written", layout.pitch, 7);
}

static void test_rect(void)
{
    DdrawLayout layout;
    DdrawRect whole = {0, 0, 16, 8};
    DdrawRect part = {3, 2, 5, 4};
    DdrawRect past_right = {0, 0, 17, 8};
    DdrawRect past_bottom = {0, 0, 16, 9};
    DdrawRect inverted = {5, 2, 3, 4};
    DdrawRect empty = {3, 2, 3, 4};
    DdrawRect negative = {-1, 0, 4, 4};
    DdrawRect negative_top = {0, -1, 4, 4};
    DdrawRect no_rows = {3, 2, 5, 2};

    ddraw_layout_make(16, 8, 2, &layout);
    host_expect("whole", ddraw_layout_rect_inside(&layout, &whole));
    host_expect("a part", ddraw_layout_rect_inside(&layout, &part));
    host_expect("past the right", !ddraw_layout_rect_inside(&layout, &past_right));
    host_expect("past the bottom", !ddraw_layout_rect_inside(&layout, &past_bottom));
    host_expect("inverted", !ddraw_layout_rect_inside(&layout, &inverted));
    host_expect("empty", !ddraw_layout_rect_inside(&layout, &empty));
    host_expect("negative", !ddraw_layout_rect_inside(&layout, &negative));
    host_expect("a negative top", !ddraw_layout_rect_inside(&layout, &negative_top));
    host_expect("no rows", !ddraw_layout_rect_inside(&layout, &no_rows));
    host_expect_u32("a part's offset", ddraw_layout_offset(&layout, 3, 2), 2 * 32 + 3 * 2);
}

static void test_lock(void)
{
    DdrawLayout layout;
    DdrawLockState state = {false, 0};
    DdrawRect part = {3, 2, 5, 4};
    DdrawRect outside = {3, 2, 17, 4};
    uint32_t offset = 99;

    ddraw_layout_make(16, 8, 2, &layout);
    host_expect_u32("the whole", ddraw_lock_take(&state, &layout, NULL, DDRAW_LOCK_WAIT, &offset),
                    DdrawLockTaken);
    host_expect_u32("from its start", offset, 0);
    host_expect_u32("again", ddraw_lock_take(&state, &layout, NULL, 0, &offset), DdrawLockBusy);
    host_expect_u32("a part while locked", ddraw_lock_take(&state, &layout, &part, 0, &offset),
                    DdrawLockBusy);
    host_expect_u32("an event while locked",
                    ddraw_lock_take(&state, &layout, NULL, DDRAW_LOCK_EVENT, &offset),
                    DdrawLockBadFlags);
    host_expect_u32("outside while locked", ddraw_lock_take(&state, &layout, &outside, 0, &offset),
                    DdrawLockBadRect);
    host_expect_u32("given back", ddraw_lock_give(&state, false, false, 0), DdrawUnlockDone);
    host_expect_u32("not locked", ddraw_lock_give(&state, false, false, 0), DdrawUnlockNotLocked);

    host_expect_u32("a part", ddraw_lock_take(&state, &layout, &part, 0, &offset), DdrawLockTaken);
    host_expect_u32("its offset", offset, 2 * 32 + 3 * 2);
    host_expect_u32("another pointer", ddraw_lock_give(&state, true, true, 0),
                    DdrawUnlockWrongPointer);
    host_expect_u32("outside the surface", ddraw_lock_give(&state, true, false, offset),
                    DdrawUnlockWrongPointer);
    host_expect_u32("its own", ddraw_lock_give(&state, true, true, offset), DdrawUnlockDone);

    offset = 99;
    host_expect_u32("outside", ddraw_lock_take(&state, &layout, &outside, 0, &offset),
                    DdrawLockBadRect);
    host_expect_u32("an event", ddraw_lock_take(&state, &layout, NULL, DDRAW_LOCK_EVENT, &offset),
                    DdrawLockBadFlags);
    host_expect_u32("a flag of no one's", ddraw_lock_take(&state, &layout, NULL, 0x4U, &offset),
                    DdrawLockBadFlags);
    host_expect("still unlocked", !state.locked);
    host_expect_u32("nothing handed out", offset, 99);
    host_expect_u32(
        "wait, no system lock",
        ddraw_lock_take(&state, &layout, NULL, DDRAW_LOCK_WAIT | DDRAW_LOCK_NOSYSLOCK, &offset),
        DdrawLockTaken);
    ddraw_lock_give(&state, false, false, 0);
    host_expect_u32("read only",
                    ddraw_lock_take(&state, &layout, NULL, DDRAW_LOCK_READONLY, &offset),
                    DdrawLockTaken);
    ddraw_lock_give(&state, false, false, 0);
    host_expect_u32("write only",
                    ddraw_lock_take(&state, &layout, NULL, DDRAW_LOCK_WRITEONLY, &offset),
                    DdrawLockTaken);
}

void test_ddraw_layout(void)
{
    test_make();
    test_refused();
    test_rect();
    test_lock();
}
