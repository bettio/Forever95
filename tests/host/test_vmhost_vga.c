/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The VGA of a DOS program (vga.c, video_modes.c, video_colours.c, ADR-359):
 * its registers by its ports, its colours by the ports and by INT 10h, the
 * retrace by a timer of the test's own, and 320x200 in 256 colours.
 */
#include "host_test.h"

#include <string.h>

#include "bios.h"
#include "sha256.h"
#include "video.h"
#include "video_modes.h"
#include "vmhost_fake.h"

#define PIXELS 0xA0000U
#define DATA 0x400U
#define TABLE_SEGMENT 0x3000U
#define TABLE 0x30000U

static VmhostFake fake;
static Vm vm;
static Video video;
static uint32_t timer;

static uint32_t counts(void *context)
{
    (void) context;

    return timer;
}

/* No memory of the card's own: its pixels are the guest's, where these checks read them. */
static uint8_t *no_memory(void *context, uint32_t size)
{
    (void) context;
    (void) size;

    return NULL;
}

static const VideoHost video_host = {counts, no_memory, NULL, NULL, NULL};

static bool int10(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx, GuestRegs *regs)
{
    memset(regs, 0, sizeof(*regs));
    regs->eax = ax;
    regs->ebx = bx;
    regs->ecx = cx;
    regs->edx = dx;
    regs->es = TABLE_SEGMENT;

    return video_call(&video, &vm, regs);
}

static void start(uint8_t mode)
{
    GuestRegs regs;

    timer = 0;
    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&vm));
    host_expect("the screen started", video_start(&video, &vm, &video_host, NULL));
    host_expect("the mode set", int10(mode, 0, 0, 0, &regs));
}

static void out(uint16_t port, uint8_t value)
{
    host_expect("a port to write", vga_port_out(&video.card, port, value));
}

static uint8_t in(uint16_t port)
{
    uint8_t value = 0;

    host_expect("a port to read", vga_port_in(&video.card, port, &value));

    return value;
}

/* A register of an index and a data port's. */
static uint8_t indexed(uint16_t port, uint8_t index)
{
    out(port, index);

    return in((uint16_t) (port + 1U));
}

static uint8_t attribute(uint8_t index)
{
    (void) in(0x3DA);
    out(0x3C0, index);

    return in(0x3C1);
}

/* What 13h leaves in the card, the data area and video memory. */
static void test_mode(void)
{
    GuestRegs regs;

    start(0x03);
    host_expect("text at first", !vga_shows_graphics(&video.card));
    fake.memory[PIXELS] = 0x55;
    fake.memory[PIXELS + 0xFFFFU] = 0x66;
    fake.memory[0xB8000] = 'x';
    (void) int10(0x0013, 0, 0, 0, &regs);
    host_expect_u32("00h's answer", regs.eax, 0x0020);
    host_expect("a picture", vga_shows_graphics(&video.card));
    host_expect_u32("its first pixel cleared", fake.memory[PIXELS], 0);
    host_expect_u32("and its memory's last", fake.memory[PIXELS + 0xFFFFU], 0);
    host_expect_u32("the text kept", fake.memory[0xB8000], 'x');
    host_expect_u32("40:49, the mode", fake.memory[DATA + 0x49], 0x13);
    host_expect_u32("40:4A, columns", fake.memory[DATA + 0x4A], 40);
    host_expect_u32("40:4D, a page's 2000h bytes", fake.memory[DATA + 0x4D], 0x20);
    host_expect_u32("40:60, no cursor", fake.memory[DATA + 0x61], 0);
    host_expect_u32("40:84, 25 rows", fake.memory[DATA + 0x84], 24);
    host_expect_u32("40:85, of 8 lines", fake.memory[DATA + 0x85], 8);
    (void) int10(0x0F00, 0, 0, 0, &regs);
    host_expect_u32("0Fh", regs.eax, 0x2813);
    host_expect_u32("400 lines", vga_lines(&video.card), 400);
    host_expect_u32("no text in a line's memory", video.card.crtc[VGA_CRTC_HEIGHT], 0x41);

    fake.memory[PIXELS] = 0x55;
    (void) int10(0x0093, 0, 0, 0, &regs);
    host_expect_u32("93h keeps the pixels", fake.memory[PIXELS], 0x55);
    host_expect_u32("and says so in the data area", fake.memory[DATA + 0x87] & 0x80U, 0x80);
    (void) int10(0x0F00, 0, 0, 0, &regs);
    host_expect_u32("and to 0Fh", regs.eax, 0x2893);

    /* Text's services draw no cells in a picture, but keep the cursor. */
    (void) int10(0x0E41, 0, 0, 0, &regs);
    host_expect_u32("no cell written", fake.memory[0xB8000], 'x');
    (void) int10(0x0300, 0, 0, 0, &regs);
    host_expect_u32("the cursor moved", regs.edx, 0x0001);

    (void) int10(0x0003, 0, 0, 0, &regs);
    host_expect_u32("text again", regs.eax, 0x0030);
    host_expect("no picture", !vga_shows_graphics(&video.card));
    host_expect_u32("its cells blank", fake.memory[0xB8000], ' ');
    host_expect("a mode not built", !int10(0x0008, 0, 0, 0, &regs));
}

static void test_pixels(void)
{
    GuestRegs regs;

    start(0x13);
    (void) int10(0x0CA7, 0, 319, 199, &regs);
    host_expect_u32("0Ch writes a pixel", fake.memory[PIXELS + 199U * 320U + 319U], 0xA7);
    fake.memory[PIXELS + 2U * 320U + 5U] = 0x3C;
    (void) int10(0x0D00, 0, 5, 2, &regs);
    host_expect_u32("0Dh reads one", regs.eax, 0x0D3C);

    start(0x03);
    (void) int10(0x0CA7, 0, 0, 0, &regs);
    host_expect_u32("none in text", fake.memory[PIXELS], 0);
}

/* The registers hold what is written, but for the bits a VGA has none of. */
static void test_registers(void)
{
    start(0x13);
    host_expect_u32("the miscellaneous output", in(0x3CC), 0x63);
    host_expect_u32("the sequencer's memory mode", indexed(0x3C4, 4), 0x0E);
    host_expect_u32("the graphics controller's mode", indexed(0x3CE, 5), 0x40);
    host_expect_u32("the CRTC's underline", indexed(0x3D4, 0x14), 0x40);
    host_expect_u32("the attribute controller's mode", attribute(0x10), 0x41);

    out(0x3C2, 0xE3);
    host_expect_u32("the output written", in(0x3CC), 0xE3);
    out(0x3C4, 2);
    out(0x3C5, 0xFF);
    host_expect_u32("the map mask has four bits", in(0x3C5), 0x0F);
    out(0x3CE, 5);
    out(0x3CF, 0xFF);
    host_expect_u32("the graphics mode has six", in(0x3CF), 0x7B);
    host_expect_u32("nothing past the sequencer's last", indexed(0x3C4, 7), 0);
    host_expect_u32("nor the graphics controller's", indexed(0x3CE, 9), 0);
    host_expect_u32("nor the CRTC's", indexed(0x3D4, 0x19), 0);

    /* The flip-flop: 3DAh's read makes the next byte an index. */
    (void) in(0x3DA);
    out(0x3C0, 0x21);
    out(0x3C0, 0x7F);
    host_expect_u32("a colour's six bits", in(0x3C1), 0x3F);
    host_expect_u32("the index and what it shows", in(0x3C0), 0x21);
    out(0x3C0, 0x22);
    (void) in(0x3DA);
    out(0x3C0, 0x31);
    out(0x3C0, 0xFF);
    host_expect_u32("the border's eight", attribute(0x11), 0xFF);
    host_expect_u32("the colour between them kept", attribute(0x02), 0x02);

    /* The CRTC's protection holds registers 0 to 7 but one bit. */
    out(0x3D4, 0x06);
    out(0x3D5, 0x0D);
    host_expect_u32("protected", in(0x3D5), 0xBF);
    out(0x3D4, 0x07);
    out(0x3D5, 0x00);
    host_expect_u32("but the compare's bit", in(0x3D5), 0x0F);
    out(0x3D4, 0x11);
    out(0x3D5, 0x0E);
    out(0x3D4, 0x07);
    out(0x3D5, 0x3E);
    host_expect_u32("written once it is off", in(0x3D5), 0x3E);

    host_expect_u32("a colour monitor", in(0x3C2), 0x10);
    host_expect_u32("the card is on", in(0x3C3), 0x01);
    host_expect("no port of a monochrome card", !vga_port_out(&video.card, 0x3B4, 0));
    host_expect("nor of a bank", !vga_port_out(&video.card, 0x3CD, 0));
}

/* The 768 bytes of the DAC, by its ports, as hash. */
static void expect_colours(const char *what, const char *sha256)
{
    uint8_t bytes[VGA_COLOURS * 3U];
    uint8_t digest[SHA256_DIGEST_SIZE];
    char hex[SHA256_HEX_SIZE];
    Sha256 hash;

    out(0x3C7, 0);
    for (uint32_t at = 0; at < sizeof(bytes); at++) {
        bytes[at] = in(0x3C9);
    }
    sha256_init(&hash);
    sha256_update(&hash, bytes, sizeof(bytes));
    sha256_final(&hash, digest);
    sha256_to_hex(digest, hex);
    host_expect_string(what, hex, sha256);
}

static void expect_colour(const char *what, uint8_t number, uint32_t expected)
{
    out(0x3C7, number);

    uint32_t red = in(0x3C9);
    uint32_t green = in(0x3C9);
    uint32_t blue = in(0x3C9);

    host_expect_u32(what, (red << 16) | (green << 8) | blue, expected);
}

/* Every colour of both kinds is the VGA BIOS's, compared once with one's bytes. */
static void test_first_colours(void)
{
    start(0x13);
    expect_colour("blue", 1, 0x00002A);
    expect_colour("brown", 6, 0x2A1500);
    expect_colour("dark grey", 8, 0x151515);
    expect_colour("yellow", 14, 0x3F3F15);
    expect_colour("the second grey", 17, 0x050505);
    expect_colour("the ring's blue", 32, 0x00003F);
    expect_colour("its red", 40, 0x3F0000);
    expect_colour("a step on", 41, 0x3F1000);
    expect_colour("the last ring's last", 247, 0x0B0C10);
    expect_colour("black after them", 248, 0x000000);
    expect_colours("256 colours",
                   "58d253e8f2d9b14a7dc486f5f4f04295d4c66ad04e00f3e16ce7580dfc50e6a4");
    start(0x03);
    expect_colour("text's brown", 0x14, 0x2A1500);
    expect_colour("the EGA's last", 63, 0x3F3F3F);
    expect_colour("nothing after it", 64, 0x000000);
    expect_colours("64 colours",
                   "e28f5714030f635f3c24519686fecaa478d0c44a7319d66ad2e9e7528e7321f0");
}

static void test_colour_ports(void)
{
    start(0x13);
    out(0x3C8, 0xFF);
    host_expect_u32("ready to write", in(0x3C7), 0x00);
    out(0x3C9, 0x3F);
    out(0x3C9, 0xFE);
    expect_colour("not taken before its third byte", 0xFF, 0x000000);
    out(0x3C8, 0xFF);
    out(0x3C9, 0x3F);
    out(0x3C9, 0xFE);
    out(0x3C9, 0x01);
    out(0x3C9, 0x0A);
    out(0x3C9, 0x0B);
    out(0x3C9, 0x0C);
    host_expect_u32("the next one's number", in(0x3C8), 0x01);
    expect_colour("six bits of each", 0xFF, 0x3F3E01);
    expect_colour("the next after the last is the first", 0x00, 0x0A0B0C);
    out(0x3C7, 0x10);
    host_expect_u32("ready to read", in(0x3C7), 0x03);
    host_expect_u32("the DAC one ahead", in(0x3C8), 0x11);
    host_expect_u32("the mask at first", in(0x3C6), 0xFF);
    out(0x3C6, 0x0F);
    host_expect_u32("and as it was written", in(0x3C6), 0x0F);
}

static void test_colour_calls(void)
{
    GuestRegs regs;

    start(0x13);
    (void) int10(0x1010, 0x0031, 0x1545, 0x2A00, &regs);
    expect_colour("1010h", 0x31, 0x2A1505);
    (void) int10(0x1015, 0x0031, 0, 0, &regs);
    host_expect_u32("1015h, red", regs.edx, 0x2A00);
    host_expect_u32("green and blue", regs.ecx, 0x1505);

    memcpy(&fake.memory[TABLE], "\x01\x02\x03\x44\x05\x06", 6);
    (void) int10(0x1012, 0x00FF, 2, 0, &regs);
    expect_colour("1012h", 0xFF, 0x010203);
    expect_colour("going round", 0x00, 0x040506);
    (void) int10(0x1017, 0x00FF, 2, 0x20, &regs);
    host_expect("1017h", memcmp(&fake.memory[TABLE + 0x20], "\x01\x02\x03\x04\x05\x06", 6) == 0);
    host_expect_u32("no more than it was asked", fake.memory[TABLE + 0x26], 0);
    (void) int10(0x1012, 0, 0, 0, &regs);
    expect_colour("none of none", 0x00, 0x040506);
    (void) int10(0x101B, 0x0031, 1, 0, &regs);
    expect_colour("101Bh", 0x31, 0x1A1A1A);

    (void) int10(0x1000, 0x7F05, 0, 0, &regs);
    host_expect_u32("1000h", attribute(0x05), 0x3F);
    (void) int10(0x1000, 0x7F15, 0, 0, &regs);
    host_expect_u32("no register 15h", attribute(0x14), 0x00);
    (void) int10(0x1001, 0x4200, 0, 0, &regs);
    host_expect_u32("1001h", attribute(0x11), 0x42);
    (void) int10(0x1007, 0x0005, 0, 0, &regs);
    host_expect_u32("1007h", regs.ebx, 0x3F05);
    (void) int10(0x1008, 0, 0, 0, &regs);
    host_expect_u32("1008h", regs.ebx, 0x4200);
    for (uint32_t at = 0; at < 17U; at++) {
        fake.memory[TABLE + at] = (uint8_t) (0x50U + at);
    }
    (void) int10(0x1002, 0, 0, 0, &regs);
    host_expect_u32("1002h, a colour", attribute(0x0F), 0x1F);
    host_expect_u32("and the border", attribute(0x11), 0x60);
    (void) int10(0x1009, 0, 0, 0x40, &regs);
    host_expect_u32("1009h, a colour", fake.memory[TABLE + 0x4F], 0x1F);
    host_expect_u32("and the border", fake.memory[TABLE + 0x50], 0x60);
    host_expect_u32("17 bytes of it", fake.memory[TABLE + 0x51], 0);

    (void) int10(0x1003, 0x0001, 0, 0, &regs);
    host_expect_u32("1003h", attribute(0x10), 0x49);
    (void) int10(0x1003, 0x0000, 0, 0, &regs);
    host_expect_u32("and off", attribute(0x10), 0x41);
    (void) int10(0x1013, 0x0301, 0, 0, &regs);
    host_expect_u32("1013h, a page of 64", attribute(0x14), 0x0C);
    (void) int10(0x101A, 0, 0, 0, &regs);
    host_expect_u32("101Ah", regs.ebx, 0x0300);
    (void) int10(0x1013, 0x0100, 0, 0, &regs);
    host_expect_u32("pages of 16", attribute(0x10), 0xC1);
    (void) int10(0x1013, 0x0B01, 0, 0, &regs);
    host_expect_u32("a page of them", attribute(0x14), 0x0B);
    (void) int10(0x101A, 0, 0, 0, &regs);
    host_expect_u32("101Ah of them", regs.ebx, 0x0B01);

    (void) int10(0x1018, 0x003F, 0, 0, &regs);
    host_expect_u32("1018h", in(0x3C6), 0x3F);
    (void) int10(0x1019, 0, 0, 0, &regs);
    host_expect_u32("1019h", regs.ebx, 0x003F);
    host_expect("a call not built", !int10(0x1004, 0, 0, 0, &regs));
}

/* How many of a second's retraces a program that reads 3DAh every @p step counts sees. */
static uint32_t retraces(uint32_t step)
{
    uint32_t seen = 0;
    bool last = true;

    for (uint32_t at = 0; at < 1193182U; at += step) {
        bool now;

        timer += step;
        now = (in(0x3DA) & 0x08U) != 0;
        seen += now && !last;
        last = now;
    }

    return seen;
}

/* The timer to the moment a retrace begins. */
static void to_retrace(void)
{
    while ((in(0x3DA) & 0x08U) != 0) {
        timer++;
    }
    while ((in(0x3DA) & 0x08U) == 0) {
        timer++;
    }
}

/* What 3DAh says @p lines later: 38 of the timer's counts are a line, a little more. */
static uint8_t later(uint32_t lines)
{
    timer += lines * 38U;

    return in(0x3DA);
}

/* Bits 0 of two reads together, one after the other: they differ where the picture is sent. */
static bool in_picture(void)
{
    uint8_t first = in(0x3DA);

    return ((first ^ in(0x3DA)) & 0x01U) != 0;
}

static void test_retrace(void)
{
    uint32_t left;

    start(0x13);
    host_expect_u32("70 a second", retraces(5), 70);
    host_expect_u32("seen by one who reads every 2 ms", retraces(2387), 70);

    /* 449 lines: the retrace's two, 35 dark, the picture's 400 and 12 dark. */
    to_retrace();
    host_expect_u32("a line later it is on", later(1), 0x09);
    host_expect_u32("then dark alone", later(1), 0x01);
    host_expect("dark at every read", !in_picture());
    host_expect_u32("until the picture", later(34), 0x01);
    host_expect("dark still", !in_picture());
    (void) later(2);
    host_expect("the picture's lines end at every other read", in_picture());
    host_expect_u32("and no retrace is there", in(0x3DA) & 0x08U, 0);
    (void) later(396);
    host_expect("its last lines", in_picture());
    (void) later(4);
    host_expect("dark below it", !in_picture());
    host_expect_u32("before the retrace", in(0x3DA) & 0x08U, 0);
    host_expect_u32("a frame later one has begun", later(449), 0x09);

    /* What is left until the next: 449 lines are 17025 counts of the timer and a bit. */
    to_retrace();
    left = vga_to_retrace(&video.card);
    host_expect_u32("a frame from one to the next", left, 17025);
    timer += left - 1U;
    host_expect_u32("the last count of it", vga_to_retrace(&video.card), 1);
    host_expect_u32("none has begun yet", in(0x3DA) & 0x08U, 0);
    timer += 1U;
    host_expect("a frame again", vga_to_retrace(&video.card) >= 17025U);
    host_expect_u32("and one has begun", in(0x3DA) & 0x08U, 0x08);

    /* As far as the timer goes and round it. */
    timer = 0xFFFFFFF0U;
    (void) in(0x3DA);
    (void) in(0x3DA);
    timer += 0x20;
    host_expect_u32("the timer going round is no retrace", (uint32_t) (in(0x3DA) & 0x08U), 0);

    /* 525 lines, as programs of 240 lines and more set them: 60 a second. */
    out(0x3D4, 0x11);
    out(0x3D5, 0x2C);
    out(0x3D4, 0x06);
    out(0x3D5, 0x0D);
    out(0x3D4, 0x07);
    out(0x3D5, 0x3E);
    host_expect_u32("60 a second", retraces(5), 60);
}

void test_vmhost_vga(void)
{
    test_mode();
    test_pixels();
    test_registers();
    test_first_colours();
    test_colour_ports();
    test_colour_calls();
    test_retrace();
}
