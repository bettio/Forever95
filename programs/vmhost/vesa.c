/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VESA's calls as D3VID read them in Windows 95's DOS box (ADR-361). A000h
 * shows 64 KB of the card's memory, which 05h moves over it in steps of 16;
 * a program of 32 bits has all of it at one address, by DPMI's 0800h.
 *
 * Windows 95 passed the calls on to the card's own BIOS, so there the modes
 * were the card's: here they are four sizes of 256 colours that a megabyte
 * holds, 640x400 among them, which that card had not. What a program can
 * find out about a mode is otherwise what that BIOS said.
 *
 * PROVISIONAL, not asked there: 04h and 0Ah are refused; 06h, 08h and 09h go
 * by VESA's document, and so does what 07h and 09h do when they are told to
 * wait for a retrace. The guest's interrupts wait with them.
 */
#include "vesa.h"

#include <stddef.h>

#include "video_modes.h"
#include "video_window.h"

/* AX's answers: done; refused; and, with no 4Fh in AL, a call this BIOS does not have. */
#define DONE 0x004FU
#define REFUSED 0x014FU
#define NOT_BUILT 0x0100U

/* 2.0, which has the memory as one block and the palette's call. */
#define VERSION 0x0200U

/*
 * BX beside a mode's number: 8000h, the memory not cleared, and 4000h, all of
 * it at one address, which it is with either, as A000h's window is there.
 */
#define KEPT 0x8000U
#define NUMBER 0x3FFFU
/* The numbers below are 00h's. */
#define FIRST_NUMBER 0x0100U

#define WINDOW_SEGMENT 0xA000U
#define WINDOW_SIZE 0x10000U
#define STEP 0x4000U
#define STEPS (VGA_CARD_MEMORY / STEP)

/* Where the card's memory is as one block (D3VID; QEMU's card had it there). */
#define PHYSICAL 0xFC000000U

/* A row's bytes come in eights. */
#define PITCH_UNIT 8U

/* A character's cell, which the data area counts a mode's rows and columns by. */
#define CELL_WIDTH 8U
/* What the data area says of a page's size in such a mode is made of whole ones of these. */
#define PAGE_UNIT 0x2000U

/* The palette's entries, four bytes: blue, green, red and one of nothing. */
#define ENTRY_SIZE 4U
#define COLOUR_BITS 0x3FU
#define DAC_BITS 6U

/* BL's flag on 07h and 09h: wait for the retrace. */
#define AT_RETRACE 0x80U

/*
 * The window's code in the video ROM, for a program that calls it with BX and
 * DX as for 05h: MOV AX, 4F05h; INT 10h; RETF.
 */
#define ROM_SEGMENT 0xC000U
#define ROM_WINDOW 0x0020U
static const uint8_t window_code[] = {0xB8, 0x05, 0x4F, 0xCD, 0x10, 0xCB};

typedef struct
{
    uint16_t number;
    uint16_t width;
    uint16_t height;
} VesaMode;

static const VesaMode modes[] = {
    {0x0100, 640, 400}, {0x0101, 640, 480}, {0x0103, 800, 600}, {0x0105, 1024, 768}};

#define MODES (sizeof(modes) / sizeof(modes[0]))

/* The block 00h fills: VESA 1's 256 bytes, and as many again for a caller that says VBE2. */
#define BIOS_BLOCK 256U
#define BIOS_BLOCK_2 512U
#define BIOS_VERSION 4U
#define BIOS_NAME 6U
#define BIOS_MODES 14U
#define BIOS_MEMORY 18U
#define BIOS_VENDOR 22U
#define BIOS_PRODUCT 26U
#define BIOS_REVISION 30U
/* In the part VESA leaves to the BIOS: the list of modes, then the one text for every name. */
#define BIOS_LIST 34U
#define BIOS_TEXT 64U
#define BIOS_MEMORY_UNIT 0x10000U
#define LIST_END 0xFFFFU

/* The block 01h fills. */
#define MODE_BLOCK 256U
#define MODE_ATTRIBUTES 0U
#define MODE_WINDOW 2U
#define MODE_STEP 4U
#define MODE_WINDOW_SIZE 6U
#define MODE_WINDOW_SEGMENT 8U
#define MODE_WINDOW_CODE 12U
#define MODE_PITCH 16U
#define MODE_WIDTH 18U
#define MODE_HEIGHT 20U
#define MODE_CELL_WIDTH 22U
#define MODE_CELL_HEIGHT 23U
#define MODE_PLANES 24U
#define MODE_BITS 25U
#define MODE_BANKS 26U
#define MODE_MODEL 27U
#define MODE_PAGES 29U
#define MODE_ONE 30U
#define MODE_PHYSICAL 40U

/* There, described, in colour, of pixels, not a VGA's, and with its memory as one block (D3VID). */
#define ATTRIBUTES 0x00BBU
/* The one window: there, to read and to write. */
#define WINDOW_ATTRIBUTES 0x07U
/* A byte a pixel. */
#define MODEL_PACKED 0x04U
#define PIXEL_BITS 8U
#define KILOBYTE 0x400U

static const char bios_name[] = "Forever95 DOS";

static uint16_t word_of(uint32_t value)
{
    return (uint16_t) (value & 0xFFFFU);
}

static void set_word(uint32_t *reg, uint32_t value)
{
    *reg = (*reg & 0xFFFF0000U) | (value & 0xFFFFU);
}

static uint8_t low_byte(uint32_t value)
{
    return (uint8_t) (value & 0xFFU);
}

static uint8_t high_byte(uint32_t value)
{
    return (uint8_t) ((value >> 8) & 0xFFU);
}

static void put_word(uint8_t *block, uint32_t at, uint32_t value)
{
    block[at] = (uint8_t) (value & 0xFFU);
    block[at + 1U] = (uint8_t) ((value >> 8) & 0xFFU);
}

/* A real-mode address. */
static void put_far(uint8_t *block, uint32_t at, uint32_t segment, uint32_t offset)
{
    put_word(block, at, offset);
    put_word(block, at + 2U, segment);
}

static const VesaMode *mode_of(uint32_t asked)
{
    for (uint32_t row = 0; row < MODES; row++) {
        if (modes[row].number == (asked & NUMBER)) {
            return &modes[row];
        }
    }

    return NULL;
}

bool vesa_lay(Vm *vm)
{
    return cpu_low_write(vm, ROM_SEGMENT, ROM_WINDOW, window_code, sizeof(window_code));
}

/* 00h: what the BIOS has. The caller of VESA 1 has 256 bytes at ES:DI and no more. */
static bool describe_bios(Vm *vm, const GuestRegs *regs)
{
    static uint8_t block[BIOS_BLOCK_2];
    uint8_t asked[4] = {0};
    uint32_t at = cpu_offset(vm, regs->edi);
    uint32_t size = BIOS_BLOCK;

    (void) cpu_read(vm, regs->es, at, asked, sizeof(asked));
    if (asked[0] == 'V' && asked[1] == 'B' && asked[2] == 'E' && asked[3] == '2') {
        size = BIOS_BLOCK_2;
    }
    for (uint32_t i = 0; i < sizeof(block); i++) {
        block[i] = 0;
    }
    block[0] = 'V';
    block[1] = 'E';
    block[2] = 'S';
    block[3] = 'A';
    put_word(block, BIOS_VERSION, VERSION);
    put_far(block, BIOS_NAME, regs->es, at + BIOS_TEXT);
    put_far(block, BIOS_MODES, regs->es, at + BIOS_LIST);
    put_word(block, BIOS_MEMORY, VGA_CARD_MEMORY / BIOS_MEMORY_UNIT);
    if (size == BIOS_BLOCK_2) {
        put_far(block, BIOS_VENDOR, regs->es, at + BIOS_TEXT);
        put_far(block, BIOS_PRODUCT, regs->es, at + BIOS_TEXT);
        put_far(block, BIOS_REVISION, regs->es, at + BIOS_TEXT);
    }
    for (uint32_t row = 0; row < MODES; row++) {
        put_word(block, BIOS_LIST + 2U * row, modes[row].number);
    }
    put_word(block, BIOS_LIST + 2U * MODES, LIST_END);
    for (uint32_t i = 0; i < sizeof(bios_name); i++) {
        block[BIOS_TEXT + i] = (uint8_t) bios_name[i];
    }

    return cpu_write(vm, regs->es, at, block, size);
}

static bool describe_mode(Vm *vm, const GuestRegs *regs)
{
    static uint8_t block[MODE_BLOCK];
    const VesaMode *mode = mode_of(regs->ecx);

    if (mode == NULL) {
        return false;
    }
    for (uint32_t i = 0; i < sizeof(block); i++) {
        block[i] = 0;
    }
    put_word(block, MODE_ATTRIBUTES, ATTRIBUTES);
    block[MODE_WINDOW] = WINDOW_ATTRIBUTES;
    put_word(block, MODE_STEP, STEP / KILOBYTE);
    put_word(block, MODE_WINDOW_SIZE, WINDOW_SIZE / KILOBYTE);
    put_word(block, MODE_WINDOW_SEGMENT, WINDOW_SEGMENT);
    put_far(block, MODE_WINDOW_CODE, ROM_SEGMENT, ROM_WINDOW);
    put_word(block, MODE_PITCH, mode->width);
    put_word(block, MODE_WIDTH, mode->width);
    put_word(block, MODE_HEIGHT, mode->height);
    block[MODE_CELL_WIDTH] = CELL_WIDTH;
    block[MODE_CELL_HEIGHT] = video_mode(VIDEO_MODE_VESA)->height;
    block[MODE_PLANES] = 1;
    block[MODE_BITS] = PIXEL_BITS;
    block[MODE_BANKS] = 1;
    block[MODE_MODEL] = MODEL_PACKED;
    /* How many pictures there is memory for, less one. */
    block[MODE_PAGES] =
        (uint8_t) (VGA_CARD_MEMORY / ((uint32_t) mode->width * mode->height) - 1U);
    block[MODE_ONE] = 1;
    put_word(block, MODE_PHYSICAL, PHYSICAL & 0xFFFFU);
    put_word(block, MODE_PHYSICAL + 2U, PHYSICAL >> 16);

    return cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), block, sizeof(block));
}

static bool set_mode(Video *video, Vm *vm, uint16_t asked)
{
    const VesaMode *mode = mode_of(asked);
    bool keep = (asked & KEPT) != 0;
    uint8_t *memory;
    VideoMode data;

    if ((asked & NUMBER) < FIRST_NUMBER) {
        uint8_t answer;

        return video_set_mode(video, vm, (uint8_t) (asked & NUMBER), keep, &answer);
    }
    memory = mode == NULL ? NULL : video_memory(video);
    if (memory == NULL) {
        return false;
    }
    data = *video_mode(VIDEO_MODE_VESA);
    data.columns = (uint8_t) (mode->width / CELL_WIDTH);
    data.rows = (uint8_t) (mode->height / data.height);
    data.page_size = word_of(((uint32_t) mode->width * mode->height / 8U + PAGE_UNIT - 1U) /
                             PAGE_UNIT * PAGE_UNIT);
    video_enter_mode(video, vm, &data, VIDEO_MODE_VESA, keep);
    video->card.large = (VgaLarge) {true, mode->width, mode->height, mode->width, 0};
    video->vesa_mode = asked;
    video->vesa_step = 0;
    if (!keep) {
        for (uint32_t at = 0; at < VGA_CARD_MEMORY; at += sizeof(uint32_t)) {
            *(volatile uint32_t *) &memory[at] = 0;
        }
    }

    return true;
}

/*
 * 05h: where in the card's memory A000h's 64 KB are; near its end some of them
 * are nowhere. There is no second window, BL 1.
 */
static bool window_call(Video *video, GuestRegs *regs)
{
    uint32_t step = word_of(regs->edx);

    if (!video->card.large.shown || low_byte(regs->ebx) != 0) {
        return false;
    }
    switch (high_byte(regs->ebx)) {
    case 0x00:
        if (step >= STEPS || !video_window_at(video, step * STEP)) {
            return false;
        }
        video->vesa_step = (uint16_t) step;
        return true;
    case 0x01:
        set_word(&regs->edx, video->vesa_step);
        return true;
    default:
        return false;
    }
}

/* 06h: a row's length in memory, in pixels, BL 0, or in bytes, BL 2, one and the same here. */
static bool pitch_call(Video *video, GuestRegs *regs)
{
    VgaLarge *large = &video->card.large;
    uint32_t pitch = (word_of(regs->ecx) + PITCH_UNIT - 1U) / PITCH_UNIT * PITCH_UNIT;
    uint32_t most;

    if (!large->shown) {
        return false;
    }
    /* No longer than the memory holds the picture's rows of. */
    most = VGA_CARD_MEMORY / large->height / PITCH_UNIT * PITCH_UNIT;
    switch (low_byte(regs->ebx)) {
    case 0x00:
    case 0x02:
        if (pitch < large->width || pitch > most) {
            return false;
        }
        large->pitch = pitch;
        video->host->moved(video->context);
        break;
    case 0x01:
        pitch = large->pitch;
        break;
    case 0x03:
        pitch = most;
        break;
    default:
        return false;
    }
    set_word(&regs->ebx, pitch);
    set_word(&regs->ecx, pitch);
    set_word(&regs->edx, VGA_CARD_MEMORY / pitch);

    return true;
}

/* BL of 07h and 09h: the change now, or once a retrace begins, which paces who shows many. */
static bool told_to_set(Video *video, uint8_t how)
{
    if ((how & ~AT_RETRACE) != 0) {
        return false;
    }
    if (how == AT_RETRACE) {
        video->host->wait(video->context, vga_to_retrace(&video->card));
    }

    return true;
}

/* 07h: the picture's first pixel, by column and row. In text Windows 95 took it and did nothing. */
static bool start_call(Video *video, GuestRegs *regs)
{
    VgaLarge *large = &video->card.large;
    uint32_t start = (uint32_t) word_of(regs->edx) * large->pitch + word_of(regs->ecx);

    if (low_byte(regs->ebx) == 0x01U) {
        set_word(&regs->ebx, 0x01U);
        set_word(&regs->ecx, large->shown ? large->start % large->pitch : 0);
        set_word(&regs->edx, large->shown ? large->start / large->pitch : 0);
        return true;
    }
    if ((large->shown && start >= VGA_CARD_MEMORY) || !told_to_set(video, low_byte(regs->ebx))) {
        return false;
    }
    if (large->shown) {
        large->start = start;
        video->host->moved(video->context);
    }

    return true;
}

/* 08h: the DAC's colours have six bits each, whatever is asked for. */
static bool depth_call(GuestRegs *regs)
{
    if (low_byte(regs->ebx) > 0x01U) {
        return false;
    }
    set_word(&regs->ebx, (DAC_BITS << 8) | low_byte(regs->ebx));

    return true;
}

/* 09h: CX of the DAC's colours from DX on, set from ES:DI or read into it. */
static bool colours_call(Video *video, Vm *vm, const GuestRegs *regs)
{
    uint32_t first = word_of(regs->edx);
    uint32_t count = word_of(regs->ecx);
    uint32_t at = cpu_offset(vm, regs->edi);
    bool set = low_byte(regs->ebx) != 0x01U;

    if (first + count > VGA_COLOURS || (set && !told_to_set(video, low_byte(regs->ebx)))) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        VgaColour *colour = &video->card.colours[first + i];
        uint8_t entry[ENTRY_SIZE] = {colour->blue, colour->green, colour->red, 0};
        uint32_t place = at + ENTRY_SIZE * i;

        if (set ? !cpu_read(vm, regs->es, place, entry, sizeof(entry))
                : !cpu_write(vm, regs->es, place, entry, sizeof(entry))) {
            return false;
        }
        *colour = (VgaColour) {entry[2] & COLOUR_BITS, entry[1] & COLOUR_BITS,
                               entry[0] & COLOUR_BITS};
    }

    return true;
}

void vesa_call(Video *video, Vm *vm, GuestRegs *regs)
{
    bool done = false;

    switch (low_byte(regs->eax)) {
    case 0x00:
        done = describe_bios(vm, regs);
        break;
    case 0x01:
        done = describe_mode(vm, regs);
        break;
    case 0x02:
        done = set_mode(video, vm, word_of(regs->ebx));
        break;
    case 0x03:
        set_word(&regs->ebx, video->card.large.shown ? video->vesa_mode : video_mode_now(vm));
        done = true;
        break;
    case 0x05:
        done = window_call(video, regs);
        break;
    case 0x06:
        done = pitch_call(video, regs);
        break;
    case 0x07:
        done = start_call(video, regs);
        break;
    case 0x08:
        done = depth_call(regs);
        break;
    case 0x09:
        done = colours_call(video, vm, regs);
        break;
    case 0x04:
    case 0x0A:
        break;
    default:
        set_word(&regs->eax, NOT_BUILT);
        return;
    }
    set_word(&regs->eax, done ? DONE : REFUSED);
}

uint8_t *vesa_memory(Video *video, uint32_t address)
{
    uint8_t *memory = NULL;

    if (address >= PHYSICAL && address - PHYSICAL < VGA_CARD_MEMORY) {
        memory = video_memory(video);
    }

    return memory == NULL ? NULL : memory + (address - PHYSICAL);
}
