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
#include "video.h"
#include "vmhost_fake.h"

static VmhostFake fake;
static Vm vm;
static Video video;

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
    host_expect("the screen started", video_start(&video, &vm));
    call(0x0003, 0, 0, 0, &regs);
}

static uint16_t crtc_cursor(void)
{
    return (uint16_t) ((video.crtc[VIDEO_CRTC_CURSOR_HIGH] << 8) |
                       video.crtc[VIDEO_CRTC_CURSOR_LOW]);
}

static void test_mode(void)
{
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&vm));
    host_expect("the screen started", video_start(&video, &vm));
    host_expect_u32("the cursor's lines at the start", video.crtc[VIDEO_CRTC_CURSOR_START], 0x0E);
    call(0x0003, 0, 0, 0, &regs);
    host_expect_u32("AL 30h after it", regs.eax & 0xFF, 0x30);
    host_expect_u32("video memory blank", cell(24, 79), 0x0720);
    host_expect_u32("the shape 00h stores", data16(0x60), 0x0607);
    host_expect_u32("the mode's own lines in the CRTC", video.crtc[VIDEO_CRTC_CURSOR_START], 0x0D);
    fake.memory[0xB8000] = 'k';
    call(0x0083, 0, 0, 0, &regs);
    host_expect_u32("83h keeps video memory", fake.memory[0xB8000], 'k');
    host_expect_u32("and says so at 40:87", fake.memory[0x487] & 0x80, 0x80);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x0004;
    host_expect("a graphics mode is not built", !video_call(&video, &vm, &regs));
}

static void test_teletype(void)
{
    GuestRegs regs;

    start();
    host_expect("A", video_teletype(&video, &vm, 'A', 0));
    host_expect("TAB", video_teletype(&video, &vm, 0x09, 0));
    host_expect_u32("TAB is a glyph", cell(0, 1), 0x0709);
    host_expect("BS", video_teletype(&video, &vm, 0x08, 0));
    host_expect_u32("BS goes back without erasing", data16(0x50), 0x0001);
    host_expect_u32("the TAB still there", cell(0, 1), 0x0709);
    host_expect("LF", video_teletype(&video, &vm, 0x0A, 0));
    host_expect_u32("LF goes down only", data16(0x50), 0x0101);
    host_expect("CR", video_teletype(&video, &vm, 0x0D, 0));
    host_expect_u32("CR goes to column 0", data16(0x50), 0x0100);
    host_expect_u32("the CRTC's cursor follows", crtc_cursor(), 80);

    call(0x0200, 0, 0, 0x184F, &regs);
    host_expect("Z at the last cell", video_teletype(&video, &vm, 'Z', 0));
    host_expect_u32("the page scrolled", cell(23, 79), 0x075A);
    host_expect_u32("the cursor at the last row's start", data16(0x50), 0x1800);

    call(0x0920, 0x001E, 1, 0, &regs);
    host_expect("LF on the last row", video_teletype(&video, &vm, 0x0A, 0));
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
    host_expect_u32("0607h scaled to 0Eh", video.crtc[VIDEO_CRTC_CURSOR_START], 0x0E);
    host_expect_u32("and 0Fh", video.crtc[VIDEO_CRTC_CURSOR_END], 0x0F);
    host_expect_u32("stored as given", data16(0x60), 0x0607);
    call(0x0100, 0, 0x0007, 0, &regs);
    host_expect_u32("0007h fills the cell", video.crtc[VIDEO_CRTC_CURSOR_START], 0x00);
    host_expect_u32("  to its end", video.crtc[VIDEO_CRTC_CURSOR_END], 0x0F);
    call(0x0100, 0, 0x0407, 0, &regs);
    host_expect_u32("0407h its lower half", video.crtc[VIDEO_CRTC_CURSOR_START], 0x08);
    call(0x0100, 0, 0x2000, 0, &regs);
    host_expect_u32("2000h hides it", video.crtc[VIDEO_CRTC_CURSOR_START], VIDEO_CURSOR_OFF);
    call(0x0100, 0, 0x000F, 0, &regs);
    host_expect_u32("000Fh as it is", video.crtc[VIDEO_CRTC_CURSOR_END], 0x0F);

    call(0x0501, 0, 0, 0, &regs);
    host_expect_u32("page 1's start", data16(0x4E), 0x1000);
    host_expect_u32("the CRTC's start in words", video.crtc[VIDEO_CRTC_START_HIGH], 0x08);
    call(0x0200, 0x0100, 0, 0x0306, &regs);
    host_expect_u32("page 1's own cursor", data16(0x52), 0x0306);
    host_expect_u32("the CRTC's cursor on page 1", crtc_cursor(), 0x0800 + 3 * 80 + 6);
    call(0x0500, 0, 0, 0, &regs);
    host_expect_u32("page 0's cursor kept", data16(0x50), 0x054E);
}

static void test_ports(void)
{
    uint8_t first = 0;
    uint8_t second = 0;
    uint8_t value = 0;

    start();
    host_expect("3DAh", video_port_in(&video, 0x3DA, &first));
    host_expect("3DAh again", video_port_in(&video, 0x3DA, &second));
    host_expect_u32("bits 0 and 3 together, toggling", (uint32_t) (first ^ second), 0x09);
    host_expect("index", video_port_out(&video, 0x3D4, 0x0E));
    host_expect("data", video_port_out(&video, 0x3D5, 0x06));
    host_expect_u32("the CRTC moved", video.crtc[VIDEO_CRTC_CURSOR_HIGH], 0x06);
    host_expect_u32("and the data area did not", data16(0x50), 0);
    host_expect("read", video_port_in(&video, 0x3D5, &value));
    host_expect_u32("reads back", value, 0x06);
    (void) video_port_in(&video, 0x3DA, &value);
    host_expect("attribute index", video_port_out(&video, 0x3C0, 0x10));
    host_expect("attribute data", video_port_out(&video, 0x3C0, 0x08));
    host_expect("blink set by the port", video.blink);
    host_expect("not a port of the screen's", !video_port_in(&video, 0x3B4, &value));
}

void test_vmhost_video(void)
{
    test_mode();
    test_teletype();
    test_cells_and_shapes();
    test_ports();
}
