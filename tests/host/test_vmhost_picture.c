/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The picture DOSHOST's card shows, read out of its registers (picture.c), as
 * the BIOS sets them for mode 13h and as programs change them afterwards; and
 * what INT 10h does with the memory the picture is in.
 */
#include <string.h>

#include "bios.h"
#include "host_test.h"
#include "picture.h"
#include "video.h"
#include "video_modes.h"
#include "vmhost_fake.h"

/* INT 10h's 00h for the mode, and with its memory kept. */
#define MODE_13 0x0013U
#define MODE_13_KEPT 0x0093U
#define MODE_TEXT 0x0003U

static VmhostFake fake;
static Vm vm;
static Video video;
static uint8_t memory[VGA_CARD_MEMORY];
static uint32_t memory_asked;
static uint32_t window_at;
static uint32_t windows;

static uint32_t counts(void *context)
{
    (void) context;

    return 0;
}

static uint8_t *memory_there(void *context, uint32_t size)
{
    memory_asked++;
    host_expect("the card's context, and all of a VGA's memory",
                context == &fake && size == sizeof(memory));

    return memory;
}

static uint8_t *memory_none(void *context, uint32_t size)
{
    (void) context;
    (void) size;

    return NULL;
}

static bool window(void *context, uint32_t offset)
{
    host_expect("the card's context for its window", context == &fake);
    window_at = offset;
    windows++;

    return true;
}

static const VideoHost with_memory = {counts, memory_there, window, NULL, NULL};
static const VideoHost without_memory = {counts, memory_none, window, NULL, NULL};

static void start(const VideoHost *host)
{
    vmhost_fake_start(&vm, &fake, NULL, 0);
    memory_asked = 0;
    window_at = 1;
    windows = 0;
    host_expect("the BIOS laid", bios_start(&vm));
    host_expect("the screen started", video_start(&video, &vm, host, &fake));
}

static void set_mode(uint16_t ax)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = ax;
    host_expect("INT 10h 00h served", video_call(&video, &vm, &regs));
}

static void out(uint16_t port, uint8_t value)
{
    host_expect("a port of the card's", vga_port_out(&video.card, port, value));
}

/* A register by its index port and the one after it. */
static void set_register(uint16_t port, uint8_t index, uint8_t value)
{
    out(port, index);
    out((uint16_t) (port + 1U), value);
}

/* The attribute controller's, whose index and values share a port; the picture stays on. */
static void set_attribute(uint8_t index, uint8_t value)
{
    uint8_t status = 0;

    host_expect("3DAh read", vga_port_in(&video.card, 0x3DA, &status));
    out(0x3C0, (uint8_t) (index | VGA_ATTRIBUTE_SHOWN));
    out(0x3C0, value);
}

static void expect_size(const char *name, uint32_t width, uint32_t height, uint32_t across,
                        uint32_t down)
{
    Picture picture;

    host_expect(name, picture_shape(&video.card, &picture) && picture.width == width &&
                          picture.height == height && picture.across == across &&
                          picture.down == down);
}

static void test_shape(void)
{
    Picture picture;

    start(&with_memory);
    host_expect("text is no picture", !picture_shape(&video.card, &picture));
    set_mode(MODE_13);
    expect_size("13h: 320 by 200, each twice", 320, 200, 2, 2);
    host_expect("13h: from the beginning, 320 a row, in 64 KB",
                picture_shape(&video.card, &picture) && picture.start == 0 &&
                    picture.pitch == 320 && picture.wrap == 0x10000);
    host_expect("13h: a window shows it too", !picture.whole_only);

    /* A program moves the picture over its memory: 4 pixels a step, 8 a step of the pitch. */
    set_register(0x3D4, VGA_CRTC_START_HIGH, 0x12);
    set_register(0x3D4, VGA_CRTC_START_LOW, 0x34);
    set_register(0x3D4, VGA_CRTC_PITCH, 0x30);
    host_expect("moved, and longer rows", picture_shape(&video.card, &picture) &&
                                              picture.start == 0x1234 * 4 &&
                                              picture.pitch == 0x30 * 8);
    set_mode(MODE_TEXT);
    host_expect("and text again", !picture_shape(&video.card, &picture));
}

/* The shapes programs make of 13h by its registers alone. */
static void test_shape_by_registers(void)
{
    Picture picture;

    start(&with_memory);
    set_mode(MODE_13);
    set_register(0x3D4, VGA_CRTC_HEIGHT, 0x40);
    expect_size("a line a row: 320 by 400", 320, 400, 2, 1);
    set_register(0x3D4, VGA_CRTC_HEIGHT, 0xC0);
    expect_size("the lines shown twice: 200", 320, 200, 2, 2);
    set_register(0x3D4, VGA_CRTC_HEIGHT, 0x43);
    expect_size("four lines a row: 100", 320, 100, 2, 4);
    /* The CRTC keeps its first registers until a bit of 11h lets them go. */
    set_register(0x3D4, 0x11, 0x0E);
    set_register(0x3D4, VGA_CRTC_COLUMNS, 0x3F);
    expect_size("fewer columns: 256 wide", 256, 100, 2, 4);
    set_attribute(VGA_ATTRIBUTE_MODE, 0x01);
    expect_size("a dot a pixel: 512", 512, 100, 1, 4);

    /* Pixels in planes, four by four, are a way of their own. */
    set_register(0x3C4, VGA_SEQUENCER_MEMORY, 0x06);
    host_expect("not one after another: not built", !picture_shape(&video.card, &picture));
    set_mode(MODE_13);
    set_register(0x3CE, VGA_GRAPHICS_MODE, 0x10);
    host_expect("not of 256 colours: not built", !picture_shape(&video.card, &picture));
}

static void set_colour(uint8_t number, uint8_t red, uint8_t green, uint8_t blue)
{
    out(0x3C8, number);
    out(0x3C9, red);
    out(0x3C9, green);
    out(0x3C9, blue);
}

static void test_colours(void)
{
    uint32_t colours[VGA_COLOURS];
    uint8_t status = 0;

    start(&with_memory);
    set_mode(MODE_13);
    picture_colours(&video.card, colours);
    host_expect_u32("black", colours[0], 0);
    host_expect_u32("the BIOS's white, 63 being all of it", colours[15], 0xFFFFFF);
    host_expect_u32("its dark red", colours[4], 0xAA0000);
    set_colour(0x80, 1, 32, 62);
    picture_colours(&video.card, colours);
    host_expect_u32("six bits as eight", colours[0x80], 0x0482FB);

    /* The mask takes bits off a pixel before its colour is looked up. */
    out(0x3C6, 0x0F);
    picture_colours(&video.card, colours);
    host_expect_u32("80h is 00h through a mask of 0Fh", colours[0x80], colours[0x00]);
    host_expect_u32("1Fh is 0Fh", colours[0x1F], 0xFFFFFF);
    out(0x3C6, 0xFF);

    /* The two ways programs turn the picture off while they draw. */
    set_register(0x3C4, VGA_SEQUENCER_CLOCK, 0x21);
    picture_colours(&video.card, colours);
    host_expect_u32("off by the sequencer: black", colours[15], 0);
    set_register(0x3C4, VGA_SEQUENCER_CLOCK, 0x01);
    host_expect("3DAh read", vga_port_in(&video.card, 0x3DA, &status));
    out(0x3C0, 0x00);
    picture_colours(&video.card, colours);
    host_expect_u32("off by the attribute controller's index: black", colours[15], 0);
    set_mode(MODE_13);
    picture_colours(&video.card, colours);
    host_expect_u32("a mode set turns it on", colours[15], 0xFFFFFF);
}

static void test_memory(void)
{
    start(&with_memory);
    set_mode(MODE_TEXT);
    host_expect("no memory asked for by text", memory_asked == 0 && windows == 0);
    set_mode(MODE_13);
    host_expect("a picture's, and A000h is its beginning", memory_asked == 1 && window_at == 0);
    set_mode(MODE_TEXT);
    host_expect("text has the guest's own memory at A000h", window_at == VIDEO_WINDOW_OWN);
    set_mode(MODE_13_KEPT);
    host_expect("asked for once, and shown again", memory_asked == 1 && window_at == 0);

    start(&without_memory);
    fake.memory[0xA0000] = 0x77;
    set_mode(MODE_13_KEPT);
    host_expect("with none, no window: the pixels stay the guest's",
                windows == 0 && fake.memory[0xA0000] == 0x77);
    set_mode(MODE_13);
    host_expect_u32("and are cleared there", fake.memory[0xA0000], 0);
}

void test_vmhost_picture(void)
{
    test_shape();
    test_shape_by_registers();
    test_colours();
    test_memory();
}
