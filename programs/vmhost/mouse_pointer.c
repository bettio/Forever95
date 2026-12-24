/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The pointer as D3MOU read it back from Windows 95's screen in 04h, 06h, 0Dh,
 * 12h and 13h (ADR-367): each pixel its old colour or 0, by the first mask,
 * then turned by 0Fh, by the second. In 04h the masks are two bits a pixel,
 * so that a shape is eight wide there. In VESA's modes nothing is drawn, and
 * a program has a pointer of its own.
 */
#include "mouse_pointer.h"

#include <stdbool.h>
#include <stdint.h>

#include "vga_memory.h"

#define MODE_CGA_4 0x04U
#define MODE_CGA_4_GREY 0x05U
#define MODE_256 0x13U
#define MODE_VESA 0xFFU
#define TURNS 0x0FU

/*
 * How many bits of a mask a pixel has, 0 in a mode with no pointer: text's,
 * where the desktop's is seen, VESA's, and one a program has made of 13h
 * (PROVISIONAL: the driver knows the BIOS's modes alone).
 */
static uint32_t mask_bits(const DosMouse *mouse, const Video *video)
{
    if (!mouse->pixels || mouse->mode == MODE_VESA ||
        (mouse->mode == MODE_256 && vga_has_planes(&video->card))) {
        return 0;
    }

    return mouse->mode == MODE_CGA_4 || mouse->mode == MODE_CGA_4_GREY ? 2U : 1U;
}

/* Whether the pixel @p column and @p row of the shape, at @p left and @p top, is on the picture. */
static bool on_picture(const DosMouse *mouse, int32_t left, int32_t top, uint32_t column,
                       uint32_t row)
{
    int32_t x = left + (int32_t) column;
    int32_t y = top + (int32_t) row;

    return x >= 0 && y >= 0 && x < mouse->width / mouse->step && y < mouse->height;
}

static uint8_t covered(const DosMouse *mouse, uint32_t bits, uint32_t column, uint32_t row,
                       uint8_t old)
{
    uint32_t shift = MOUSE_SHAPE - bits * (column + 1U);
    uint32_t stays = ((uint32_t) mouse->stays[row] >> shift) & ((1U << bits) - 1U);
    uint32_t turned = ((uint32_t) mouse->turned[row] >> shift) & ((1U << bits) - 1U);

    if (bits > 1U) {
        return (uint8_t) ((old & stays) ^ turned);
    }

    return (uint8_t) ((stays != 0 ? old : 0U) ^ (turned != 0 ? TURNS : 0U));
}

static void draw(MousePointer *pointer, const DosMouse *mouse, Video *video, Vm *vm, uint32_t bits)
{
    for (uint32_t row = 0; row < MOUSE_SHAPE; row++) {
        for (uint32_t column = 0; column < MOUSE_SHAPE / bits; column++) {
            if (!on_picture(mouse, pointer->left, pointer->top, column, row)) {
                continue;
            }

            uint32_t x = (uint32_t) pointer->left + column;
            uint32_t y = (uint32_t) pointer->top + row;
            uint8_t old = video_pixel(video, vm, x, y);

            pointer->under[row][column] = old;
            video_pixel_set(video, vm, x, y, covered(mouse, bits, column, row, old));
        }
    }
    pointer->drawn = true;
}

void pointer_lift(MousePointer *pointer, const DosMouse *mouse, Video *video, Vm *vm)
{
    uint32_t bits = mask_bits(mouse, video);

    for (uint32_t row = 0; pointer->drawn && bits != 0 && row < MOUSE_SHAPE; row++) {
        for (uint32_t column = 0; column < MOUSE_SHAPE / bits; column++) {
            if (on_picture(mouse, pointer->left, pointer->top, column, row)) {
                video_pixel_set(video, vm, (uint32_t) pointer->left + column,
                                (uint32_t) pointer->top + row, pointer->under[row][column]);
            }
        }
    }
    pointer->drawn = false;
}

void pointer_follow(MousePointer *pointer, const DosMouse *mouse, Video *video, Vm *vm)
{
    uint32_t bits = mask_bits(mouse, video);
    bool seen = bits != 0 && mouse->shown >= 0;
    int32_t left = seen ? mouse->x / mouse->step - mouse->spot_x / (int32_t) bits : 0;
    int32_t top = mouse->y - mouse->spot_y;

    if (pointer->drawn == seen &&
        (!seen || (pointer->left == left && pointer->top == top &&
                   pointer->shapes == mouse->shapes))) {
        return;
    }
    pointer_lift(pointer, mouse, video, vm);
    if (seen) {
        pointer->left = left;
        pointer->top = top;
        pointer->shapes = mouse->shapes;
        draw(pointer, mouse, video, vm, bits);
    }
}
