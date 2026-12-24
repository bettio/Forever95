/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VESA's calls to DOSHOST's card (vesa.c) on the fake backend: what the two
 * blocks say and where they end; a mode set, kept, refused and left; the
 * window over the card's memory; a row's length and the picture's start; the
 * colours; and when each of them waits for a retrace. What Windows 95
 * answered to the first of them is held by run.dos_vid_101 and its like.
 */
#include <string.h>

#include "bios.h"
#include "host_test.h"
#include "picture.h"
#include "vesa.h"
#include "vmhost_fake.h"

#define DONE 0x004FU
#define REFUSED 0x014FU

/* Where a call's block is in the guest's memory, and what is there before it. */
#define BLOCK_SEGMENT 0x3000U
#define BLOCK_OFFSET 0x0120U
#define BLOCK (BLOCK_SEGMENT * 16U + BLOCK_OFFSET)
#define UNTOUCHED 0xEEU

/* A frame of 480 lines by the timer: 525 lines of 9707 parts in 256 of a count. */
#define FRAME_COUNTS 19907U

static VmhostFake vesa_fake;
static Vm vesa_vm;
static Video vesa_video;
static uint8_t vesa_ram[VGA_CARD_MEMORY];
static bool vesa_ram_there;
static bool vesa_window_there;
static uint32_t vesa_window;
static uint32_t vesa_timer;
static uint32_t vesa_moves;
static uint32_t vesa_waits;
static uint32_t vesa_waited;
/* How many times the picture had moved when the last wait began. */
static uint32_t vesa_moves_before;

static uint32_t vesa_counts(void *context)
{
    (void) context;

    return vesa_timer;
}

static uint8_t *vesa_ram_asked(void *context, uint32_t size)
{
    host_expect("a megabyte for the card", context == &vesa_fake && size == 0x100000U);

    return vesa_ram_there ? vesa_ram : NULL;
}

static bool vesa_window_set(void *context, uint32_t offset)
{
    (void) context;
    if (vesa_window_there) {
        vesa_window = offset;
    }

    return vesa_window_there;
}

static void vesa_moved(void *context)
{
    host_expect("the host's context for a move", context == &vesa_fake);
    vesa_moves++;
}

static void vesa_wait(void *context, uint32_t wanted)
{
    host_expect("the host's context for a wait", context == &vesa_fake);
    vesa_waits++;
    vesa_waited = wanted;
    vesa_moves_before = vesa_moves;
    vesa_timer += wanted;
}

static const VideoHost vesa_host = {vesa_counts, vesa_ram_asked, vesa_window_set, vesa_moved,
                                    vesa_wait};

static void vesa_start(void)
{
    vmhost_fake_start(&vesa_vm, &vesa_fake, NULL, 0);
    memset(vesa_ram, 0, sizeof(vesa_ram));
    vesa_ram_there = true;
    vesa_window_there = true;
    vesa_window = 1;
    vesa_timer = 0;
    vesa_moves = 0;
    vesa_waits = 0;
    host_expect("the BIOS laid", bios_start(&vesa_vm));
    host_expect("the screen started", video_start(&vesa_video, &vesa_vm, &vesa_host, &vesa_fake));
}

/* INT 10h with ES:DI at the block. @p answer is AX's. */
static GuestRegs vesa_int(const char *what, uint16_t ax, uint32_t bx, uint32_t cx, uint32_t dx,
                          uint16_t answer)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = 0xAAAA0000U | ax;
    regs.ebx = 0xBBBB0000U | bx;
    regs.ecx = 0xCCCC0000U | cx;
    regs.edx = 0xDDDD0000U | dx;
    regs.es = BLOCK_SEGMENT;
    regs.edi = BLOCK_OFFSET;
    host_expect("served", video_call(&vesa_video, &vesa_vm, &regs));
    host_expect_u32(what, regs.eax, 0xAAAA0000U | answer);

    return regs;
}

static uint32_t vesa_word(uint32_t at)
{
    const uint8_t *byte = &vesa_fake.memory[BLOCK + at];

    return byte[0] | ((uint32_t) byte[1] << 8);
}

static uint32_t vesa_long(uint32_t at)
{
    return vesa_word(at) | (vesa_word(at + 2U) << 16);
}

/* The text a far pointer in the block is to. */
static const char *vesa_text(uint32_t at)
{
    return (const char *) &vesa_fake.memory[vesa_word(at + 2U) * 16U + vesa_word(at)];
}

/* How many bytes from the block's start on are no longer as they were. */
static uint32_t vesa_written(void)
{
    uint32_t last = 0;

    for (uint32_t at = 0; at < 0x800U; at++) {
        if (vesa_fake.memory[BLOCK + at] != UNTOUCHED) {
            last = at + 1U;
        }
    }

    return last;
}

static void vesa_block(void)
{
    memset(&vesa_fake.memory[BLOCK], UNTOUCHED, 0x800U);
}

static void test_vesa_bios(void)
{
    static const uint8_t list[] = {0x00, 0x01, 0x01, 0x01, 0x03, 0x01, 0x05, 0x01, 0xFF, 0xFF};

    vesa_start();
    vesa_block();
    (void) vesa_int("the BIOS described", 0x4F00, 0, 0, 0, DONE);
    host_expect_u32("256 bytes for a caller of VESA 1", vesa_written(), 256);
    host_expect("VESA", memcmp(&vesa_fake.memory[BLOCK], "VESA", 4) == 0);
    host_expect_u32("its version", vesa_word(4), 0x0200);
    host_expect("its name", strcmp(vesa_text(6), "Forever95 DOS") == 0);
    host_expect_u32("nothing it can do", vesa_long(10), 0);
    host_expect("its modes", memcmp(vesa_text(14), list, sizeof(list)) == 0);
    host_expect_u32("a megabyte, by 64 KB", vesa_word(18), 16);
    host_expect("VESA 2's names are not for this caller",
                vesa_long(20) == 0 && vesa_long(24) == 0 && vesa_long(28) == 0);

    vesa_block();
    memcpy(&vesa_fake.memory[BLOCK], "VBE2", 4);
    (void) vesa_int("the BIOS described to one of VESA 2", 0x4F00, 0, 0, 0, DONE);
    host_expect_u32("512 bytes", vesa_written(), 512);
    host_expect("VESA again", memcmp(&vesa_fake.memory[BLOCK], "VESA", 4) == 0);
    host_expect("its maker, product and revision",
                strcmp(vesa_text(22), "Forever95 DOS") == 0 &&
                    strcmp(vesa_text(26), "Forever95 DOS") == 0 &&
                    strcmp(vesa_text(30), "Forever95 DOS") == 0);
    host_expect("the same modes", memcmp(vesa_text(14), list, sizeof(list)) == 0);
}

static void expect_mode(uint16_t number, uint32_t width, uint32_t height, uint32_t pages)
{
    vesa_block();
    (void) vesa_int("a mode described", 0x4F01, 0, number, 0, DONE);
    host_expect_u32("256 bytes", vesa_written(), 256);
    host_expect_u32("what it can do", vesa_word(0), 0x00BB);
    host_expect_u32("a window to read and to write, and no other", vesa_word(2), 0x0007);
    host_expect("steps of 16 KB, 64 KB seen", vesa_word(4) == 16 && vesa_word(6) == 64);
    host_expect("at A000h, no other", vesa_word(8) == 0xA000 && vesa_word(10) == 0);
    host_expect("a row's bytes and the size",
                vesa_word(16) == width && vesa_word(18) == width && vesa_word(20) == height);
    host_expect_u32("a character's cell", vesa_word(22), 0x1008);
    host_expect("one plane of eight bits, one bank",
                vesa_word(24) == 0x0801 && vesa_fake.memory[BLOCK + 26] == 1);
    host_expect_u32("a byte a pixel", vesa_fake.memory[BLOCK + 27], 4);
    host_expect_u32("pictures besides the first", vesa_fake.memory[BLOCK + 29], pages);
    host_expect_u32("all of the memory in one piece", vesa_long(40), 0xFC000000U);
}

static void test_vesa_modes(void)
{
    static const uint8_t window_code[] = {0xB8, 0x05, 0x4F, 0xCD, 0x10, 0xCB};

    vesa_start();
    expect_mode(0x0100, 640, 400, 3);
    expect_mode(0x0101, 640, 480, 2);
    expect_mode(0x0103, 800, 600, 1);
    expect_mode(0x0105, 1024, 768, 0);
    host_expect("the window's code, MOV AX, 4F05h; INT 10h; RETF",
                memcmp(vesa_text(12), window_code, sizeof(window_code)) == 0);
    /* The flags of 02h are not a mode's. */
    expect_mode(0xC101, 640, 480, 2);
    vesa_block();
    (void) vesa_int("one with more memory than there is", 0x4F01, 0, 0x0107, 0, REFUSED);
    (void) vesa_int("one of 16 bits a pixel", 0x4F01, 0, 0x0111, 0, REFUSED);
    (void) vesa_int("one of 16 colours", 0x4F01, 0, 0x0102, 0, REFUSED);
    (void) vesa_int("one of the BIOS's own", 0x4F01, 0, 0x0013, 0, REFUSED);
    host_expect_u32("nothing written for those", vesa_written(), 0);
}

/* The picture the card shows, from @p start on, @p pitch bytes a row. */
static void expect_picture(const char *what, uint32_t width, uint32_t height, uint32_t start,
                           uint32_t pitch)
{
    Picture picture;

    host_expect(what, picture_shape(&vesa_video.card, &picture) && picture.width == width &&
                          picture.height == height && picture.across == 1 && picture.down == 1 &&
                          picture.start == start && picture.pitch == pitch && picture.whole_only &&
                          picture.wrap == VGA_CARD_MEMORY);
}

/* What the BIOS's data area keeps: the mode, the columns, the rows less one, a cell's lines. */
static void expect_data(const char *what, uint8_t mode, uint8_t columns, uint8_t rows)
{
    const uint8_t *data = &vesa_fake.memory[0x400];

    host_expect(what, data[0x49] == mode && data[0x4A] == columns && data[0x4B] == 0 &&
                          data[0x84] == rows && data[0x85] == 16 && data[0x86] == 0);
}

static void test_vesa_set(void)
{
    vesa_start();
    memset(vesa_ram, 0x55, sizeof(vesa_ram));
    (void) vesa_int("640x480 set", 0x4F02, 0x0101, 0, 0, DONE);
    expect_picture("640x480 shown", 640, 480, 0, 640);
    expect_data("80 columns, 30 rows", 0xFF, 80, 29);
    host_expect("A000h is the memory's beginning", vesa_window == 0);
    host_expect("the memory cleared, to its end",
                vesa_ram[0] == 0 && vesa_ram[VGA_CARD_MEMORY - 1U] == 0);
    host_expect_u32("which it is", vesa_int("asked", 0x4F03, 0, 0, 0, DONE).ebx, 0xBBBB0101U);
    host_expect_u32("no memory kept", vesa_fake.memory[0x487] & 0x80, 0);

    vesa_ram[70000] = 0x66;
    (void) vesa_int("800x600, linear, its memory kept", 0x4F02, 0xC103, 0, 0, DONE);
    expect_picture("800x600 shown", 800, 600, 0, 800);
    expect_data("100 columns, 37 rows", 0xFF, 100, 36);
    host_expect_u32("the memory kept", vesa_ram[70000], 0x66);
    host_expect_u32("and said so at 40:87", vesa_fake.memory[0x487] & 0x80, 0x80);
    host_expect_u32("with the flags it was set with", vesa_int("asked", 0x4F03, 0, 0, 0, DONE).ebx,
                    0xBBBBC103U);

    (void) vesa_int("1024x768 set", 0x4F02, 0x0105, 0, 0, DONE);
    expect_picture("1024x768 shown", 1024, 768, 0, 1024);
    expect_data("128 columns, 48 rows", 0xFF, 128, 47);
    (void) vesa_int("640x400 set", 0x4F02, 0x0100, 0, 0, DONE);
    expect_picture("640x400 shown", 640, 400, 0, 640);
    expect_data("80 columns, 25 rows", 0xFF, 80, 24);

    host_expect_u32("1280x1024 refused", vesa_int("refused", 0x4F02, 0x0107, 0, 0, REFUSED).ebx,
                    0xBBBB0107U);
    expect_picture("the last one shown still", 640, 400, 0, 640);

    (void) vesa_int("one of the BIOS's own set", 0x4F02, 0x0013, 0, 0, DONE);
    host_expect("shown as the registers have it",
                !vesa_video.card.large.shown && vesa_fake.memory[0x449] == 0x13);
    host_expect_u32("and told by its number", vesa_int("asked", 0x4F03, 0, 0, 0, DONE).ebx,
                    0xBBBB0013U);
    (void) vesa_int("one of those not built", 0x4F02, 0x0007, 0, 0, REFUSED);
    (void) vesa_int("a VESA one again", 0x4F02, 0x0101, 0, 0, DONE);
    (void) vesa_int("text by 00h", 0x0003, 0, 0, 0, 0x0030);
    host_expect("text it is, over the guest's own memory",
                !vesa_video.card.large.shown && vesa_window == VIDEO_WINDOW_OWN);

    vesa_start();
    vesa_ram_there = false;
    (void) vesa_int("none without the card's memory", 0x4F02, 0x0101, 0, 0, REFUSED);
    host_expect("the text there still",
                !vesa_video.card.large.shown && vesa_fake.memory[0x449] == 0x03);
}

static void test_vesa_window(void)
{
    vesa_start();
    (void) vesa_int("no window in text", 0x4F05, 0, 0, 0, REFUSED);
    (void) vesa_int("640x480 set", 0x4F02, 0x0101, 0, 0, DONE);
    (void) vesa_int("the window moved", 0x4F05, 0, 0, 5, DONE);
    host_expect_u32("by steps of 16 KB", vesa_window, 0x14000);
    host_expect_u32("where it is", vesa_int("asked", 0x4F05, 0x0100, 0, 0, DONE).edx, 0xDDDD0005U);
    (void) vesa_int("to the last step", 0x4F05, 0, 0, 63, DONE);
    host_expect_u32("the last 16 KB", vesa_window, 0xFC000);
    (void) vesa_int("not past the memory", 0x4F05, 0, 0, 64, REFUSED);
    (void) vesa_int("no second window", 0x4F05, 0x0001, 0, 2, REFUSED);
    (void) vesa_int("nor where it is", 0x4F05, 0x0101, 0, 2, REFUSED);
    (void) vesa_int("no third call", 0x4F05, 0x0200, 0, 2, REFUSED);
    host_expect_u32("still there", vesa_window, 0xFC000);
    vesa_window_there = false;
    (void) vesa_int("not where the host has none", 0x4F05, 0, 0, 1, REFUSED);
    host_expect_u32("the last place told", vesa_int("asked", 0x4F05, 0x0100, 0, 0, DONE).edx,
                    0xDDDD003FU);
    vesa_window_there = true;
    (void) vesa_int("a mode set", 0x4F02, 0x0101, 0, 0, DONE);
    host_expect("puts it at the beginning",
                vesa_window == 0 &&
                    vesa_int("asked", 0x4F05, 0x0100, 0, 0, DONE).edx == 0xDDDD0000U);
}

static void expect_pitch(const char *what, uint16_t bx, uint32_t cx, uint32_t pitch, uint32_t rows)
{
    GuestRegs regs = vesa_int(what, 0x4F06, bx, cx, 0, DONE);

    host_expect(what, regs.ebx == (0xBBBB0000U | pitch) && regs.ecx == (0xCCCC0000U | pitch) &&
                          regs.edx == (0xDDDD0000U | rows));
}

static void test_vesa_pitch(void)
{
    vesa_start();
    (void) vesa_int("no rows in text", 0x4F06, 0x0001, 0, 0, REFUSED);
    (void) vesa_int("640x480 set", 0x4F02, 0x0101, 0, 0, DONE);
    expect_pitch("a row's length", 0x0001, 0, 640, 1638);
    host_expect_u32("nothing moved by asking", vesa_moves, 0);
    expect_pitch("1024 pixels", 0x0000, 1024, 1024, 1024);
    expect_picture("the picture by them", 640, 480, 0, 1024);
    host_expect_u32("told at once", vesa_moves, 1);
    expect_pitch("in bytes, by eights", 0x0002, 1025, 1032, 1016);
    expect_pitch("the most", 0x0003, 0, 2184, 480);
    expect_picture("only told", 640, 480, 0, 1032);
    expect_pitch("which can be set", 0x0000, 2184, 2184, 480);
    (void) vesa_int("no more than that", 0x4F06, 0, 2185, 0, REFUSED);
    (void) vesa_int("no less than is seen", 0x4F06, 0, 632, 0, REFUSED);
    expect_picture("as it was", 640, 480, 0, 2184);
    (void) vesa_int("no other call", 0x4F06, 0x0004, 640, 0, REFUSED);
    (void) vesa_int("a mode set", 0x4F02, 0x0101, 0, 0, DONE);
    expect_pitch("has its own", 0x0001, 0, 640, 1638);
}

static void test_vesa_start(void)
{
    GuestRegs regs;

    vesa_start();
    regs = vesa_int("taken in text, as Windows 95 did", 0x4F07, 0, 0, 16, DONE);
    host_expect("its registers kept",
                regs.ebx == 0xBBBB0000U && regs.ecx == 0xCCCC0000U && regs.edx == 0xDDDD0010U);
    host_expect("nothing moved, nobody waited", vesa_moves == 0 && vesa_waits == 0);
    regs = vesa_int("asked in text", 0x4F07, 0x0001, 7, 8, DONE);
    host_expect("the beginning",
                regs.ebx == 0xBBBB0001U && regs.ecx == 0xCCCC0000U && regs.edx == 0xDDDD0000U);

    (void) vesa_int("640x480 set", 0x4F02, 0x0101, 0, 0, DONE);
    (void) vesa_int("the second picture", 0x4F07, 0, 0, 480, DONE);
    expect_picture("from there on", 640, 480, 480U * 640U, 640);
    host_expect("told at once, nobody waited", vesa_moves == 1 && vesa_waits == 0);
    (void) vesa_int("a column too", 0x4F07, 0, 5, 1, DONE);
    expect_picture("from there on", 640, 480, 645, 640);
    regs = vesa_int("asked", 0x4F07, 0x0001, 0, 0, DONE);
    host_expect("the column and the row",
                regs.ebx == 0xBBBB0001U && regs.ecx == 0xCCCC0005U && regs.edx == 0xDDDD0001U);
    (void) vesa_int("the memory's last pixel", 0x4F07, 0, 255, 1638, DONE);
    (void) vesa_int("not past it", 0x4F07, 0, 256, 1638, REFUSED);
    (void) vesa_int("no other call", 0x4F07, 0x0002, 0, 0, REFUSED);
    expect_picture("the last pixel still", 640, 480, VGA_CARD_MEMORY - 1U, 640);
    host_expect_u32("moved three times", vesa_moves, 3);

    /* The card's beam started with the timer at 0: 5000 counts on, the rest of a frame is left. */
    vesa_timer += 5000U;
    (void) vesa_int("the first picture at a retrace", 0x4F07, 0x0080, 0, 0, DONE);
    host_expect_u32("a wait to it", vesa_waited, FRAME_COUNTS - 5000U);
    host_expect("then the move", vesa_moves_before == 3 && vesa_moves == 4);
    expect_picture("from the beginning", 640, 480, 0, 640);
    (void) vesa_int("another at the next", 0x4F07, 0x0080, 0, 480, DONE);
    host_expect("a whole frame later",
                vesa_waits == 2 && vesa_waited >= FRAME_COUNTS - 1U && vesa_waited <= FRAME_COUNTS);
    (void) vesa_int("one past the memory", 0x4F07, 0x0080, 0, 1639, REFUSED);
    host_expect_u32("waits for nothing", vesa_waits, 2);
    (void) vesa_int("a mode set", 0x4F02, 0x0101, 0, 0, DONE);
    expect_picture("shows the beginning", 640, 480, 0, 640);
}

static void test_vesa_colours(void)
{
    static const uint8_t two[] = {1, 2, 3, 0x99, 63, 64, 0xFF, 0x99};
    VgaColour *colours = vesa_video.card.colours;

    vesa_start();
    host_expect_u32("six bits a colour", vesa_int("asked", 0x4F08, 0x0001, 0, 0, DONE).ebx,
                    0xBBBB0601U);
    host_expect_u32("and no more to have", vesa_int("eight", 0x4F08, 0x0800, 0, 0, DONE).ebx,
                    0xBBBB0600U);
    (void) vesa_int("no other call", 0x4F08, 0x0002, 0, 0, REFUSED);

    vesa_block();
    memcpy(&vesa_fake.memory[BLOCK], two, sizeof(two));
    (void) vesa_int("two colours set", 0x4F09, 0, 2, 254, DONE);
    host_expect("blue, green and red",
                colours[254].blue == 1 && colours[254].green == 2 && colours[254].red == 3);
    host_expect("cut to six bits",
                colours[255].blue == 63 && colours[255].green == 0 && colours[255].red == 63);
    host_expect_u32("nobody waited", vesa_waits, 0);
    vesa_block();
    (void) vesa_int("three read", 0x4F09, 0x0001, 3, 253, DONE);
    host_expect("the last two among them",
                vesa_long(4) == 0x00030201U && vesa_long(8) == 0x003F003FU);
    host_expect_u32("twelve bytes", vesa_written(), 12);
    (void) vesa_int("none past the last", 0x4F09, 0, 3, 254, REFUSED);
    (void) vesa_int("no second palette", 0x4F09, 0x0002, 1, 0, REFUSED);
    host_expect_u32("the last as it was", colours[255].red, 63);
    memcpy(&vesa_fake.memory[BLOCK], two, sizeof(two));
    (void) vesa_int("one at a retrace", 0x4F09, 0x0080, 1, 9, DONE);
    host_expect("set after a wait", vesa_waits == 1 && colours[9].blue == 1);
}

static void test_vesa_rest(void)
{
    GuestRegs regs;

    vesa_start();
    (void) vesa_int("no state to save", 0x4F04, 0, 0, 0, REFUSED);
    (void) vesa_int("no code for protected mode", 0x4F0A, 0, 0, 0, REFUSED);
    (void) vesa_int("a call there is not", 0x4F0B, 0, 0, 0, 0x0100);

    (void) vesa_int("640x480 set", 0x4F02, 0x0101, 0, 0, DONE);
    (void) vesa_int("a pixel past the first 64 KB", 0x0C5A, 0, 639, 479, 0x0C5A);
    host_expect_u32("wherever the window is", vesa_ram[479U * 640U + 639U], 0x5A);
    regs = vesa_int("read back", 0x0D00, 0, 639, 479, 0x0D5A);
    host_expect_u32("nothing else changed", regs.ebx, 0xBBBB0000U);
    (void) vesa_int("a longer row", 0x4F06, 0, 1024, 0, DONE);
    (void) vesa_int("a pixel by it", 0x0C5B, 0, 1, 2, 0x0C5B);
    host_expect_u32("in the third row", vesa_ram[2049], 0x5B);

    host_expect("the memory at its address", vesa_memory(&vesa_video, 0xFC000000U) == vesa_ram);
    host_expect("and further on",
                vesa_memory(&vesa_video, 0xFC0FFFFFU) == vesa_ram + VGA_CARD_MEMORY - 1U);
    host_expect("not past it, nor before it", vesa_memory(&vesa_video, 0xFC100000U) == NULL &&
                                                  vesa_memory(&vesa_video, 0xFBFFFFFFU) == NULL);
    vesa_start();
    host_expect("there before any mode is set", vesa_memory(&vesa_video, 0xFC000000U) == vesa_ram);
    vesa_start();
    vesa_ram_there = false;
    host_expect("not when there is none", vesa_memory(&vesa_video, 0xFC000000U) == NULL);
}

void test_vmhost_vesa(void)
{
    test_vesa_bios();
    test_vesa_modes();
    test_vesa_set();
    test_vesa_window();
    test_vesa_pitch();
    test_vesa_start();
    test_vesa_colours();
    test_vesa_rest();
}
