/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_caps.h"

/* DDCAPS's flags as DirectX 3 numbers them. */
#define CAPS_BLT 0x00000040U
#define CAPS_BLTSTRETCH 0x00000200U
#define CAPS_PALETTE 0x00008000U
#define CAPS_READSCANLINE 0x00020000U
#define CAPS_COLORKEY 0x00400000U
#define CAPS_BLTCOLORFILL 0x04000000U
#define CAPS_BANKSWITCHED 0x08000000U
#define CAPS_CANBLTSYSMEM 0x80000000U
#define CAPS2_CERTIFIED 0x00000001U
#define CKEY_SRCBLT 0x00000200U
#define PALETTE_4BIT 0x00000001U
#define PALETTE_8BIT 0x00000004U
#define PALETTE_ALLOW256 0x00000040U
#define CKEY_SRCBLTCLRSPACE 0x00000400U
#define FX_BLTSHRINKX 0x00000400U
#define FX_BLTSHRINKY 0x00001000U
#define FX_BLTSTRETCHX 0x00004000U
#define FX_BLTSTRETCHY 0x00010000U
#define SURFACE_BACKBUFFER 0x00000004U
#define SURFACE_COMPLEX 0x00000008U
#define SURFACE_FLIP 0x00000010U
#define SURFACE_FRONTBUFFER 0x00000020U
#define SURFACE_OFFSCREENPLAIN 0x00000040U
#define SURFACE_PRIMARYSURFACE 0x00000200U
#define SURFACE_SYSTEMMEMORY 0x00000800U
#define SURFACE_VIDEOMEMORY 0x00004000U

#define SURFACE_CHAIN                                                                              \
    (SURFACE_BACKBUFFER | SURFACE_COMPLEX | SURFACE_FLIP | SURFACE_FRONTBUFFER |                   \
     SURFACE_OFFSCREENPLAIN | SURFACE_PRIMARYSURFACE)

/* The largest side a mode of ours has; keeps the screen's bytes in 32 bits. */
#define SIDE_MAX 8192U

bool ddraw_caps_size_taken(uint32_t size)
{
    return size == DDRAW_CAPS_SIZE_DX3 || size == DDRAW_CAPS_SIZE_DX5;
}

/* A word past the program's DDCAPS is not written. */
static void set_word(uint32_t *words, uint32_t count, uint32_t index, uint32_t value)
{
    if (index < count) {
        words[index] = value;
    }
}

/*
 * The driver answers as a card with no blitter of its own: bank-switched,
 * its scan line readable, so every blit is DirectDraw's emulation, whose
 * caps say what ours does: fills, copies, stretches, source keys and
 * palettes, from system memory too. PROVISIONAL until Q106DDRW's DirectX 3 trace, which
 * prints every word of both.
 */
void ddraw_caps_fill(ddraw_caps_kind_t kind, uint32_t size, uint32_t video_total,
                     uint32_t video_free, uint32_t *words)
{
    uint32_t count = size / 4U;

    if (count > DDRAW_CAPS_WORDS) {
        count = DDRAW_CAPS_WORDS;
    }
    for (uint32_t index = 0; index < count; index++) {
        words[index] = 0;
    }
    set_word(words, count, DDRAW_CAPS_WORD_SIZE, size);
    if (kind == DdrawCapsDriver) {
        set_word(words, count, DDRAW_CAPS_WORD_CAPS, CAPS_BANKSWITCHED | CAPS_READSCANLINE);
        set_word(words, count, DDRAW_CAPS_WORD_CAPS2, CAPS2_CERTIFIED);
        set_word(words, count, DDRAW_CAPS_WORD_VIDEO_TOTAL, video_total);
        set_word(words, count, DDRAW_CAPS_WORD_VIDEO_FREE, video_free);
        set_word(words, count, DDRAW_CAPS_WORD_SURFACE_CAPS, SURFACE_CHAIN | SURFACE_VIDEOMEMORY);
        return;
    }
    set_word(words, count, DDRAW_CAPS_WORD_CAPS,
             CAPS_BLT | CAPS_BLTSTRETCH | CAPS_PALETTE | CAPS_COLORKEY | CAPS_BLTCOLORFILL |
                 CAPS_CANBLTSYSMEM);
    set_word(words, count, DDRAW_CAPS_WORD_PAL_CAPS,
             PALETTE_4BIT | PALETTE_8BIT | PALETTE_ALLOW256);
    set_word(words, count, DDRAW_CAPS_WORD_CKEY_CAPS, CKEY_SRCBLT | CKEY_SRCBLTCLRSPACE);
    set_word(words, count, DDRAW_CAPS_WORD_FX_CAPS,
             FX_BLTSHRINKX | FX_BLTSHRINKY | FX_BLTSTRETCHX | FX_BLTSTRETCHY);
    set_word(words, count, DDRAW_CAPS_WORD_SURFACE_CAPS, SURFACE_CHAIN | SURFACE_SYSTEMMEMORY);
}

/*
 * PROVISIONAL: the card's memory (the VBE BIOS's figure, @p card) less the
 * screen's bytes; 4 MiB, the reference's Cirrus, where that is not known (0),
 * until Q106DDRW's traces say how much DirectX 3 counts.
 */
uint32_t ddraw_caps_video_total(uint32_t card, uint32_t width, uint32_t height, uint32_t bytes)
{
    uint32_t total = card != 0 ? card : DDRAW_VIDEO_MEMORY;
    uint32_t screen;

    if (width > SIDE_MAX || height > SIDE_MAX || bytes > 4U) {
        return 0;
    }
    screen = width * height * bytes;
    return screen < total ? total - screen : 0;
}
