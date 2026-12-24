/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOSHOST's text screen (video.c) on the fake backend: a mode set, the
 * teletype's rules, 09h's cells, 01h's scaled cursor, pages, and the VGA's
 * ports, each read back from video memory, the data area and the CRTC.
 */
#include "host_test.h"

#include <string.h>

#include "bios.h"
#include "segments.h"
#include "video.h"
#include "vmhost_fake.h"

static VmhostFake fake;
static Vm vm;
static Video video;

/* The card's timer, which stands still here. */
static uint32_t counts(void *context)
{
    (void) context;

    return 0;
}

/* No memory of the card's own: its pixels are the guest's, where these checks read them. */
static uint8_t *no_memory(void *context, uint32_t size)
{
    (void) context;
    (void) size;

    return NULL;
}

static const VideoHost video_host = {counts, no_memory, NULL, NULL, NULL};

static uint16_t cell(uint32_t row, uint32_t column)
{
    uint32_t at = 0xB8000U + (row * 80U + column) * 2U;

    return (uint16_t) (fake.memory[at] | (fake.memory[at + 1] << 8));
}

static uint16_t data16(uint32_t at)
{
    return (uint16_t) (fake.memory[0x400 + at] | (fake.memory[0x400 + at + 1] << 8));
}

static void call(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx, GuestRegs *regs)
{
    memset(regs, 0, sizeof(*regs));
    regs->eax = ax;
    regs->ebx = bx;
    regs->ecx = cx;
    regs->edx = dx;
    host_expect("INT 10h served", video_call(&video, &vm, regs));
}

static void start(void)
{
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&vm));
    host_expect("the screen started", video_start(&video, &vm, &video_host, NULL));
    call(0x0003, 0, 0, 0, &regs);
}

static uint16_t crtc_cursor(void)
{
    return (uint16_t) ((video.card.crtc[VGA_CRTC_CURSOR_HIGH] << 8) |
                       video.card.crtc[VGA_CRTC_CURSOR_LOW]);
}

static void test_mode(void)
{
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&vm));
    host_expect("the screen started", video_start(&video, &vm, &video_host, NULL));
    host_expect_u32("the cursor's lines at the start", video.card.crtc[VGA_CRTC_CURSOR_START],
                    0x0E);
    call(0x0003, 0, 0, 0, &regs);
    host_expect_u32("AL 30h after it", regs.eax & 0xFF, 0x30);
    host_expect_u32("video memory blank", cell(24, 79), 0x0720);
    host_expect_u32("the shape 00h stores", data16(0x60), 0x0607);
    host_expect_u32("the mode's own lines in the CRTC", video.card.crtc[VGA_CRTC_CURSOR_START],
                    0x0D);
    fake.memory[0xB8000] = 'k';
    call(0x0083, 0, 0, 0, &regs);
    host_expect_u32("83h keeps video memory", fake.memory[0xB8000], 'k');
    host_expect_u32("and says so at 40:87", fake.memory[0x487] & 0x80, 0x80);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x0007;
    host_expect("a monochrome card's mode is not built", !video_call(&video, &vm, &regs));
}

/* What the card shows, as DOSHOST asks for it at each flush. */
static void expect_shape(const char *name, uint16_t columns, uint16_t rows, uint16_t height)
{
    VideoShape shape;

    video_shape(&video, &shape);
    host_expect(name, shape.columns == columns && shape.pitch == columns && shape.rows == rows &&
                          shape.height == height && shape.start == 0);
}

/* The fonts that count the rows anew, by INT 10h and by the CRTC's registers alone. */
static void test_rows(void)
{
    GuestRegs regs;

    start();
    expect_shape("80 by 25 at the start", 80, 25, 16);
    call(0x0001, 0, 0, 0, &regs);
    expect_shape("40 by 25", 40, 25, 16);
    host_expect_u32("its page", data16(0x4C), 0x0800);

    call(0x0003, 0, 0, 0, &regs);
    call(0x0200, 0, 0, 0x0306, &regs);
    call(0x1112, 0, 0, 0, &regs);
    expect_shape("50 rows of 8 lines", 80, 50, 8);
    host_expect_u32("the data area's rows", fake.memory[0x484], 49);
    host_expect_u32("its character", data16(0x85), 8);
    host_expect_u32("its page", data16(0x4C), 0x2000);
    host_expect_u32("the cursor stays", data16(0x50), 0x0306);
    host_expect_u32("and fits the cell", video.card.crtc[VGA_CRTC_CURSOR_END], 7);
    call(0x0200, 0, 0, 0x314F, &regs);
    host_expect("Z at the last cell", video_teletype(&video, &vm, 'Z', 0, 7));
    host_expect_u32("the 50 rows scrolled", cell(48, 79), 0x075A);
    call(0x1130, 0, 0, 0, &regs);
    host_expect_u32("1130h's last row", regs.edx & 0xFF, 49);

    call(0x1111, 0, 0, 0, &regs);
    expect_shape("28 rows of 14 lines", 80, 28, 14);
    host_expect_u32("the cursor on the last line", video.card.crtc[VGA_CRTC_CURSOR_END], 13);
    call(0x1114, 0, 0, 0, &regs);
    expect_shape("25 rows of 16 lines", 80, 25, 16);
    call(0x1110, 0x0A00, 0, 0, &regs);
    expect_shape("a program's own font, 10 lines high", 80, 40, 10);
    call(0x1110, 0, 0, 0, &regs);
    expect_shape("no font of no lines", 80, 40, 10);
    call(0x1102, 0, 0, 0, &regs);
    expect_shape("a font alone", 80, 40, 10);

    call(0x1201, 0x0030, 0, 0, &regs);
    host_expect_u32("12h's answer", regs.eax & 0xFF, 0x12);
    call(0x0003, 0, 0, 0, &regs);
    expect_shape("a mode set is 25 rows, 350 lines asked or not", 80, 25, 16);
    host_expect_u32("the data area's rows again", fake.memory[0x484], 24);

    (void) vga_port_out(&video.card, 0x3D4, VGA_CRTC_HEIGHT);
    (void) vga_port_out(&video.card, 0x3D5, 0x47);
    expect_shape("50 rows by the CRTC", 80, 50, 8);
    (void) vga_port_out(&video.card, 0x3D5, 0xC7);
    expect_shape("each line twice", 80, 25, 8);
    (void) vga_port_out(&video.card, 0x3D4, VGA_CRTC_COLUMNS);
    (void) vga_port_out(&video.card, 0x3D5, 0x27);
    host_expect_u32("a protected register kept", video.card.crtc[VGA_CRTC_COLUMNS], 0x4F);
    (void) vga_port_out(&video.card, 0x3D4, VGA_CRTC_RETRACE_END);
    (void) vga_port_out(&video.card, 0x3D5, 0x0E);
    (void) vga_port_out(&video.card, 0x3D4, VGA_CRTC_COLUMNS);
    (void) vga_port_out(&video.card, 0x3D5, 0x27);
    host_expect_u32("then written", video.card.crtc[VGA_CRTC_COLUMNS], 0x27);
}

static void test_teletype(void)
{
    GuestRegs regs;

    start();
    host_expect("A", video_teletype(&video, &vm, 'A', 0, 7));
    host_expect("TAB", video_teletype(&video, &vm, 0x09, 0, 7));
    host_expect_u32("TAB is a glyph", cell(0, 1), 0x0709);
    host_expect("BS", video_teletype(&video, &vm, 0x08, 0, 7));
    host_expect_u32("BS goes back without erasing", data16(0x50), 0x0001);
    host_expect_u32("the TAB still there", cell(0, 1), 0x0709);
    host_expect("LF", video_teletype(&video, &vm, 0x0A, 0, 7));
    host_expect_u32("LF goes down only", data16(0x50), 0x0101);
    host_expect("CR", video_teletype(&video, &vm, 0x0D, 0, 7));
    host_expect_u32("CR goes to column 0", data16(0x50), 0x0100);
    host_expect_u32("the CRTC's cursor follows", crtc_cursor(), 80);

    call(0x0200, 0, 0, 0x184F, &regs);
    host_expect("Z at the last cell", video_teletype(&video, &vm, 'Z', 0, 7));
    host_expect_u32("the page scrolled", cell(23, 79), 0x075A);
    host_expect_u32("the cursor at the last row's start", data16(0x50), 0x1800);

    call(0x0920, 0x001E, 1, 0, &regs);
    host_expect("LF on the last row", video_teletype(&video, &vm, 0x0A, 0, 7));
    host_expect_u32("the new row takes the attribute under the cursor", cell(24, 0), 0x1E20);
}

static void test_cells_and_shapes(void)
{
    GuestRegs regs;

    start();
    call(0x0200, 0, 0, 0x054E, &regs);
    call(0x0951, 0x002F, 5, 0, &regs);
    host_expect_u32("09h's cells run on into the next row", cell(6, 2), 0x2F51);
    host_expect_u32("and the cursor stays", data16(0x50), 0x054E);
    call(0x0A4B, 0, 2, 0, &regs);
    host_expect_u32("0Ah keeps the attributes", cell(5, 78), 0x2F4B);

    call(0x0100, 0, 0x0607, 0, &regs);
    host_expect_u32("0607h scaled to 0Eh", video.card.crtc[VGA_CRTC_CURSOR_START], 0x0E);
    host_expect_u32("and 0Fh", video.card.crtc[VGA_CRTC_CURSOR_END], 0x0F);
    host_expect_u32("stored as given", data16(0x60), 0x0607);
    call(0x0100, 0, 0x0007, 0, &regs);
    host_expect_u32("0007h fills the cell", video.card.crtc[VGA_CRTC_CURSOR_START], 0x00);
    host_expect_u32("  to its end", video.card.crtc[VGA_CRTC_CURSOR_END], 0x0F);
    call(0x0100, 0, 0x0407, 0, &regs);
    host_expect_u32("0407h its lower half", video.card.crtc[VGA_CRTC_CURSOR_START], 0x08);
    call(0x0100, 0, 0x2000, 0, &regs);
    host_expect_u32("2000h hides it", video.card.crtc[VGA_CRTC_CURSOR_START], VIDEO_CURSOR_OFF);
    call(0x0100, 0, 0x000F, 0, &regs);
    host_expect_u32("000Fh as it is", video.card.crtc[VGA_CRTC_CURSOR_END], 0x0F);
    call(0x1201, 0x0034, 0, 0, &regs);
    host_expect_u32("12h's 34h: its answer", regs.eax & 0xFF, 0x12);
    host_expect_u32("40:87 says so, and keeps the rest", data16(0x87), 0xF961);
    call(0x0100, 0, 0x0607, 0, &regs);
    host_expect_u32("0607h as it is", video.card.crtc[VGA_CRTC_CURSOR_START], 0x06);
    call(0x1200, 0x0034, 0, 0, &regs);
    call(0x0100, 0, 0x0607, 0, &regs);
    host_expect_u32("and scaled again", video.card.crtc[VGA_CRTC_CURSOR_START], 0x0E);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x1202;
    regs.ebx = 0x0034;
    host_expect("no third way", !video_call(&video, &vm, &regs));

    call(0x0501, 0, 0, 0, &regs);
    host_expect_u32("page 1's start", data16(0x4E), 0x1000);
    host_expect_u32("the CRTC's start in words", video.card.crtc[VGA_CRTC_START_HIGH], 0x08);
    call(0x0200, 0x0100, 0, 0x0306, &regs);
    host_expect_u32("page 1's own cursor", data16(0x52), 0x0306);
    host_expect_u32("the CRTC's cursor on page 1", crtc_cursor(), 0x0800 + 3 * 80 + 6);
    call(0x0500, 0, 0, 0, &regs);
    host_expect_u32("page 0's cursor kept", data16(0x50), 0x054E);
}

/* 1Bh's 64 bytes, as D1VID read them on Windows 95 but for the cursors; what another page size
 * makes. */
static void test_state(void)
{
    static const uint8_t standing[] = {0x03, 0x50, 0x00, 0x00, 0x10, 0x00, 0x00, 0x05, 0x03};
    GuestRegs regs;
    const uint8_t *state = &fake.memory[0x10000];
    const uint8_t *table;

    start();
    memset(&fake.memory[0x10000], 0xEE, 0x50);
    call(0x0200, 0, 0, 0x0305, &regs);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0xABCD1B00U;
    regs.es = 0x1000;
    host_expect("1Bh served", video_call(&video, &vm, &regs));
    host_expect_u32("its answer", regs.eax, 0xABCD1B1BU);
    host_expect("mode, columns, page and cursor",
                memcmp(&state[4], standing, sizeof(standing)) == 0);
    host_expect_u32("the CRTC's port", (uint32_t) (state[0x1E] | (state[0x1F] << 8)), 0x03D4);
    host_expect_u32("the last row", state[0x22], 24);
    host_expect_u32("the character", state[0x23], 16);
    host_expect_u32("a VGA", state[0x25], 0x08);
    host_expect_u32("16 colours", state[0x27], 16);
    host_expect_u32("8 pages", state[0x29], 8);
    host_expect_u32("400 lines", state[0x2A], 2);
    host_expect_u32("256 KB", state[0x31], 3);
    host_expect_u32("the last byte", state[0x3F], 0);
    host_expect_u32("and none after it", state[0x40], 0xEE);
    table = &fake.memory[((uint32_t) (state[2] | (state[3] << 8)) << 4) +
                         (uint32_t) (state[0] | (state[1] << 8))];
    host_expect_u32("the table: modes 0 to 6", table[0], 0x7F);
    host_expect_u32("  0Dh and 0Eh", table[1], 0x60);
    host_expect_u32("  eight character sets", table[8], 8);
    host_expect_u32("  two of them at once", table[9], 2);
    host_expect_u32("its lines: 200, 350, 400", table[7], 0x07);

    call(0x1112, 0, 0, 0, &regs);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x1B00;
    regs.es = 0x1000;
    (void) video_call(&video, &vm, &regs);
    host_expect_u32("50 rows", state[0x22], 49);
    host_expect_u32("4 pages of them", state[0x29], 4);
    regs.eax = 0x1B00;
    regs.ebx = 1;
    host_expect("no other kind of it", !video_call(&video, &vm, &regs));
}

static void test_ports(void)
{
    uint8_t value = 0;

    start();
    host_expect("index", vga_port_out(&video.card, 0x3D4, 0x0E));
    host_expect("data", vga_port_out(&video.card, 0x3D5, 0x06));
    host_expect_u32("the CRTC moved", video.card.crtc[VGA_CRTC_CURSOR_HIGH], 0x06);
    host_expect_u32("and the data area did not", data16(0x50), 0);
    host_expect("read", vga_port_in(&video.card, 0x3D5, &value));
    host_expect_u32("reads back", value, 0x06);
    (void) vga_port_in(&video.card, 0x3DA, &value);
    host_expect("attribute index", vga_port_out(&video.card, 0x3C0, 0x10));
    host_expect("attribute data", vga_port_out(&video.card, 0x3C0, 0x08));
    host_expect_u32("blink set by the port", video.card.attribute[VGA_ATTRIBUTE_MODE], 0x08);
    host_expect("not a port of the screen's", !vga_port_in(&video.card, 0x3B4, &value));
}

/* A DPMI client in protected mode: the screen where it always is, 13h's text by ES:EBP. */
static void test_client(void)
{
    static CpuSegments segments;
    CpuDescriptor flat = cpu_descriptor(0, 0xFFFFFFFFU, CpuSegmentData32);
    uint32_t at = 0x12345U;
    GuestRegs regs = {0};
    uint16_t selector = 0;

    start();
    memset(&segments, 0, sizeof(segments));
    cpu_segments_start(&vm, &segments);
    vm.low = true;
    vm.wide = true;
    host_expect("A", video_teletype(&video, &vm, 'A', 0, 7));
    host_expect_u32("on the screen", cell(0, 0), 0x0741);
    host_expect_u32("the cursor past it", data16(0x50), 0x0001);
    host_expect("a flat selector", cpu_selectors_alloc(&vm, 1, &selector) &&
                                       cpu_segments_set(&vm, selector, 1, &flat));
    memcpy(&fake.arena[at], "far", 3);
    regs.eax = 0x1301;
    regs.ebx = 0x001E;
    regs.ecx = 3;
    regs.edx = 0x0205;
    regs.es = selector;
    regs.ebp = VMHOST_FAKE_ARENA_BASE + at;
    host_expect("13h", video_call(&video, &vm, &regs));
    host_expect("its text from past 64 KB", cell(2, 5) == 0x1E66 && cell(2, 7) == 0x1E72);
}

void test_vmhost_video(void)
{
    test_mode();
    test_rows();
    test_teletype();
    test_cells_and_shapes();
    test_state();
    test_ports();
    test_client();
}
