/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The card's four planes (ADR-364): what a read and each way of writing do to
 * them, what is at A000h meanwhile, the instructions done for the guest while
 * nothing is, and the picture made of them.
 */
#include <string.h>

#include "bios.h"
#include "host_test.h"
#include "picture.h"
#include "vga_memory.h"
#include "video.h"
#include "video_window.h"
#include "vmhost_fake.h"

#define SEQUENCER 0x3C4U
#define GRAPHICS 0x3CEU
#define CRTC 0x3D4U
#define PLANES_WINDOW 0xA0000U
#define MADE_AT 0x40000U
/* Where the scripted guest's code and its own data are. */
#define CODE 0x2000U
#define DATA 0x3000U

static VmhostFake planes_fake;
static Vm planes_vm;
static Video planes_video;
static uint8_t planes_memory[VGA_CARD_MEMORY];
static uint32_t planes_window;
static uint32_t planes_windows;

static uint32_t planes_counts(void *context)
{
    (void) context;

    return 0;
}

static uint8_t *planes_ram(void *context, uint32_t size)
{
    (void) context;
    host_expect_u32("the card's whole memory", size, sizeof(planes_memory));

    return planes_memory;
}

static bool planes_window_set(void *context, uint32_t offset)
{
    (void) context;
    planes_window = offset;
    planes_windows++;

    return true;
}

static const VideoHost planes_host = {planes_counts, planes_ram, planes_window_set, NULL, NULL};

static void planes_out(uint16_t port, uint8_t index, uint8_t value)
{
    host_expect("a register's index", vga_port_out(&planes_video.card, port, index));
    video_port_written(&planes_video, port);
    host_expect("its value", vga_port_out(&planes_video.card, (uint16_t) (port + 1U), value));
    video_port_written(&planes_video, (uint16_t) (port + 1U));
}

static void planes_attribute(uint8_t index, uint8_t value)
{
    uint8_t status = 0;

    host_expect("3DAh read", vga_port_in(&planes_video.card, 0x3DA, &status));
    (void) vga_port_out(&planes_video.card, 0x3C0, (uint8_t) (index | VGA_ATTRIBUTE_SHOWN));
    (void) vga_port_out(&planes_video.card, 0x3C0, value);
}

static void planes_mode(uint16_t ax)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = ax;
    host_expect("INT 10h 00h served", video_call(&planes_video, &planes_vm, &regs));
    host_expect_u32("a mode's answer", regs.eax & 0xFFU, ax == 0x0003U ? 0x30U : 0x20U);
}

static void planes_start(uint16_t ax, const VmhostFakeStep *steps, uint32_t count)
{
    vmhost_fake_start(&planes_vm, &planes_fake, steps, count);
    memset(planes_memory, 0xEE, sizeof(planes_memory));
    planes_window = 1;
    planes_windows = 0;
    host_expect("the BIOS laid", bios_start(&planes_vm));
    host_expect("the screen started", video_start(&planes_video, &planes_vm, &planes_host, NULL));
    planes_mode(ax);
}

/* The four planes' bytes at @p at, the first plane's lowest. */
static uint32_t planes_at(uint32_t at)
{
    return (uint32_t) planes_memory[at] | ((uint32_t) planes_memory[0x10000U + at] << 8) |
           ((uint32_t) planes_memory[0x20000U + at] << 16) |
           ((uint32_t) planes_memory[0x30000U + at] << 24);
}

static void planes_put(uint32_t at, uint32_t bytes)
{
    for (uint32_t plane = 0; plane < 4U; plane++) {
        planes_memory[plane * 0x10000U + at] = (uint8_t) (bytes >> (8U * plane));
    }
}

static uint8_t planes_read(uint32_t at)
{
    return vga_read(&planes_video.card, planes_memory, at);
}

/* A byte written over 11h, 22h, 44h and 88h, the latches holding F0h, 0Fh, CCh and AAh. */
static uint32_t planes_written(uint8_t value)
{
    planes_put(0x100U, 0xAACC0FF0U);
    planes_put(0x200U, 0x88442211U);
    (void) planes_read(0x100U);
    vga_write(&planes_video.card, planes_memory, 0x200U, value);

    return planes_at(0x200U);
}

static void ways_of_writing(void)
{
    planes_start(0x0012U, NULL, 0);
    host_expect_u32("the four planes cleared", planes_at(0x1234U), 0);
    host_expect_u32("a byte into all four", planes_written(0x5AU), 0x5A5A5A5AU);
    planes_out(SEQUENCER, 2, 0x05);
    host_expect_u32("into two of them", planes_written(0x5AU), 0x885A225AU);
    planes_out(SEQUENCER, 2, 0x0F);
    planes_out(GRAPHICS, 3, 0x02);
    host_expect_u32("turned by two", planes_written(0x5AU), 0x96969696U);
    planes_out(GRAPHICS, 3, 0x00);
    planes_out(GRAPHICS, 8, 0x3C);
    host_expect_u32("some of its bits", planes_written(0x5AU), 0x9AD81BD8U);
    planes_out(GRAPHICS, 8, 0xFF);
    planes_out(GRAPHICS, 3, 0x08);
    host_expect_u32("and the latches", planes_written(0x5AU), 0x0A480A50U);
    planes_out(GRAPHICS, 3, 0x10);
    host_expect_u32("or the latches", planes_written(0x5AU), 0xFADE5FFAU);
    planes_out(GRAPHICS, 3, 0x18);
    host_expect_u32("unlike the latches", planes_written(0x5AU), 0xF09655AAU);
    planes_out(GRAPHICS, 3, 0x00);
    planes_out(GRAPHICS, 0, 0x06);
    planes_out(GRAPHICS, 1, 0x0C);
    host_expect_u32("a colour in two planes, the byte in the others", planes_written(0x5AU),
                    0x00FF5A5AU);
    planes_out(GRAPHICS, 5, 0x01);
    host_expect_u32("the latches as they are", planes_written(0x5AU), 0xAACC0FF0U);
    planes_out(GRAPHICS, 5, 0x02);
    planes_out(GRAPHICS, 8, 0x0F);
    host_expect_u32("a colour of the processor's in half of the pixels", planes_written(0x09U),
                    0xAFC000FFU);
    planes_out(GRAPHICS, 8, 0xF0);
    planes_out(GRAPHICS, 5, 0x03);
    planes_out(GRAPHICS, 3, 0x04);
    host_expect_u32("the colour through the byte, turned, and the bits", planes_written(0x3CU),
                    0x2ACCCF30U);
}

static void ways_of_reading(void)
{
    planes_start(0x0012U, NULL, 0);
    planes_put(0x300U, 0x0F33550FU);
    host_expect_u32("the first plane", planes_read(0x300U), 0x0FU);
    planes_out(GRAPHICS, 4, 2);
    host_expect_u32("another", planes_read(0x300U), 0x33U);
    planes_out(GRAPHICS, 5, 0x08);
    planes_out(GRAPHICS, 2, 0x0B);
    host_expect_u32("where the pixels are of a colour", planes_read(0x300U), 0x04U);
    planes_out(GRAPHICS, 7, 0x09);
    host_expect_u32("in the planes that matter", planes_read(0x300U), 0x0FU);
    planes_out(GRAPHICS, 7, 0x00);
    host_expect_u32("in none", planes_read(0x300U), 0xFFU);
}

/* What is at A000h, by the mode and by the registers a program writes. */
static void window_follows(void)
{
    planes_start(0x0003U, NULL, 0);
    host_expect_u32("text leaves the guest its own memory", planes_windows, 0);
    planes_mode(0x0012U);
    host_expect_u32("four planes written at once: closed", planes_window, VIDEO_WINDOW_CLOSED);
    planes_out(SEQUENCER, 2, 0x01);
    host_expect_u32("one, and read from: open", planes_window, 0);
    planes_out(SEQUENCER, 2, 0x04);
    host_expect_u32("another than is read", planes_window, VIDEO_WINDOW_CLOSED);
    planes_out(GRAPHICS, 4, 0x02);
    host_expect_u32("read too", planes_window, 0x20000U);
    planes_windows = 0;
    planes_out(SEQUENCER, 2, 0x04);
    host_expect_u32("the same again is no change", planes_windows, 0);

    static const uint8_t closing[][3] = {{8, 0x7F, 0xFF}, {5, 0x01, 0x00}, {5, 0x02, 0x00},
                                         {5, 0x08, 0x00}, {3, 0x08, 0x00}, {3, 0x01, 0x00},
                                         {1, 0x04, 0x00}};

    for (uint32_t i = 0; i < sizeof(closing) / sizeof(closing[0]); i++) {
        planes_out(GRAPHICS, closing[i][0], closing[i][1]);
        host_expect_u32("a write that is more than a byte's", planes_window, VIDEO_WINDOW_CLOSED);
        planes_out(GRAPHICS, closing[i][0], closing[i][2]);
        host_expect_u32("and as it was", planes_window, 0x20000U);
    }
    planes_out(GRAPHICS, 1, 0x01);
    host_expect_u32("a colour for a plane not written", planes_window, 0x20000U);
    planes_mode(0x0013U);
    host_expect_u32("pixels one after another", planes_window, 0);
    planes_out(SEQUENCER, 4, 0x06);
    host_expect_u32("a program's own four planes of 256 colours", planes_window,
                    VIDEO_WINDOW_CLOSED);
    planes_mode(0x0003U);
    host_expect_u32("text again", planes_window, VIDEO_WINDOW_OWN);
    host_expect("nothing closed", planes_vm.closed == NULL);
}

/* The guest's instruction at CODE:0, faulting for A000h. */
static bool planes_fault(const uint8_t *code, uint32_t size, GuestRegs *regs)
{
    CpuEvent event = {14, 6, PLANES_WINDOW};

    host_expect("the code laid", cpu_write(&planes_vm, CODE, 0, code, size));
    regs->cs = CODE;
    regs->eip = 0;

    return video_window_fault(&planes_video, &planes_vm, &event, regs);
}

static void moves_done(void)
{
    static const uint8_t store_byte[] = {0x26, 0x88, 0x25};
    static const uint8_t load_word[] = {0x26, 0x8B, 0x4D, 0x02};
    static const uint8_t store_constant[] = {0x26, 0xC7, 0x05, 0x34, 0x12};
    static const uint8_t store_accumulator[] = {0x26, 0x66, 0xA3, 0x10, 0x00};
    static const uint8_t load_accumulator[] = {0x26, 0xA0, 0x11, 0x00};
    GuestRegs regs;

    planes_start(0x0012U, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    regs.es = 0xA000U;
    regs.edi = 0x0020U;
    regs.eax = 0x1122AB44U;
    host_expect("a high byte stored", planes_fault(store_byte, sizeof(store_byte), &regs));
    host_expect_u32("in every plane", planes_at(0x20U), 0xABABABABU);
    host_expect_u32("the instruction done", regs.eip, sizeof(store_byte));
    planes_put(0x22U, 0x00000021U);
    planes_put(0x23U, 0x00000043U);
    regs.ecx = 0x55555555U;
    host_expect("a word loaded", planes_fault(load_word, sizeof(load_word), &regs));
    host_expect_u32("its register", regs.ecx, 0x55554321U);
    host_expect("a constant stored", planes_fault(store_constant, sizeof(store_constant), &regs));
    host_expect_u32("its first byte", planes_at(0x20U), 0x34343434U);
    host_expect_u32("its second", planes_at(0x21U), 0x12121212U);
    host_expect("a doubleword of the accumulator's",
                planes_fault(store_accumulator, sizeof(store_accumulator), &regs));
    host_expect_u32("its first byte", planes_at(0x10U), 0x44444444U);
    host_expect_u32("its last", planes_at(0x13U), 0x11111111U);
    host_expect("a byte into it", planes_fault(load_accumulator, sizeof(load_accumulator), &regs));
    host_expect_u32("its low byte alone", regs.eax, 0x1122ABABU);
}

static void strings_done(void)
{
    static const uint8_t fill[] = {0xF3, 0xAA};
    static const uint8_t copy[] = {0xF3, 0xA4};
    static const uint8_t load[] = {0x26, 0xAD};
    static const uint8_t data[] = {1, 2, 3, 4};
    GuestRegs regs;

    planes_start(0x0012U, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    regs.es = 0xA000U;
    regs.eax = 0x77U;
    regs.ecx = 0x00090003U;
    regs.edi = 0x0008FFFEU;
    host_expect("a fill", planes_fault(fill, sizeof(fill), &regs));
    host_expect_u32("all of it at once", regs.ecx, 0x00090000U);
    host_expect_u32("past the segment's end and on", regs.edi, 0x00080001U);
    host_expect_u32("its last byte there", planes_at(0xFFFFU), 0x77777777U);
    host_expect_u32("and at its beginning", planes_at(0), 0x77777777U);
    host_expect_u32("the instruction done", regs.eip, sizeof(fill));

    host_expect("the guest's data", cpu_write(&planes_vm, DATA, 0x10, data, sizeof(data)));
    regs.ds = DATA;
    regs.esi = 0x13U;
    regs.edi = 0x53U;
    regs.ecx = 4;
    regs.eflags = CPU_FLAG_DIRECTION;
    host_expect("a copy downwards", planes_fault(copy, sizeof(copy), &regs));
    host_expect_u32("its first", planes_at(0x50U), 0x01010101U);
    host_expect_u32("its last", planes_at(0x53U), 0x04040404U);
    host_expect_u32("the source's place", regs.esi, 0x0FU);

    planes_put(0x60U, 0x04030201U);
    planes_put(0x61U, 0x40302010U);
    planes_out(GRAPHICS, 5, 0x01);
    regs.ds = 0xA000U;
    regs.esi = 0x60U;
    regs.edi = 0x70U;
    regs.ecx = 2;
    regs.eflags = 0;
    host_expect("a copy by the latches", planes_fault(copy, sizeof(copy), &regs));
    host_expect_u32("all four planes of eight pixels", planes_at(0x70U), 0x04030201U);
    host_expect_u32("and of the next", planes_at(0x71U), 0x40302010U);

    planes_out(GRAPHICS, 4, 3);
    regs.esi = 0x60U;
    host_expect("a load", planes_fault(load, sizeof(load), &regs));
    host_expect_u32("from the plane read", regs.eax & 0xFFFFU, 0x4004U);
    host_expect_u32("two further", regs.esi, 0x62U);
}

/* AND's byte, done by the processor: the fake finds what it would have, and writes what it would.
 */
static void other_step(Vm *vm, GuestRegs *regs)
{
    (void) vm;
    host_expect("one instruction alone", (regs->eflags & CPU_FLAG_TRAP) != 0);
    host_expect_u32("memory in the window's place", planes_window, 0xF0000U);
    host_expect_u32("what the plane read has", planes_memory[0xF0020U], 0x3CU);
    planes_memory[0xF0020U] &= 0x0FU;
}

static void others_tried(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepFault, {1, 0, 0}, 3, other_step},
        {CpuStepStopped, {CPU_STOPPED_DEADLINE, 0, 0}, 0, NULL},
        {CpuStepFault, {13, 0, 0}, 0, NULL},
    };
    static const uint8_t and_byte[] = {0x26, 0x20, 0x05};
    CpuEvent event = {14, 6, PLANES_WINDOW + 0x20U};
    GuestRegs regs;

    planes_start(0x0012U, steps, 3);
    memset(&regs, 0, sizeof(regs));
    regs.es = 0xA000U;
    regs.edi = 0x20U;
    planes_put(0x20U, 0xFF00FF3CU);
    host_expect("an AND", planes_fault(and_byte, sizeof(and_byte), &regs));
    host_expect_u32("written into every plane", planes_at(0x20U), 0x0C0C0C0CU);
    host_expect_u32("closed again", planes_window, VIDEO_WINDOW_CLOSED);
    host_expect_u32("no trap of the guest's", regs.eflags & CPU_FLAG_TRAP, 0);

    planes_put(0x20U, 0x04030201U);
    host_expect("its time over first", planes_fault(and_byte, sizeof(and_byte), &regs));
    host_expect_u32("nothing written", planes_at(0x20U), 0x04030201U);
    regs.eip = 0;
    host_expect("another fault than the window's",
                !video_window_fault(&planes_video, &planes_vm, &event, &regs));
    host_expect_u32("is the guest's", event.vector, 13);

    event = (CpuEvent) {14, 6, PLANES_WINDOW - 1U};
    host_expect("a fault below it is none of the card's",
                !video_window_fault(&planes_video, &planes_vm, &event, &regs));
    event = (CpuEvent) {14, 6, PLANES_WINDOW + 0x10000U};
    host_expect("nor one above it", !video_window_fault(&planes_video, &planes_vm, &event, &regs));
}

/* The host's own copies of guest memory, as DOS reads a file straight into the picture. */
static void copies_go_through(void)
{
    static const uint8_t bytes[] = {1, 2, 3, 4};
    uint8_t back[4] = {0, 0, 0, 0};

    planes_start(0x0012U, NULL, 0);
    host_expect("a copy over its beginning", cpu_write(&planes_vm, 0x9FFFU, 0x0E, bytes, 4));
    host_expect_u32("two bytes below it", planes_fake.memory[0x9FFFFU], 2);
    host_expect_u32("two in the planes", planes_at(0), 0x03030303U);
    host_expect("read back", cpu_read(&planes_vm, 0x9FFFU, 0x0E, back, 4));
    host_expect("the same", memcmp(back, bytes, sizeof(back)) == 0);
    host_expect("a copy over its end", cpu_write(&planes_vm, 0xAFFFU, 0x0E, bytes, 4));
    host_expect_u32("two above it", planes_fake.memory[0xB0000U], 3);
    host_expect_u32("two in the planes", planes_at(0xFFFFU), 0x02020202U);
}

static void pixels_of_the_bios(void)
{
    GuestRegs regs;

    planes_start(0x000DU, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x0C0BU;
    regs.ebx = 0x0100U;
    regs.ecx = 9;
    regs.edx = 2;
    host_expect("0Ch served", video_call(&planes_video, &planes_vm, &regs));
    host_expect_u32("a bit in three planes of page 1", planes_at(0x2051U), 0x40004040U);
    regs.eax = 0x0C89U;
    host_expect("0Ch served", video_call(&planes_video, &planes_vm, &regs));
    host_expect_u32("two of them turned", planes_at(0x2051U), 0x00004000U);
    regs.eax = 0x0D00U;
    host_expect("0Dh served", video_call(&planes_video, &planes_vm, &regs));
    host_expect_u32("the colour there", regs.eax & 0xFFU, 0x02U);
    regs.eax = 0x0501U;
    host_expect("05h served", video_call(&planes_video, &planes_vm, &regs));
    host_expect_u32("the page's start, in bytes", planes_video.card.crtc[VGA_CRTC_START_HIGH],
                    0x20U);
}

static Picture planes_picture(void)
{
    Picture picture;

    host_expect("a picture", picture_shape(&planes_video.card, &picture));
    host_expect("of planes", picture.kind == PictureOfPlanes);
    picture_from_planes(&planes_video.card, planes_memory, &picture);

    return picture;
}

static uint8_t planes_pixel(const Picture *picture, uint32_t column, uint32_t row)
{
    return planes_memory[picture->start + row * picture->pitch + column];
}

static void pictures_of_16(void)
{
    static const uint16_t shapes[][5] = {{0x0DU, 320, 200, 2, 2},
                                         {0x0EU, 640, 200, 1, 2},
                                         {0x10U, 640, 350, 1, 1},
                                         {0x12U, 640, 480, 1, 1}};
    uint32_t colours[VGA_COLOURS];
    Picture picture;

    for (uint32_t i = 0; i < sizeof(shapes) / sizeof(shapes[0]); i++) {
        planes_start(shapes[i][0], NULL, 0);
        picture = planes_picture();
        host_expect_u32("its width", picture.width, shapes[i][1]);
        host_expect_u32("its height", picture.height, shapes[i][2]);
        host_expect_u32("dots a pixel", picture.across, shapes[i][3]);
        host_expect_u32("lines a pixel", picture.down, shapes[i][4]);
        host_expect_u32("after the planes", picture.start, MADE_AT);
        host_expect("in a window too", !picture.whole_only);
    }
    planes_put(80U * 479U + 79U, 0x01010001U);
    planes_put(81U, 0x80008000U);
    picture = planes_picture();
    host_expect_u32("the last pixel", planes_pixel(&picture, 639, 479), 13);
    host_expect_u32("the one before", planes_pixel(&picture, 638, 479), 0);
    host_expect_u32("the leftmost of eight", planes_pixel(&picture, 8, 1), 10);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("brown by the attribute's sixth", colours[6], 0xAA5500U);
    host_expect_u32("bright white", colours[15], 0xFFFFFFU);
    planes_attribute(VGA_ATTRIBUTE_PLANES, 0x07);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("a plane not seen", colours[15], 0xAAAAAAU);
    planes_attribute(VGA_ATTRIBUTE_PAGE, 0x05);
    planes_attribute(VGA_ATTRIBUTE_MODE, 0x81);
    planes_video.card.colours[0x57] = (VgaColour) {63, 0, 0};
    picture_colours(&planes_video.card, colours);
    host_expect_u32("a page of 16 colours", colours[7], 0xFF0000U);

    planes_start(0x000DU, NULL, 0);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("the bright ones at 200 lines", colours[9], 0x5555FFU);
}

static void pictures_that_scroll(void)
{
    Picture picture;

    planes_start(0x000DU, NULL, 0);
    planes_put(0x1003U, 0x00000004U);
    planes_put(0, 0x00000080U);
    planes_out(CRTC, 0x0C, 0x10);
    planes_out(CRTC, 0x0D, 0x01);
    picture = planes_picture();
    host_expect_u32("from the start on", planes_pixel(&picture, 21, 0), 1);
    planes_attribute(VGA_ATTRIBUTE_PAN, 3);
    picture = planes_picture();
    host_expect_u32("three pixels further", planes_pixel(&picture, 18, 0), 1);

    /* The last 40 rows from the memory's beginning: line 320 is the first of theirs. */
    planes_out(CRTC, 0x11, 0x0E);
    planes_out(CRTC, 0x18, 0x3F);
    planes_out(CRTC, 0x07, 0x1F);
    planes_out(CRTC, 0x09, 0x80);
    planes_put(0, 0x00000010U);
    picture = planes_picture();
    host_expect_u32("the split moves as well", planes_pixel(&picture, 0, 160), 1);
    host_expect_u32("no sooner", planes_pixel(&picture, 0, 159), 0);
    planes_attribute(VGA_ATTRIBUTE_MODE, 0x21);
    picture = planes_picture();
    host_expect_u32("or stays", planes_pixel(&picture, 3, 160), 1);
}

/* 320x240 in 256 colours, as programs make it from 13h by the card's registers. */
static void pictures_of_programs(void)
{
    static const uint8_t crtc[][2] = {{0x11, 0x2C}, {0x06, 0x0D}, {0x07, 0x3E}, {0x09, 0x41},
                                      {0x10, 0xEA}, {0x11, 0xAC}, {0x12, 0xDF}, {0x14, 0x00},
                                      {0x15, 0xE7}, {0x16, 0x06}, {0x17, 0xE3}};
    uint32_t colours[VGA_COLOURS];
    Picture picture;

    planes_start(0x0013U, NULL, 0);
    planes_out(SEQUENCER, 4, 0x06);
    for (uint32_t i = 0; i < sizeof(crtc) / sizeof(crtc[0]); i++) {
        planes_out(CRTC, crtc[i][0], crtc[i][1]);
    }
    planes_put(80U * 239U + 79U, 0xD0C0B0A0U);
    picture = planes_picture();
    host_expect_u32("its width", picture.width, 320);
    host_expect_u32("its height", picture.height, 240);
    host_expect_u32("two dots a pixel", picture.across, 2);
    host_expect_u32("two lines", picture.down, 2);
    host_expect_u32("a pixel of the first plane", planes_pixel(&picture, 316, 239), 0xA0);
    host_expect_u32("of the last", planes_pixel(&picture, 319, 239), 0xD0);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("the DAC's colours as they are", colours[0x0C], 0xFF5555U);
    planes_attribute(VGA_ATTRIBUTE_PAN, 4);
    picture = planes_picture();
    host_expect_u32("two pixels further", planes_pixel(&picture, 314, 239), 0xA0);
}

static uint32_t cga_int(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = ax;
    regs.ebx = bx;
    regs.ecx = cx;
    regs.edx = dx;
    host_expect("a service of the CGA's modes", video_call(&planes_video, &planes_vm, &regs));

    return regs.eax;
}

/* A CGA's modes: pixels at B800h, two bits each or one, the odd rows after the even ones. */
static void pictures_of_a_cga(void)
{
    const uint8_t *cga = &planes_fake.memory[0xB8000U];
    uint32_t colours[VGA_COLOURS];
    Picture picture;

    vmhost_fake_start(&planes_vm, &planes_fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&planes_vm));
    host_expect("the screen started", video_start(&planes_video, &planes_vm, &planes_host, NULL));
    host_expect_u32("4 colours", cga_int(0x0005, 0, 0, 0), 0x30U);
    host_expect_u32("no text left there", cga[0x3FFFU] | cga[1], 0);
    host_expect_u32("the guest's own memory at A000h", planes_video.window, VIDEO_WINDOW_OWN);
    (void) cga_int(0x0C02, 0, 5, 3);
    host_expect_u32("a pixel of the second odd row", cga[0x2000U + 80U + 1U], 0x20U);
    (void) cga_int(0x0C83, 0, 5, 3);
    host_expect_u32("turned", cga_int(0x0D00, 0, 5, 3) & 0xFFU, 1);
    (void) cga_int(0x0C02, 0, 319, 198);
    host_expect("a picture", picture_shape(&planes_video.card, &picture));
    host_expect("a CGA's", picture.kind == PictureOfCga);
    host_expect_u32("its width", picture.width, 320);
    host_expect_u32("its height", picture.height, 200);
    host_expect_u32("two dots a pixel", picture.across, 2);
    host_expect_u32("two lines", picture.down, 2);
    picture_from_cga(&planes_video.card, cga, planes_memory, &picture);
    host_expect_u32("the pixel turned", planes_pixel(&picture, 5, 3), 1);
    host_expect_u32("one of the last even row", planes_pixel(&picture, 319, 198), 2);
    host_expect_u32("nothing beside it", planes_pixel(&picture, 318, 198), 0);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("bright cyan", colours[1], 0x55FFFFU);
    host_expect_u32("bright magenta", colours[2], 0xFF55FFU);
    (void) cga_int(0x0B00, 0x0100, 0, 0);
    (void) cga_int(0x0B00, 0x0009, 0, 0);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("the other three, not bright: green", colours[1], 0x00AA00U);
    host_expect_u32("brown", colours[3], 0xAA5500U);
    host_expect_u32("on bright blue", colours[0], 0x5555FFU);
    planes_out(CRTC, 0x0D, 0x01);
    picture_from_cga(&planes_video.card, cga, planes_memory, &picture);
    host_expect_u32("eight pixels further", planes_pixel(&picture, 311, 198), 2);

    host_expect_u32("2 colours", cga_int(0x0006, 0, 0, 0), 0x3FU);
    (void) cga_int(0x0C01, 0, 639, 199);
    host_expect_u32("the last pixel", cga[0x3F3FU], 0x01U);
    host_expect("a picture", picture_shape(&planes_video.card, &picture));
    host_expect_u32("its width", picture.width, 640);
    host_expect_u32("a dot a pixel", picture.across, 1);
    picture_from_cga(&planes_video.card, cga, planes_memory, &picture);
    host_expect_u32("the last pixel shown", planes_pixel(&picture, 639, 199), 1);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("white", colours[1], 0xFFFFFFU);

    host_expect_u32("2 colours in four planes", cga_int(0x0011, 0, 0, 0), 0x20U);
    planes_out(SEQUENCER, 2, 0x01);
    host_expect("a byte of the first", cpu_low_write(&planes_vm, 0xA000U, 0, "\x80", 1));
    planes_memory[0] = 0x80U;
    picture = planes_picture();
    host_expect_u32("its first pixel", planes_pixel(&picture, 0, 0), 1);
    picture_colours(&planes_video.card, colours);
    host_expect_u32("white by one plane", colours[1], 0xFFFFFFU);
}

/* A start written is the screen's from the retrace the program sees. */
static void starts_taken(void)
{
    uint8_t status = 0;

    planes_start(0x000DU, NULL, 0);
    planes_out(CRTC, 0x0D, 0x00);
    host_expect("the same start is none", !planes_video.card.start_written);
    planes_out(CRTC, 0x0D, 0x28);
    host_expect("a start written", planes_video.card.start_written);
    host_expect("not taken yet", !planes_video.card.start_taken);
    for (uint32_t reads = 0; reads < 10U && (status & 8U) == 0; reads++) {
        (void) vga_port_in(&planes_video.card, 0x3DA, &status);
        host_expect("taken with the retrace",
                    planes_video.card.start_taken == ((status & 8U) != 0));
    }
}

void test_vmhost_planes(void)
{
    ways_of_writing();
    ways_of_reading();
    window_follows();
    moves_done();
    strings_done();
    others_tried();
    copies_go_through();
    pixels_of_the_bios();
    pictures_of_16();
    pictures_that_scroll();
    pictures_of_programs();
    pictures_of_a_cga();
    starts_taken();
}
