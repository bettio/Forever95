/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A blit cut to rectangles: what two of them share, and pieces of a copy, a
 * keyed copy and a stretch that together draw what the whole one draws, with
 * the pixels between them left alone.
 */

#include "host_test.h"

#include "ddraw_clip.h"

#include <string.h>

#define CLIP_SIDE 12U
#define CLIP_UNDER 0xEEU

static uint8_t clip_from[8 * 8];
static uint8_t clip_whole[CLIP_SIDE * CLIP_SIDE];
static uint8_t clip_pieces[CLIP_SIDE * CLIP_SIDE];

static DdrawView clip_view(uint8_t *pixels, uint32_t pitch, uint32_t width, uint32_t height)
{
    DdrawView view = {pixels, pitch, width, height, 1};

    return view;
}

static void test_meet(void)
{
    DdrawRect a = {-5, 2, 10, 20};
    DdrawRect b = {3, -4, 30, 9};
    DdrawRect beside = {10, 2, 12, 20};
    DdrawRect shared;

    host_expect("they meet", ddraw_clip_meet(&a, &b, &shared));
    host_expect("what they share",
                shared.left == 3 && shared.top == 2 && shared.right == 10 && shared.bottom == 9);
    host_expect("an edge is no pixel", !ddraw_clip_meet(&a, &beside, &shared));
}

/* Pieces of a copy of @p width by @p height against the whole one drawn at once. */
static void test_pieces(const char *name, uint32_t width, uint32_t height, const DdrawKey *key)
{
    static const DdrawRect pieces[] = {{0, 0, 5, 3}, {5, 1, 9, 9}, {1, 4, 4, 11}};
    DdrawView from = clip_view(clip_from, 8, 8, 8);
    DdrawView whole = clip_view(clip_whole, CLIP_SIDE, width, height);
    bool same = true;

    memset(clip_whole, CLIP_UNDER, sizeof(clip_whole));
    memset(clip_pieces, CLIP_UNDER, sizeof(clip_pieces));
    ddraw_blit_stretch(&whole, &from, key);
    for (uint32_t index = 0; index < sizeof(pieces) / sizeof(pieces[0]); index++) {
        DdrawRect all = {0, 0, (int32_t) width, (int32_t) height};
        DdrawRect at;
        DdrawView piece;

        if (!ddraw_clip_meet(&pieces[index], &all, &at)) {
            continue;
        }
        piece =
            clip_view(clip_pieces + (uint32_t) at.top * CLIP_SIDE + (uint32_t) at.left, CLIP_SIDE,
                      (uint32_t) (at.right - at.left), (uint32_t) (at.bottom - at.top));
        ddraw_clip_copy(&piece, (uint32_t) at.left, (uint32_t) at.top, width, height, &from, key);
    }
    for (int32_t y = 0; y < (int32_t) CLIP_SIDE; y++) {
        for (int32_t x = 0; x < (int32_t) CLIP_SIDE; x++) {
            uint32_t at = (uint32_t) y * CLIP_SIDE + (uint32_t) x;
            bool inside = false;

            for (uint32_t index = 0; index < sizeof(pieces) / sizeof(pieces[0]); index++) {
                inside = inside || (x >= pieces[index].left && x < pieces[index].right &&
                                    y >= pieces[index].top && y < pieces[index].bottom);
            }
            same = same && clip_pieces[at] == (inside ? clip_whole[at] : CLIP_UNDER);
        }
    }
    host_expect(name, same);
}

void test_ddraw_clip(void)
{
    DdrawKey key = {0x12, 0x12, 0xFF};

    for (uint32_t index = 0; index < sizeof(clip_from); index++) {
        clip_from[index] = (uint8_t) index;
    }
    test_meet();
    test_pieces("a copy", 8, 8, NULL);
    test_pieces("a keyed copy", 8, 8, &key);
    test_pieces("a stretch", 12, 11, NULL);
    test_pieces("a keyed stretch", 11, 12, &key);
    test_pieces("a shrink", 5, 6, NULL);
}
