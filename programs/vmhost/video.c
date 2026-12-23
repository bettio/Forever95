/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 10h's text services under DOSHOST, as D1VID read Windows 95's DOS box
 * (PROVISIONAL, one sample). Inside the box INT 10h was QEMU's VGA BIOS, so
 * some of what is kept here is that BIOS's: AL=30h after a mode set, the
 * CRTC's cursor lines for a mode, the way 01h scales a CGA cursor for a
 * 16-line character, the answers of 12h, 1130h and 1A00h. How many rows a
 * font of 8 or 14 lines makes, and the page such a screen has, are D2MODE's.
 *
 * Video memory is the screen: every service reads and writes it, and the
 * data area's fields and the CRTC's registers say where its pages and
 * cursors are. The teletype handles BEL, BS, LF and CR and prints anything
 * else, TAB included; a line fed past the last row scrolls the page, the new
 * row taking the attribute of the cell under the cursor. 09h and 0Ah write
 * their cells one after another, on into the next row.
 */
#include "video.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define DATA_SEGMENT 0x0040U
#define DATA_MODE 0x49U
#define DATA_COLUMNS 0x4AU
#define DATA_PAGE_SIZE 0x4CU
#define DATA_PAGE_START 0x4EU
#define DATA_CURSORS 0x50U
/* The cursor's end line, then its start line. */
#define DATA_SHAPE 0x60U
#define DATA_PAGE 0x62U
/* Rows less one, and a character's height. */
#define DATA_ROWS 0x84U
#define DATA_HEIGHT 0x85U
#define DATA_CONTROL 0x87U

#define PAGES 8U
#define VIDEO_SIZE 0x8000U
#define BLANK 0x0720U
#define SPACE 0x20U
/* 00h's AL bit 7, and 40:87's: video memory kept. */
#define KEEP 0x80U
/* 40:87's: 01h's lines are the card's own, not to be scaled. */
#define NOT_SCALED 0x01U
#define MODE_SET_ANSWER 0x30U
#define MODE_ROWS 25U
#define MODE_HEIGHT 16U
/* The shape 00h stores; the CRTC gets the mode's own cursor lines. */
#define MODE_SHAPE 0x0607U
/* A page of the screen starts at a whole one of these. */
#define PAGE_UNIT 0x0800U
/* 12h's answer to a service it has. */
#define ALTERNATE_ANSWER 0x12U
/* 01h scales a shape drawn for an 8-line cell to a taller one. */
#define CGA_HEIGHT 8U

#define FONT_14 14U
#define FONT_8 8U
#define FONT_16 16U
/* A lower cell would give more rows than a screen's text has room for. */
#define FONT_HEIGHT_LEAST 5U

/* In the CRTC's height register, a cell's last line and each line shown twice. */
#define HEIGHT_MASK 0x1FU
#define HEIGHT_TWICE 0x80U
#define OVERFLOW_LINES_8 0x02U
#define OVERFLOW_LINES_9 0x40U
#define PROTECTED 0x80U
#define PROTECTED_REGISTERS 0x08U

/* 1Bh's bytes: the data area's from its mode on as they lie there, and what the card is. */
#define STATE_SIZE 0x40U
#define STATE_DATA 0x04U
#define STATE_DATA_SIZE 0x1EU
#define STATE_ROWS 0x22U
#define STATE_HEIGHT 0x23U
#define STATE_DISPLAY 0x25U
#define STATE_COLOURS 0x27U
#define STATE_PAGES 0x29U
#define STATE_LINES 0x2AU
#define STATE_MEMORY 0x31U
/* A VGA with a colour screen, its 400 lines, its 256 KB. */
#define DISPLAY_VGA_COLOUR 0x08U
#define COLOURS 0x10U
#define LINES_400 0x02U
#define MEMORY_256K 0x03U
/* Where the video ROM keeps what the card can do. */
#define VIDEO_ROM_SEGMENT 0xC000U
#define ROM_ABILITIES 0x0010U

#define BEL 0x07U
#define BS 0x08U
#define LF 0x0AU
#define CR 0x0DU

/* The CRTC's registers for the VGA's text modes of 40 and 80 columns: 400 lines, cells of 16. */
static const uint8_t mode_crtc[2][VIDEO_CRTC_REGISTERS] = {
    {0x2D, 0x27, 0x28, 0x90, 0x2B, 0xA0, 0xBF, 0x1F, 0x00, 0x4F, 0x0D, 0x0E, 0x00,
     0x00, 0x00, 0x00, 0x9C, 0x8E, 0x8F, 0x14, 0x1F, 0x96, 0xB9, 0xA3, 0xFF},
    {0x5F, 0x4F, 0x50, 0x82, 0x55, 0x81, 0xBF, 0x1F, 0x00, 0x4F, 0x0D, 0x0E, 0x00,
     0x00, 0x00, 0x00, 0x9C, 0x8E, 0x8F, 0x28, 0x1F, 0x96, 0xB9, 0xA3, 0xFF},
};

/*
 * What the card can do: the table that 1Bh's answer points to, by the fields
 * that descriptions of INT 10h give it (PROVISIONAL: D1VID read its address
 * alone). The modes are a bit each from 00h on; 07h and 0Fh, a monochrome
 * screen's, are not there.
 */
#define ABLE_SIZE 16U
#define ABLE_MODES 0x00U
#define ABLE_LINES 0x07U
#define ABLE_FONTS 0x08U
#define ABLE_FONTS_SHOWN 0x09U
#define ABLE_SERVICES 0x0AU
#define ABLE_LINES_200 0x01U
#define ABLE_LINES_350 0x02U
#define ABLE_LINES_400 0x04U
/* Every mode on the one screen; greys, fonts, 01h's lines scaled or not. */
#define SERVICES_LOW 0x17U
/* The palette, the DAC and its pages; then blinking or bright, and which screen there is. */
#define SERVICES_COLOURS 0xE0U
#define SERVICES_HIGH 0x0CU

static const uint8_t abilities[ABLE_SIZE] = {
    [ABLE_MODES] = 0x7F,
    [ABLE_MODES + 1U] = 0x60,
    [ABLE_MODES + 2U] = 0x0F,
    [ABLE_LINES] = ABLE_LINES_200 | ABLE_LINES_350 | ABLE_LINES_400,
    [ABLE_FONTS] = 8,
    [ABLE_FONTS_SHOWN] = 2,
    [ABLE_SERVICES] = SERVICES_LOW | SERVICES_COLOURS,
    [ABLE_SERVICES + 1U] = SERVICES_HIGH,
};

static void load_crtc(Video *video, uint8_t mode)
{
    for (uint32_t index = 0; index < VIDEO_CRTC_REGISTERS; index++) {
        video->crtc[index] = mode_crtc[mode < 2U ? 0 : 1][index];
    }
}

static uint8_t data8(Vm *vm, uint16_t at)
{
    uint8_t value = 0;

    (void) cpu_low_read(vm, DATA_SEGMENT, at, &value, 1);

    return value;
}

static uint16_t data16(Vm *vm, uint16_t at)
{
    uint16_t value = 0;

    (void) cpu_low_read16(vm, DATA_SEGMENT, at, &value);

    return value;
}

static void set8(Vm *vm, uint16_t at, uint8_t value)
{
    (void) cpu_low_write(vm, DATA_SEGMENT, at, &value, 1);
}

static void set16(Vm *vm, uint16_t at, uint16_t value)
{
    (void) cpu_low_write16(vm, DATA_SEGMENT, at, value);
}

static uint16_t columns(Vm *vm)
{
    uint16_t count = data16(vm, DATA_COLUMNS);

    return count == 0 ? 80U : count;
}

static uint16_t rows(Vm *vm)
{
    return (uint16_t) (data8(vm, DATA_ROWS) + 1U);
}

static uint32_t cell_at(Vm *vm, uint8_t page, uint32_t row, uint32_t column)
{
    return (uint32_t) (page % PAGES) * data16(vm, DATA_PAGE_SIZE) +
           (row * columns(vm) + column) * 2U;
}

static uint16_t read_cell(Vm *vm, uint32_t at)
{
    uint16_t value = 0;

    (void) cpu_low_read16(vm, VIDEO_SEGMENT, at % VIDEO_SIZE, &value);

    return value;
}

static void write_cell(Vm *vm, uint32_t at, uint16_t value)
{
    (void) cpu_low_write16(vm, VIDEO_SEGMENT, at % VIDEO_SIZE, value);
}

static void cursor_of(Vm *vm, uint8_t page, uint8_t *row_out, uint8_t *column_out)
{
    uint16_t place = data16(vm, (uint16_t) (DATA_CURSORS + 2U * (page % PAGES)));

    *column_out = (uint8_t) (place & 0xFFU);
    *row_out = (uint8_t) (place >> 8);
}

/* The CRTC's start and cursor for the active page, in words. */
static void crtc_place(Video *video, Vm *vm)
{
    uint8_t row;
    uint8_t column;
    uint16_t start = (uint16_t) (data16(vm, DATA_PAGE_START) / 2U);

    cursor_of(vm, data8(vm, DATA_PAGE), &row, &column);

    uint16_t at = (uint16_t) (start + row * columns(vm) + column);

    video->crtc[VIDEO_CRTC_START_HIGH] = (uint8_t) (start >> 8);
    video->crtc[VIDEO_CRTC_START_LOW] = (uint8_t) (start & 0xFFU);
    video->crtc[VIDEO_CRTC_CURSOR_HIGH] = (uint8_t) (at >> 8);
    video->crtc[VIDEO_CRTC_CURSOR_LOW] = (uint8_t) (at & 0xFFU);
}

static void set_cursor(Video *video, Vm *vm, uint8_t page, uint8_t row, uint8_t column)
{
    set16(vm, (uint16_t) (DATA_CURSORS + 2U * (page % PAGES)), (uint16_t) ((row << 8) | column));
    if (page % PAGES == data8(vm, DATA_PAGE)) {
        crtc_place(video, vm);
    }
}

/*
 * A cursor's first and last line, given for a cell of CGA_HEIGHT lines, turned
 * into lines of a higher cell: each of the eight stands for a band of it. One or
 * two lines stay that thin, so that an underline does not swell into a block.
 * The rule is PROVISIONAL but for lines 6 to 7 in a cell of 16, which D1VID
 * measured.
 */
static void stretch_cursor(uint32_t height, uint8_t *first, uint8_t *last)
{
    uint32_t old_first = *first;
    uint32_t old_last = *last;
    uint32_t new_last = (old_last + 1U) * height / CGA_HEIGHT - 1U;
    uint32_t new_first = old_first * height / CGA_HEIGHT;

    if (old_first <= old_last && old_last - old_first <= 1U) {
        new_first = new_last - (old_last - old_first);
    }
    *first = (uint8_t) new_first;
    *last = (uint8_t) new_last;
}

/*
 * 01h: the shape stored as given, and its lines stretched to the cell's, unless
 * the program has asked to work in the card's own.
 */
static void set_shape(Video *video, Vm *vm, uint8_t start, uint8_t end)
{
    uint16_t height = data16(vm, DATA_HEIGHT);

    set16(vm, DATA_SHAPE, (uint16_t) ((start << 8) | end));
    if ((data8(vm, DATA_CONTROL) & NOT_SCALED) == 0 && start < CGA_HEIGHT && end < CGA_HEIGHT &&
        height > CGA_HEIGHT) {
        stretch_cursor(height, &start, &end);
    }
    video->crtc[VIDEO_CRTC_CURSOR_START] = start;
    video->crtc[VIDEO_CRTC_CURSOR_END] = end;
}

/* 06h and 07h: the window's rows moved by @p lines, those it leaves filled with @p attribute. */
static void scroll(Vm *vm, uint8_t page, uint8_t top, uint8_t left, uint8_t bottom, uint8_t right,
                   uint8_t lines, uint8_t attribute, bool up)
{
    uint16_t last_column = (uint16_t) (columns(vm) - 1U);
    uint16_t last_row = (uint16_t) (rows(vm) - 1U);

    if (right > last_column) {
        right = (uint8_t) last_column;
    }
    if (bottom > last_row) {
        bottom = (uint8_t) last_row;
    }
    if (top > bottom || left > right) {
        return;
    }

    uint32_t height = (uint32_t) (bottom - top) + 1U;

    if (lines == 0 || lines > height) {
        lines = (uint8_t) height;
    }
    for (uint32_t i = 0; i < height; i++) {
        uint32_t row = up ? top + i : bottom - i;
        bool moved = i + lines < height;
        uint32_t from = up ? row + lines : row - (moved ? lines : 0U);

        for (uint32_t column = left; column <= right; column++) {
            uint16_t value = moved ? read_cell(vm, cell_at(vm, page, from, column))
                                   : (uint16_t) ((attribute << 8) | SPACE);

            write_cell(vm, cell_at(vm, page, row, column), value);
        }
    }
}

/*
 * The cursor at @p row and @p column, the next row past the last column, the
 * page scrolled up past the last row: the new row takes the attribute of the
 * cell under the cursor.
 */
static void place(Video *video, Vm *vm, uint8_t page, uint32_t row, uint32_t column)
{
    uint32_t last_row = rows(vm) - 1U;

    if (column >= columns(vm)) {
        column = 0;
        row++;
    }
    if (row > last_row) {
        uint8_t attribute = (uint8_t) (read_cell(vm, cell_at(vm, page, last_row, column)) >> 8);

        scroll(vm, page, 0, 0, (uint8_t) last_row, (uint8_t) (columns(vm) - 1U), 1, attribute, true);
        row = last_row;
    }
    set_cursor(video, vm, page, (uint8_t) row, (uint8_t) column);
}

bool video_teletype(Video *video, Vm *vm, uint8_t c, uint8_t page)
{
    uint8_t row;
    uint8_t column;

    cursor_of(vm, page, &row, &column);
    switch (c) {
    case BEL:
        return true;
    case BS:
        place(video, vm, page, row, column > 0 ? column - 1U : 0U);
        return true;
    case LF:
        place(video, vm, page, row + 1U, column);
        return true;
    case CR:
        place(video, vm, page, row, 0);
        return true;
    default: {
        uint32_t at = cell_at(vm, page, row, column);

        write_cell(vm, at, (uint16_t) ((read_cell(vm, at) & 0xFF00U) | c));
        place(video, vm, page, row, column + 1U);
        return true;
    }
    }
}

void video_shape(const Video *video, VideoShape *shape_out)
{
    const uint8_t *crtc = video->crtc;
    uint32_t lines = crtc[VIDEO_CRTC_LINES] + 1U;
    uint32_t height = (crtc[VIDEO_CRTC_HEIGHT] & HEIGHT_MASK) + 1U;

    if ((crtc[VIDEO_CRTC_OVERFLOW] & OVERFLOW_LINES_8) != 0) {
        lines += 0x100U;
    }
    if ((crtc[VIDEO_CRTC_OVERFLOW] & OVERFLOW_LINES_9) != 0) {
        lines += 0x200U;
    }
    if ((crtc[VIDEO_CRTC_HEIGHT] & HEIGHT_TWICE) != 0) {
        lines /= 2U;
    }
    shape_out->start =
        (uint16_t) ((crtc[VIDEO_CRTC_START_HIGH] << 8) | crtc[VIDEO_CRTC_START_LOW]);
    shape_out->pitch = (uint16_t) (crtc[VIDEO_CRTC_PITCH] * 2U);
    shape_out->columns = (uint16_t) (crtc[VIDEO_CRTC_COLUMNS] + 1U);
    shape_out->rows = (uint16_t) (lines < height ? 1U : lines / height);
    shape_out->height = (uint16_t) height;
}

/* 00h: a text mode; graphics modes are not built. */
static bool set_mode(Video *video, Vm *vm, uint8_t asked)
{
    uint8_t mode = (uint8_t) (asked & ~KEEP);

    if (mode > 3U) {
        return false;
    }
    set8(vm, DATA_MODE, mode);
    set16(vm, DATA_COLUMNS, mode < 2U ? 40U : 80U);
    set16(vm, DATA_PAGE_SIZE, mode < 2U ? 0x0800U : 0x1000U);
    set16(vm, DATA_PAGE_START, 0);
    for (uint16_t page = 0; page < PAGES; page++) {
        set16(vm, (uint16_t) (DATA_CURSORS + 2U * page), 0);
    }
    set8(vm, DATA_PAGE, 0);
    set16(vm, DATA_SHAPE, MODE_SHAPE);
    set8(vm, DATA_ROWS, MODE_ROWS - 1U);
    set16(vm, DATA_HEIGHT, MODE_HEIGHT);
    set8(vm, DATA_CONTROL, (uint8_t) ((data8(vm, DATA_CONTROL) & ~KEEP) | (asked & KEEP)));
    load_crtc(video, mode);
    crtc_place(video, vm);
    if ((asked & KEEP) == 0) {
        for (uint32_t at = 0; at < VIDEO_SIZE; at += 2U) {
            write_cell(vm, at, BLANK);
        }
    }

    return true;
}

/*
 * A font of @p height lines that counts the rows anew: as many as the
 * screen's lines hold, 50 of 8 lines and 28 of 14 (D2MODE). The cursor stays
 * where it is and takes the last two lines of the cell, as INT 10h's 11h is
 * described (PROVISIONAL).
 */
static void set_height(Video *video, Vm *vm, uint8_t height)
{
    VideoShape shape;

    if (height < FONT_HEIGHT_LEAST || height > HEIGHT_MASK + 1U) {
        return;
    }
    video->crtc[VIDEO_CRTC_HEIGHT] =
        (uint8_t) ((video->crtc[VIDEO_CRTC_HEIGHT] & ~HEIGHT_MASK) | (height - 1U));
    video_shape(video, &shape);

    uint32_t bytes = (uint32_t) shape.rows * columns(vm) * 2U;

    set8(vm, DATA_ROWS, (uint8_t) (shape.rows - 1U));
    set16(vm, DATA_HEIGHT, height);
    set16(vm, DATA_PAGE_SIZE, (uint16_t) ((bytes + PAGE_UNIT - 1U) & ~(PAGE_UNIT - 1U)));
    set_shape(video, vm, (uint8_t) (height - 2U), (uint8_t) (height - 1U));
}

/*
 * 11h but for its table's address: 00h to 04h load a font alone, whose
 * shapes a console does not show; 10h to 14h count the rows anew as well.
 */
static bool load_font(Video *video, Vm *vm, uint8_t function, uint8_t height)
{
    switch (function) {
    case 0x00:
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
        return true;
    case 0x10:
        set_height(video, vm, height);
        return true;
    case 0x11:
        set_height(video, vm, FONT_14);
        return true;
    case 0x12:
        set_height(video, vm, FONT_8);
        return true;
    case 0x14:
        set_height(video, vm, FONT_16);
        return true;
    default:
        return false;
    }
}

/* 09h and 0Ah: @p count cells from the cursor on, one after another; the cursor stays. */
static void write_cells(Vm *vm, uint8_t page, uint8_t c, uint8_t attribute, uint16_t count,
                        bool keep_attribute)
{
    uint8_t row;
    uint8_t column;

    cursor_of(vm, page, &row, &column);

    uint32_t at = cell_at(vm, page, row, column);

    for (uint16_t i = 0; i < count; i++, at += 2U) {
        uint16_t old = read_cell(vm, at);

        write_cell(vm, at, (uint16_t) ((keep_attribute ? (old & 0xFF00U) : (attribute << 8)) | c));
    }
}

/* 13h: a string at DH:DL, AL bit 1 its cells' attributes in it, bit 0 the cursor left after it. */
static void write_string(Video *video, Vm *vm, GuestRegs *regs)
{
    uint8_t mode = (uint8_t) (regs->eax & 0xFFU);
    uint8_t page = (uint8_t) ((regs->ebx >> 8) & 0xFFU);
    uint8_t attribute = (uint8_t) (regs->ebx & 0xFFU);
    uint16_t count = (uint16_t) (regs->ecx & 0xFFFFU);
    uint8_t saved_row;
    uint8_t saved_column;
    uint32_t at = cpu_offset(vm, regs->ebp);

    cursor_of(vm, page, &saved_row, &saved_column);
    set_cursor(video, vm, page, (uint8_t) ((regs->edx >> 8) & 0xFFU), (uint8_t) (regs->edx & 0xFFU));
    for (uint16_t i = 0; i < count; i++) {
        uint8_t c = 0;

        (void) cpu_read(vm, regs->es, cpu_offset(vm, at++), &c, 1);
        if ((mode & 2U) != 0) {
            (void) cpu_read(vm, regs->es, cpu_offset(vm, at++), &attribute, 1);
        }
        if (c == BEL || c == BS || c == LF || c == CR) {
            (void) video_teletype(video, vm, c, page);
            continue;
        }

        uint8_t row;
        uint8_t column;

        cursor_of(vm, page, &row, &column);
        write_cell(vm, cell_at(vm, page, row, column), (uint16_t) ((attribute << 8) | c));
        place(video, vm, page, row, column + 1U);
    }
    if ((mode & 1U) == 0) {
        set_cursor(video, vm, page, saved_row, saved_column);
    }
}

bool video_start(Video *video, Vm *vm)
{
    uint16_t shape = data16(vm, DATA_SHAPE);

    load_crtc(video, data8(vm, DATA_MODE));
    video->crtc_index = 0;
    video->blink = false;
    video->attribute_data = false;
    video->attribute_index = 0;
    video->retrace = false;
    video->crtc[VIDEO_CRTC_CURSOR_START] = (uint8_t) (shape >> 8);
    video->crtc[VIDEO_CRTC_CURSOR_END] = (uint8_t) (shape & 0xFFU);
    crtc_place(video, vm);

    return cpu_write(vm, VIDEO_ROM_SEGMENT, ROM_ABILITIES, abilities, sizeof(abilities));
}

static void set_byte(uint32_t *reg, unsigned shift, uint8_t value)
{
    *reg = (*reg & ~(0xFFU << shift)) | ((uint32_t) value << shift);
}

/* 1Bh: what the card can do and what it shows, 64 bytes at ES:DI (D1VID's 1b_state). */
static void give_state(Vm *vm, GuestRegs *regs)
{
    uint8_t state[STATE_SIZE];
    uint16_t height = data16(vm, DATA_HEIGHT);
    uint16_t page = data16(vm, DATA_PAGE_SIZE);

    for (uint32_t at = 0; at < STATE_SIZE; at++) {
        state[at] = 0;
    }
    state[0] = ROM_ABILITIES & 0xFFU;
    state[2] = VIDEO_ROM_SEGMENT & 0xFFU;
    state[3] = VIDEO_ROM_SEGMENT >> 8;
    (void) cpu_low_read(vm, DATA_SEGMENT, DATA_MODE, &state[STATE_DATA], STATE_DATA_SIZE);
    state[STATE_ROWS] = data8(vm, DATA_ROWS);
    state[STATE_HEIGHT] = (uint8_t) (height & 0xFFU);
    state[STATE_HEIGHT + 1U] = (uint8_t) (height >> 8);
    state[STATE_DISPLAY] = DISPLAY_VGA_COLOUR;
    state[STATE_COLOURS] = COLOURS;
    state[STATE_PAGES] = (uint8_t) (page > VIDEO_SIZE / PAGES ? VIDEO_SIZE / page : PAGES);
    state[STATE_LINES] = LINES_400;
    state[STATE_MEMORY] = MEMORY_256K;
    (void) cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), state, sizeof(state));
}

bool video_call(Video *video, Vm *vm, GuestRegs *regs)
{
    uint8_t ah = (uint8_t) ((regs->eax >> 8) & 0xFFU);
    uint8_t al = (uint8_t) (regs->eax & 0xFFU);
    uint8_t bh = (uint8_t) ((regs->ebx >> 8) & 0xFFU);
    uint8_t bl = (uint8_t) (regs->ebx & 0xFFU);
    uint8_t row;
    uint8_t column;

    switch (ah) {
    case 0x00:
        if (!set_mode(video, vm, al)) {
            return false;
        }
        set_byte(&regs->eax, 0, MODE_SET_ANSWER);
        return true;
    case 0x01:
        set_shape(video, vm, (uint8_t) ((regs->ecx >> 8) & 0xFFU), (uint8_t) (regs->ecx & 0xFFU));
        return true;
    case 0x02:
        set_cursor(video, vm, bh, (uint8_t) ((regs->edx >> 8) & 0xFFU), (uint8_t) (regs->edx & 0xFFU));
        return true;
    case 0x03:
        cursor_of(vm, bh, &row, &column);
        regs->ecx = (regs->ecx & 0xFFFF0000U) | data16(vm, DATA_SHAPE);
        regs->edx = (regs->edx & 0xFFFF0000U) | (uint32_t) ((row << 8) | column);
        return true;
    case 0x05:
        set8(vm, DATA_PAGE, (uint8_t) (al % PAGES));
        set16(vm, DATA_PAGE_START, (uint16_t) ((al % PAGES) * data16(vm, DATA_PAGE_SIZE)));
        crtc_place(video, vm);
        return true;
    case 0x06:
    case 0x07:
        scroll(vm, data8(vm, DATA_PAGE), (uint8_t) ((regs->ecx >> 8) & 0xFFU),
               (uint8_t) (regs->ecx & 0xFFU), (uint8_t) ((regs->edx >> 8) & 0xFFU),
               (uint8_t) (regs->edx & 0xFFU), al, bh, ah == 0x06);
        return true;
    case 0x08: {
        cursor_of(vm, bh, &row, &column);

        uint16_t cell = read_cell(vm, cell_at(vm, bh, row, column));

        regs->eax = (regs->eax & 0xFFFF0000U) | cell;
        return true;
    }
    case 0x09:
    case 0x0A:
        write_cells(vm, bh, al, bl, (uint16_t) (regs->ecx & 0xFFFFU), ah == 0x0A);
        return true;
    /* The border's or palette's colour, which CLS sets: a window has no border (PROVISIONAL). */
    case 0x0B:
        return true;
    case 0x0E:
        return video_teletype(video, vm, al, bh);
    case 0x0F:
        set_byte(&regs->eax, 8, (uint8_t) columns(vm));
        set_byte(&regs->eax, 0, data8(vm, DATA_MODE));
        set_byte(&regs->ebx, 8, data8(vm, DATA_PAGE));
        return true;
    case 0x10:
        if (al != 0x03) {
            return false;
        }
        video->blink = bl != 0;
        return true;
    case 0x11:
        if (al != 0x30) {
            return load_font(video, vm, al, bh);
        }
        regs->ecx = (regs->ecx & 0xFFFF0000U) | data16(vm, DATA_HEIGHT);
        set_byte(&regs->edx, 0, data8(vm, DATA_ROWS));
        regs->es = 0xC000U;
        regs->ebp &= 0xFFFF0000U;
        return true;
    case 0x12:
        /*
         * The lines the next mode set gives. It gives 400 whatever is asked: D2MODE asked 350
         * and had 50 rows of 8 lines, not 43.
         */
        if (bl == 0x30) {
            set_byte(&regs->eax, 0, ALTERNATE_ANSWER);
            return true;
        }
        /* AL 1: 01h's lines are not to be scaled any more; AL 0: they are again. */
        if (bl == 0x34 && al <= 1) {
            set8(vm, DATA_CONTROL, (uint8_t) ((data8(vm, DATA_CONTROL) & ~NOT_SCALED) | al));
            set_byte(&regs->eax, 0, ALTERNATE_ANSWER);
            return true;
        }
        if (bl != 0x10) {
            return false;
        }
        regs->ebx = (regs->ebx & 0xFFFF0000U) | 0x0003U;
        regs->ecx = (regs->ecx & 0xFFFF0000U) | 0x0009U;
        return true;
    case 0x13:
        write_string(video, vm, regs);
        return true;
    case 0x1A:
        if (al != 0x00) {
            return false;
        }
        set_byte(&regs->eax, 0, 0x1A);
        regs->ebx = (regs->ebx & 0xFFFF0000U) | 0x0008U;
        return true;
    case 0x1B:
        if ((regs->ebx & 0xFFFFU) != 0) {
            return false;
        }
        give_state(vm, regs);
        set_byte(&regs->eax, 0, 0x1B);
        return true;
    /*
     * VESA's calls, and those by which a program looks for a Hercules card: a
     * BIOS that has neither leaves the registers as they came. Windows 95's
     * box answers the first, with the card's own modes, which come with
     * graphics.
     */
    case 0x4F:
    case 0xEF:
        return true;
    /*
     * TopView's: where a program's screen is kept while another is shown, and
     * that some of it changed. The address stays as it came, video memory's
     * own, which is always there to write.
     */
    case 0xFE:
    case 0xFF:
        return true;
    default:
        return false;
    }
}

#define PORT_ATTRIBUTE 0x3C0U
#define PORT_ATTRIBUTE_READ 0x3C1U
#define PORT_MISC_WRITE 0x3C2U
#define PORT_MISC_READ 0x3CCU
#define PORT_CRTC_INDEX 0x3D4U
#define PORT_CRTC_DATA 0x3D5U
#define PORT_STATUS 0x3DAU
/* The attribute controller's mode control register, and its blink bit. */
#define ATTRIBUTE_MODE 0x10U
#define ATTRIBUTE_INDEX_MASK 0x1FU
#define MODE_BLINK 0x08U
/* Display enable and vertical retrace, together (D1VID: 3DAh's bit 3 changed on nearly every read). */
#define STATUS_BITS 0x09U
/* A colour board's misc output: the CRTC at 3Dxh, its RAM on, 28 MHz. */
#define MISC_OUTPUT 0x67U

bool video_port_in(Video *video, uint16_t port, uint8_t *value_out)
{
    switch (port) {
    case PORT_CRTC_INDEX:
        *value_out = video->crtc_index;
        return true;
    case PORT_CRTC_DATA:
        *value_out = video->crtc_index < VIDEO_CRTC_REGISTERS ? video->crtc[video->crtc_index] : 0;
        return true;
    case PORT_STATUS:
        *value_out = video->retrace ? STATUS_BITS : 0;
        video->retrace = !video->retrace;
        video->attribute_data = false;
        return true;
    case PORT_ATTRIBUTE:
        *value_out = video->attribute_index;
        return true;
    case PORT_ATTRIBUTE_READ:
        *value_out = video->attribute_index == ATTRIBUTE_MODE && video->blink ? MODE_BLINK : 0;
        return true;
    case PORT_MISC_READ:
        *value_out = MISC_OUTPUT;
        return true;
    default:
        return false;
    }
}

bool video_port_out(Video *video, uint16_t port, uint8_t value)
{
    switch (port) {
    case PORT_CRTC_INDEX:
        video->crtc_index = value;
        return true;
    case PORT_CRTC_DATA:
        if (video->crtc_index < VIDEO_CRTC_REGISTERS &&
            (video->crtc_index >= PROTECTED_REGISTERS ||
             (video->crtc[VIDEO_CRTC_PROTECT] & PROTECTED) == 0)) {
            video->crtc[video->crtc_index] = value;
        }
        return true;
    case PORT_ATTRIBUTE:
        if (!video->attribute_data) {
            video->attribute_index = (uint8_t) (value & ATTRIBUTE_INDEX_MASK);
        } else if (video->attribute_index == ATTRIBUTE_MODE) {
            video->blink = (value & MODE_BLINK) != 0;
        }
        video->attribute_data = !video->attribute_data;
        return true;
    case PORT_MISC_WRITE:
        return true;
    default:
        return false;
    }
}

