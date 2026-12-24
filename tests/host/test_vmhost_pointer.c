/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The mouse driver's pointer in the graphics modes (ADR-367), beside what
 * D3MOU's lines hold: the picture's edges, the shape's own middle, what the
 * program draws over it, an area that hides it, and a mode set under it.
 */
#include <string.h>

#include "bios.h"
#include "host_test.h"
#include "mouse.h"
#include "mouse_pointer.h"
#include "vga_memory.h"
#include "video.h"
#include "video_window.h"
#include "vmhost_fake.h"

#define SEQUENCER 0x3C4U
#define SHAPE_SEGMENT 0x3000U
#define SHAPE 0x30000U
#define HANDLER_AT 0x0100U
/* What a program paints the picture with, and it turned by the driver. */
#define BACK 0x21U
#define TURNED (BACK ^ 0x0FU)
#define WHITE 0x0FU

static VmhostFake pointer_fake;
static Vm pointer_vm;
static Video pointer_video;
static DosMouse pointer_mouse;
static MousePointer pointer_drawn;
static uint8_t pointer_memory[VGA_CARD_MEMORY];

static uint32_t pointer_counts(void *context)
{
    (void) context;

    return 0;
}

static uint8_t *pointer_ram(void *context, uint32_t size)
{
    (void) context;
    (void) size;

    return pointer_memory;
}

static bool pointer_window(void *context, uint32_t offset)
{
    (void) context;
    (void) offset;

    return true;
}

static const VideoHost pointer_host = {pointer_counts, pointer_ram, pointer_window, NULL, NULL};

/* INT 10h as DOSHOST has it: a mode set with the pointer taken off before it. */
static void pointer_mode(uint16_t mode)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = mode;
    host_expect("00h sets a mode", video_sets_mode(&regs));
    pointer_lift(&pointer_drawn, &pointer_mouse, &pointer_video, &pointer_vm);
    host_expect("a mode set", video_call(&pointer_video, &pointer_vm, &regs));
    mouse_follow_mode(&pointer_mouse, &pointer_vm);
    pointer_follow(&pointer_drawn, &pointer_mouse, &pointer_video, &pointer_vm);
}

static GuestRegs pointer_int(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = ax;
    regs.ebx = bx;
    regs.ecx = cx;
    regs.edx = dx;
    regs.es = SHAPE_SEGMENT;
    host_expect("a call of the driver's",
                mouse_call(&pointer_mouse, &pointer_vm, &regs, HANDLER_AT));
    pointer_follow(&pointer_drawn, &pointer_mouse, &pointer_video, &pointer_vm);

    return regs;
}

static uint8_t pointer_at(uint32_t x, uint32_t y)
{
    return pointer_fake.memory[0xA0000U + y * 320U + x];
}

/* How many pixels of 13h's picture are not as the program painted them. */
static uint32_t pointer_pixels(void)
{
    uint32_t count = 0;

    for (uint32_t at = 0; at < 320U * 200U; at++) {
        count += pointer_fake.memory[0xA0000U + at] != BACK ? 1U : 0U;
    }

    return count;
}

static void pointer_start(void)
{
    vmhost_fake_start(&pointer_vm, &pointer_fake, NULL, 0);
    memset(pointer_memory, 0, sizeof(pointer_memory));
    memset(&pointer_drawn, 0, sizeof(pointer_drawn));
    host_expect("the BIOS laid", bios_start(&pointer_vm));
    host_expect("the screen started",
                video_start(&pointer_video, &pointer_vm, &pointer_host, NULL));
    mouse_start(&pointer_mouse, &pointer_vm);
    pointer_mode(0x13);
    memset(&pointer_fake.memory[0xA0000U], BACK, 320U * 200U);
}

static void pointer_edges(void)
{
    pointer_start();
    host_expect_u32("hidden at first", pointer_pixels(), 0);
    (void) pointer_int(0x0001, 0, 0, 0);
    host_expect_u32("the arrow's 98 pixels", pointer_pixels(), 98);
    host_expect_u32("black at the pointer's place", pointer_at(160, 100), 0);
    host_expect_u32("white inside", pointer_at(161, 102), WHITE);

    /* Nothing of it goes round to the next row or the first one. */
    (void) pointer_int(0x0004, 0, 636, 198);
    host_expect_u32("the two columns and rows on the picture", pointer_pixels(), 3);
    host_expect_u32("the last row's", pointer_at(319, 199), 0);
    host_expect_u32("not the first row's", pointer_at(0, 199), BACK);

    /* A place asked for again changes nothing: what a program drew over the pointer stays. */
    pointer_fake.memory[0xA0000U + 199U * 320U + 319U] = 7;
    (void) pointer_int(0x0003, 0, 0, 0);
    host_expect_u32("drawn over", pointer_at(319, 199), 7);
    (void) pointer_int(0x0002, 0, 0, 0);
    host_expect_u32("all put back", pointer_pixels(), 0);
}

static void pointer_shapes(void)
{
    uint16_t shape[2U * MOUSE_SHAPE];

    /* Its first column is turned and nothing else, the ninth on the pointer's place. */
    for (uint32_t row = 0; row < MOUSE_SHAPE; row++) {
        shape[row] = 0xFFFF;
        shape[MOUSE_SHAPE + row] = 0x8000;
    }
    pointer_start();
    memcpy(&pointer_fake.memory[SHAPE], shape, sizeof(shape));
    (void) pointer_int(0x0001, 0, 0, 0);
    (void) pointer_int(0x0009, 8, 4, 0);
    host_expect_u32("a column", pointer_pixels(), 16);
    host_expect_u32("eight before the place", pointer_at(152, 96), TURNED);
    host_expect_u32("down to", pointer_at(152, 111), TURNED);
    host_expect_u32("002Ah tells of it", pointer_int(0x002A, 0, 0, 0).ebx, 8);
    host_expect_u32("and of its row", pointer_int(0x002A, 0, 0, 0).ecx, 4);

    /* It goes past the first column and row, and the mouse takes it along. */
    (void) pointer_int(0x0004, 0, 0, 0);
    host_expect_u32("off the picture", pointer_pixels(), 0);
    mouse_moved(&pointer_mouse, &pointer_vm, 16, 0, 0);
    pointer_follow(&pointer_drawn, &pointer_mouse, &pointer_video, &pointer_vm);
    host_expect_u32("on its first column", pointer_at(0, 0), TURNED);
    host_expect_u32("the rows left", pointer_pixels(), 12);

    /* A state kept with this shape brings it back over the arrow. */
    (void) pointer_int(0x0016, 0, 0, 0x0800);
    (void) pointer_int(0x0021, 0, 0, 0);
    host_expect_u32("hidden by a reset", pointer_pixels(), 0);
    (void) pointer_int(0x0001, 0, 0, 0);
    host_expect_u32("the arrow", pointer_pixels(), 98);
    (void) pointer_int(0x0017, 0, 0, 0x0800);
    host_expect_u32("the column again", pointer_pixels(), 12);
}

static void pointer_areas(void)
{
    GuestRegs regs;

    pointer_start();
    (void) pointer_int(0x0001, 0, 0, 0);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x0010;
    regs.ecx = 100;
    regs.edx = 20;
    regs.esi = 140;
    regs.edi = 60;
    host_expect("an area", mouse_call(&pointer_mouse, &pointer_vm, &regs, HANDLER_AT));
    host_expect_u32("not where the pointer is", (uint32_t) (uint16_t) pointer_mouse.shown, 0);
    (void) pointer_int(0x0004, 0, 141, 60);
    host_expect_u32("beside it", pointer_pixels(), 98);
    (void) pointer_int(0x0004, 0, 140, 60);
    host_expect_u32("in it", pointer_pixels(), 0);
    (void) pointer_int(0x0004, 0, 300, 100);
    host_expect_u32("hidden after it too", pointer_pixels(), 0);
    (void) pointer_int(0x0001, 0, 0, 0);
    host_expect_u32("shown again", pointer_pixels(), 98);
    (void) pointer_int(0x0004, 0, 120, 40);
    host_expect_u32("the area forgotten", pointer_pixels(), 98);
}

static void pointer_modes(void)
{
    pointer_start();
    (void) pointer_int(0x0001, 0, 0, 0);
    pointer_mode(0x13);
    host_expect_u32("on the same mode's new picture", pointer_at(161, 102), WHITE);
    pointer_mode(0x12);
    host_expect_u32("in the middle of another's",
                    video_pixel(&pointer_video, &pointer_vm, 321, 242), WHITE);
    pointer_mode(0x03);
    host_expect("none in text", !pointer_drawn.drawn);

    /* 13h with its planes unchained is a program's own, and so is its pointer. */
    pointer_mode(0x13);
    host_expect("the pointer of 13h", pointer_drawn.drawn);
    host_expect("the chain's register", vga_port_out(&pointer_video.card, SEQUENCER, 4));
    host_expect("off", vga_port_out(&pointer_video.card, SEQUENCER + 1U, 0x06));
    (void) pointer_int(0x0003, 0, 0, 0);
    host_expect("no more", !pointer_drawn.drawn);
}

void test_vmhost_pointer(void)
{
    pointer_edges();
    pointer_shapes();
    pointer_areas();
    pointer_modes();
}
