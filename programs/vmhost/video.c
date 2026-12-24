/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 10h's services under DOSHOST, as D1VID read Windows 95's DOS box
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
 *
 * In a graphics mode the letters are drawn as pixels (video_glyphs.h), and a
 * cell's attribute is a colour.
 */
#include "video.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "vesa.h"
#include "vga_memory.h"
#include "video_colours.h"
#include "video_glyphs.h"
#include "video_window.h"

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
/* The modes of text on a colour screen, and the segment a graphics mode's pixels are at. */
#define LAST_TEXT_MODE 0x03U
#define PIXEL_SEGMENT 0xA000U
#define PIXEL_MEMORY 0x10000U
/* 13h's pixels, a byte each. */
#define MODE_256 0x13U
#define MODE_256_WIDTH 320U
/* 0Ch's colour, in 16 colours or fewer: its bits turn the pixel's. */
#define PIXEL_XOR 0x80U
/* The CGA's mode of two colours; a row's bytes, and where its odd rows begin. */
#define MODE_CGA_2 0x06U
#define CGA_ROW 80U
#define CGA_ODD_ROWS 0x2000U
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
/* A VGA with a colour screen, its 256 KB. */
#define DISPLAY_VGA_COLOUR 0x08U
#define MEMORY_256K 0x03U
/* Where the video ROM keeps what the card can do. */
#define VIDEO_ROM_SEGMENT 0xC000U
#define ROM_ABILITIES 0x0010U

#define BEL 0x07U
#define BS 0x08U
#define LF 0x0AU
#define CR 0x0DU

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

/* Where 0Ch and 0Dh have a pixel: a page, and its column and row there. */
typedef struct
{
    uint32_t page;
    uint32_t x;
    uint32_t y;
} VideoPixel;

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

/* Whether the BIOS's mode is one of text, whose cells are at B800h. */
static bool in_text(Vm *vm)
{
    return data8(vm, DATA_MODE) <= LAST_TEXT_MODE;
}

static uint16_t read_cell(Vm *vm, uint32_t at)
{
    uint16_t value = 0;

    if (in_text(vm)) {
        (void) cpu_low_read16(vm, VIDEO_SEGMENT, at % VIDEO_SIZE, &value);
    }

    return value;
}

static void write_cell(Vm *vm, uint32_t at, uint16_t value)
{
    if (in_text(vm)) {
        (void) cpu_low_write16(vm, VIDEO_SEGMENT, at % VIDEO_SIZE, value);
    }
}

/* Page @p page of a graphics mode, as its letters are drawn. */
static GlyphPage glyph_page(Video *video, Vm *vm, uint8_t page)
{
    GlyphPage shown = {.video = video,
                       .vm = vm,
                       .mode = data8(vm, DATA_MODE),
                       .start = (uint32_t) (page % PAGES) * data16(vm, DATA_PAGE_SIZE),
                       .columns = columns(vm),
                       .height = data16(vm, DATA_HEIGHT)};

    return shown;
}

/* One letter, or in a text mode one cell, @p attribute its colours. */
static void write_letter(Video *video, Vm *vm, uint8_t page, uint32_t row, uint32_t column,
                         uint8_t c, uint8_t attribute)
{
    if (in_text(vm)) {
        write_cell(vm, cell_at(vm, page, row, column), (uint16_t) ((attribute << 8) | c));
        return;
    }

    GlyphPage shown = glyph_page(video, vm, page);

    glyphs_draw(&shown, row, column, c, attribute);
}

static void cursor_of(Vm *vm, uint8_t page, uint8_t *row_out, uint8_t *column_out)
{
    uint16_t place = data16(vm, (uint16_t) (DATA_CURSORS + 2U * (page % PAGES)));

    *column_out = (uint8_t) (place & 0xFFU);
    *row_out = (uint8_t) (place >> 8);
}

/* The CRTC's cursor for the active page, in words. */
static void crtc_cursor(Video *video, Vm *vm)
{
    uint8_t row;
    uint8_t column;
    uint16_t start = (uint16_t) (data16(vm, DATA_PAGE_START) / 2U);

    cursor_of(vm, data8(vm, DATA_PAGE), &row, &column);

    uint16_t at = (uint16_t) (start + row * columns(vm) + column);

    video->card.crtc[VGA_CRTC_CURSOR_HIGH] = (uint8_t) (at >> 8);
    video->card.crtc[VGA_CRTC_CURSOR_LOW] = (uint8_t) (at & 0xFFU);
}

/* Its start and cursor for the active page. */
static void crtc_page(Video *video, Vm *vm)
{
    uint16_t start = data16(vm, DATA_PAGE_START);

    /* The card counts text's cells, two bytes each, and each byte where it has planes. */
    if (!vga_has_planes(&video->card)) {
        start /= 2U;
    }
    video->card.crtc[VGA_CRTC_START_HIGH] = (uint8_t) (start >> 8);
    video->card.crtc[VGA_CRTC_START_LOW] = (uint8_t) (start & 0xFFU);
    crtc_cursor(video, vm);
}

static void set_cursor(Video *video, Vm *vm, uint8_t page, uint8_t row, uint8_t column)
{
    set16(vm, (uint16_t) (DATA_CURSORS + 2U * (page % PAGES)), (uint16_t) ((row << 8) | column));
    if (page % PAGES == data8(vm, DATA_PAGE)) {
        crtc_cursor(video, vm);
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
    video->card.crtc[VGA_CRTC_CURSOR_START] = start;
    video->card.crtc[VGA_CRTC_CURSOR_END] = end;
}

/* 06h and 07h: the window's rows moved by @p lines, those it leaves filled with @p attribute. */
static void scroll(Video *video, Vm *vm, uint8_t page, uint8_t top, uint8_t left, uint8_t bottom,
                   uint8_t right, uint8_t lines, uint8_t attribute, bool up)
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
    if (!in_text(vm)) {
        GlyphPage shown = glyph_page(video, vm, page);
        GlyphArea area = {.top = top, .left = left, .bottom = bottom, .right = right};

        glyphs_scroll(&shown, &area, lines, attribute, up);
        return;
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
 * cell under the cursor, and in a graphics mode colour 0.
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

        scroll(video, vm, page, 0, 0, (uint8_t) last_row, (uint8_t) (columns(vm) - 1U), 1,
               attribute, true);
        row = last_row;
    }
    set_cursor(video, vm, page, (uint8_t) row, (uint8_t) column);
}

bool video_teletype(Video *video, Vm *vm, uint8_t c, uint8_t page, uint8_t colour)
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
    default:
        /* A cell keeps the colours it has. */
        if (in_text(vm)) {
            colour = (uint8_t) (read_cell(vm, cell_at(vm, page, row, column)) >> 8);
        }
        write_letter(video, vm, page, row, column, c, colour);
        place(video, vm, page, row, column + 1U);
        return true;
    }
}

void video_shape(const Video *video, VideoShape *shape_out)
{
    const uint8_t *crtc = video->card.crtc;
    uint32_t lines = vga_lines(&video->card);
    uint32_t height = (crtc[VGA_CRTC_HEIGHT] & HEIGHT_MASK) + 1U;

    if ((crtc[VGA_CRTC_HEIGHT] & HEIGHT_TWICE) != 0) {
        lines /= 2U;
    }
    shape_out->start =
        (uint16_t) ((crtc[VGA_CRTC_START_HIGH] << 8) | crtc[VGA_CRTC_START_LOW]);
    shape_out->pitch = (uint16_t) (crtc[VGA_CRTC_PITCH] * 2U);
    shape_out->columns = (uint16_t) (crtc[VGA_CRTC_COLUMNS] + 1U);
    shape_out->rows = (uint16_t) (lines < height ? 1U : lines / height);
    shape_out->height = (uint16_t) height;
}

/* Video memory as a mode set leaves it: blank cells, or pixels of 0. */
static void clear_screen(Video *video, Vm *vm)
{
    static const uint8_t zeroes[0x100U];

    if (in_text(vm)) {
        for (uint32_t at = 0; at < VIDEO_SIZE; at += 2U) {
            write_cell(vm, at, BLANK);
        }
        return;
    }
    if (vga_has_planes(&video->card) && video->memory != NULL) {
        for (uint32_t at = 0; at < VGA_PLANES * VGA_PLANE_SIZE; at += sizeof(uint32_t)) {
            *(volatile uint32_t *) &video->memory[at] = 0;
        }
        return;
    }

    bool cga = vga_has_cga(&video->card);
    uint32_t size = cga ? VIDEO_SIZE : PIXEL_MEMORY;

    for (uint32_t at = 0; at < size; at += sizeof(zeroes)) {
        (void) cpu_low_write(vm, cga ? VIDEO_SEGMENT : PIXEL_SEGMENT, (uint16_t) at, zeroes,
                             sizeof(zeroes));
    }
}

uint8_t *video_memory(Video *video)
{
    if (video->memory == NULL) {
        video->memory = video->host->memory(video->context, VGA_CARD_MEMORY);
    }

    return video->memory;
}

uint8_t video_mode_now(Vm *vm)
{
    return data8(vm, DATA_MODE);
}

void video_enter_mode(Video *video, Vm *vm, const VideoMode *mode, uint8_t number, bool keep)
{
    set8(vm, DATA_MODE, number);
    set16(vm, DATA_COLUMNS, mode->columns);
    set16(vm, DATA_PAGE_SIZE, mode->page_size);
    set16(vm, DATA_PAGE_START, 0);
    for (uint16_t page = 0; page < PAGES; page++) {
        set16(vm, (uint16_t) (DATA_CURSORS + 2U * page), 0);
    }
    set8(vm, DATA_PAGE, 0);
    set16(vm, DATA_SHAPE, mode->shape);
    set8(vm, DATA_ROWS, (uint8_t) (mode->rows - 1U));
    set16(vm, DATA_HEIGHT, mode->height);
    set8(vm, DATA_CONTROL, (uint8_t) ((data8(vm, DATA_CONTROL) & ~KEEP) | (keep ? KEEP : 0U)));
    video_mode_load(mode, &video->card);
    video->drawn = true;
    video_window_follow(video);
    crtc_page(video, vm);
    if (mode->graphics) {
        glyphs_point(vm, GLYPHS_VECTOR, GLYPHS_ROM_SEGMENT, glyphs_rom(mode->height));
    }
}

bool video_set_mode(Video *video, Vm *vm, uint8_t number, bool keep, uint8_t *answer_out)
{
    const VideoMode *mode = video_mode(number);

    if (mode == NULL) {
        return false;
    }
    video_enter_mode(video, vm, mode, number, keep);
    if (!keep) {
        clear_screen(video, vm);
    }
    *answer_out = mode->answer;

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
    video->card.crtc[VGA_CRTC_HEIGHT] =
        (uint8_t) ((video->card.crtc[VGA_CRTC_HEIGHT] & ~HEIGHT_MASK) | (height - 1U));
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

/*
 * 20h to 24h: the letters a graphics mode draws, INT 43h's or the second half
 * of a CGA's, at the program's own address or in the ROM, and how many rows of
 * them the screen has: DL, or one of three counts by BL. A client's selector
 * is no place for a vector (PROVISIONAL: not asked there).
 */
static bool point_font(Vm *vm, const GuestRegs *regs)
{
    static const uint8_t counts[] = {0, 14, 25, 43};
    uint8_t function = (uint8_t) (regs->eax & 0xFFU);
    uint8_t which = (uint8_t) (regs->ebx & 0xFFU);
    uint8_t count = which == 0 ? (uint8_t) (regs->edx & 0xFFU) : counts[which & 3U];
    uint16_t height = (uint16_t) (regs->ecx & 0xFFFFU);
    uint16_t offset = (uint16_t) (regs->ebp & 0xFFFFU);

    if (function <= 0x21 && vm->mode != CpuModeReal) {
        return false;
    }
    switch (function) {
    case 0x20:
        glyphs_point(vm, GLYPHS_VECTOR_CGA, regs->es, offset);
        return true;
    case 0x21:
        glyphs_point(vm, GLYPHS_VECTOR, regs->es, offset);
        break;
    case 0x22:
    case 0x23:
    case 0x24:
        height = function == 0x22 ? FONT_14 : function == 0x23 ? FONT_8 : FONT_16;
        glyphs_point(vm, GLYPHS_VECTOR, GLYPHS_ROM_SEGMENT, glyphs_rom(height));
        break;
    default:
        return false;
    }
    if (count != 0) {
        set8(vm, DATA_ROWS, (uint8_t) (count - 1U));
    }
    set16(vm, DATA_HEIGHT, height);

    return true;
}

/* 30h: where the letters BH asks for are; how high a letter is and the last row, whichever it is. */
static void give_font(Vm *vm, GuestRegs *regs)
{
    static const uint16_t tables[] = {0,
                                      0,
                                      GLYPHS_ROM_14,
                                      GLYPHS_ROM_8,
                                      GLYPHS_ROM_8_CGA,
                                      GLYPHS_ROM_NINE,
                                      GLYPHS_ROM_16,
                                      GLYPHS_ROM_NINE};
    uint8_t which = (uint8_t) ((regs->ebx >> 8) & 0xFFU);
    uint16_t segment = GLYPHS_ROM_SEGMENT;
    uint16_t offset = 0;

    if (which <= 1) {
        glyphs_pointed(vm, which == 0 ? GLYPHS_VECTOR_CGA : GLYPHS_VECTOR, &segment, &offset);
    } else if (which < sizeof(tables) / sizeof(tables[0])) {
        offset = tables[which];
    }
    regs->ecx = (regs->ecx & 0xFFFF0000U) | data16(vm, DATA_HEIGHT);
    regs->edx = (regs->edx & 0xFFFFFF00U) | data8(vm, DATA_ROWS);
    regs->es = segment;
    regs->ebp = (regs->ebp & 0xFFFF0000U) | offset;
}

/*
 * 09h and 0Ah: @p count cells from the cursor on, one after another; the
 * cursor stays. In a graphics mode both have a colour, and end with the row.
 */
static void write_cells(Video *video, Vm *vm, uint8_t page, uint8_t c, uint8_t attribute,
                        uint16_t count, bool keep_attribute)
{
    uint8_t row;
    uint8_t column;

    cursor_of(vm, page, &row, &column);
    if (!in_text(vm)) {
        for (uint32_t at = column; count != 0 && at < columns(vm); at++, count--) {
            write_letter(video, vm, page, row, at, c, attribute);
        }
        return;
    }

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
            (void) video_teletype(video, vm, c, page, attribute);
            continue;
        }

        uint8_t row;
        uint8_t column;

        cursor_of(vm, page, &row, &column);
        write_letter(video, vm, page, row, column, c, attribute);
        place(video, vm, page, row, column + 1U);
    }
    if ((mode & 1U) == 0) {
        set_cursor(video, vm, page, saved_row, saved_column);
    }
}

/*
 * A pixel of 16 colours, whatever the card is told to do with the processor's
 * own writes: its bits are one in each plane. Bit 7 of a colour written turns
 * the bits that it has on, not all of them.
 */
static uint8_t planes_pixel(Video *video, Vm *vm, const VideoPixel *place, uint8_t given,
                            bool write)
{
    uint32_t at = place->page * data16(vm, DATA_PAGE_SIZE) + place->y * columns(vm) + place->x / 8U;
    uint8_t bit = (uint8_t) (0x80U >> (place->x % 8U));
    uint8_t colour = 0;

    for (uint32_t plane = 0; plane < VGA_PLANES; plane++) {
        uint8_t *byte = &video->memory[plane * VGA_PLANE_SIZE + at % VGA_PLANE_SIZE];
        bool on = (given & (1U << plane)) != 0;

        if (write && (given & PIXEL_XOR) != 0) {
            *byte ^= on ? bit : 0U;
        } else if (write) {
            *byte = (uint8_t) ((*byte & ~bit) | (on ? bit : 0U));
        }
        colour |= (*byte & bit) != 0 ? (uint8_t) (1U << plane) : 0U;
    }
    video->drawn = video->drawn || write;

    return write ? given : colour;
}

/* The same of a CGA's pixel, of two bits or one, its row among the even ones or the odd ones. */
static uint8_t cga_pixel(Vm *vm, const VideoPixel *place, uint32_t bits, uint8_t given, bool write)
{
    uint32_t bit = place->x * bits;
    uint32_t shift = 8U - bits - bit % 8U;
    uint8_t mask = (uint8_t) ((1U << bits) - 1U);
    uint8_t byte = 0;
    uint32_t row = place->y / 2U * CGA_ROW + (place->y & 1U) * CGA_ODD_ROWS;
    uint16_t at = (uint16_t) ((row + bit / 8U) % VIDEO_SIZE);

    (void) cpu_low_read(vm, VIDEO_SEGMENT, at, &byte, 1);
    if (!write) {
        return (uint8_t) ((byte >> shift) & mask);
    }
    if ((given & PIXEL_XOR) == 0) {
        byte &= (uint8_t) ~(uint32_t) (mask << shift);
    }
    byte ^= (uint8_t) ((given & mask) << shift);
    (void) cpu_low_write(vm, VIDEO_SEGMENT, at, &byte, 1);

    return given;
}

/* The pixel's colour into @p colour, or @p colour there; false in a mode with none. */
static bool pixel(Video *video, Vm *vm, const VideoPixel *place, uint8_t *colour, bool write)
{
    const VgaLarge *large = &video->card.large;
    uint8_t mode = data8(vm, DATA_MODE);
    uint32_t pitch = large->shown ? large->pitch : MODE_256_WIDTH;
    uint32_t at = place->y * pitch + place->x;

    if (large->shown) {
        /* Whatever part of it A000h shows. */
        uint8_t *byte = &video->memory[at % VGA_CARD_MEMORY];

        if (write) {
            *byte = *colour;
        } else {
            *colour = *byte;
        }
        return true;
    }
    if (vga_has_planes(&video->card) && video->memory != NULL) {
        *colour = planes_pixel(video, vm, place, *colour, write);
        return true;
    }
    if (vga_has_cga(&video->card)) {
        *colour = cga_pixel(vm, place, mode == MODE_CGA_2 ? 1U : 2U, *colour, write);
        return true;
    }
    if (mode != MODE_256) {
        return mode <= LAST_TEXT_MODE;
    }
    if (write) {
        return cpu_low_write(vm, PIXEL_SEGMENT, (uint16_t) at, colour, 1);
    }

    return cpu_low_read(vm, PIXEL_SEGMENT, (uint16_t) at, colour, 1);
}

/*
 * 0Ch and 0Dh: a pixel at column CX of row DX. The place is not looked at: one
 * past the picture's edges is another's or none's, as on a VGA (PROVISIONAL).
 */
static bool pixel_call(Video *video, Vm *vm, GuestRegs *regs, bool write)
{
    VideoPixel place = {.page = (regs->ebx >> 8) & 0xFFU,
                        .x = regs->ecx & 0xFFFFU,
                        .y = regs->edx & 0xFFFFU};
    uint8_t colour = (uint8_t) (regs->eax & 0xFFU);

    if (!pixel(video, vm, &place, &colour, write)) {
        return false;
    }
    regs->eax = (regs->eax & ~0xFFU) | colour;

    return true;
}

uint8_t video_pixel(Video *video, Vm *vm, uint32_t x, uint32_t y)
{
    VideoPixel place = {.page = data8(vm, DATA_PAGE), .x = x, .y = y};
    uint8_t colour = 0;

    (void) pixel(video, vm, &place, &colour, false);

    return colour;
}

void video_pixel_set(Video *video, Vm *vm, uint32_t x, uint32_t y, uint8_t colour)
{
    VideoPixel place = {.page = data8(vm, DATA_PAGE), .x = x, .y = y};

    (void) pixel(video, vm, &place, &colour, true);
}

bool video_start(Video *video, Vm *vm, const VideoHost *host, void *context)
{
    uint16_t shape = data16(vm, DATA_SHAPE);

    video->host = host;
    video->context = context;
    video->vm = vm;
    video->window = VIDEO_WINDOW_OWN;
    video->memory = NULL;
    video->drawn = false;
    video->vesa_mode = 0;
    video->vesa_step = 0;
    vga_start(&video->card, host->counts, context);
    video_mode_load(video_mode(data8(vm, DATA_MODE)), &video->card);
    video->card.crtc[VGA_CRTC_CURSOR_START] = (uint8_t) (shape >> 8);
    video->card.crtc[VGA_CRTC_CURSOR_END] = (uint8_t) (shape & 0xFFU);
    crtc_page(video, vm);
    glyphs_point(vm, GLYPHS_VECTOR_CGA, GLYPHS_ROM_SEGMENT, GLYPHS_ROM_8_CGA);
    glyphs_point(vm, GLYPHS_VECTOR, GLYPHS_ROM_SEGMENT, GLYPHS_ROM_16);

    return cpu_write(vm, VIDEO_ROM_SEGMENT, ROM_ABILITIES, abilities, sizeof(abilities)) &&
           vesa_lay(vm);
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
    const VideoMode *mode = video_mode(data8(vm, DATA_MODE));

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
    if (mode != NULL) {
        state[STATE_COLOURS] = (uint8_t) (mode->colours & 0xFFU);
        state[STATE_COLOURS + 1U] = (uint8_t) (mode->colours >> 8);
        /* A font of other lines changes a text page's size, and how many there are. */
        state[STATE_PAGES] =
            (uint8_t) (!mode->graphics && page > VIDEO_SIZE / PAGES ? VIDEO_SIZE / page
                                                                    : mode->pages);
        state[STATE_LINES] = mode->lines;
    }
    state[STATE_MEMORY] = MEMORY_256K;
    (void) cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), state, sizeof(state));
}

bool video_sets_mode(const GuestRegs *regs)
{
    return ((regs->eax >> 8) & 0xFFU) == 0x00 || (regs->eax & 0xFFFFU) == 0x4F02U;
}

bool video_call(Video *video, Vm *vm, GuestRegs *regs)
{
    uint8_t ah = (uint8_t) ((regs->eax >> 8) & 0xFFU);
    uint8_t al = (uint8_t) (regs->eax & 0xFFU);
    uint8_t bh = (uint8_t) ((regs->ebx >> 8) & 0xFFU);
    uint8_t bl = (uint8_t) (regs->ebx & 0xFFU);
    uint8_t row;
    uint8_t column;
    uint8_t answer = 0;

    switch (ah) {
    case 0x00:
        if (!video_set_mode(video, vm, (uint8_t) (al & ~KEEP), (al & KEEP) != 0, &answer)) {
            return false;
        }
        set_byte(&regs->eax, 0, answer);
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
        crtc_page(video, vm);
        return true;
    case 0x06:
    case 0x07:
        scroll(video, vm, data8(vm, DATA_PAGE), (uint8_t) ((regs->ecx >> 8) & 0xFFU),
               (uint8_t) (regs->ecx & 0xFFU), (uint8_t) ((regs->edx >> 8) & 0xFFU),
               (uint8_t) (regs->edx & 0xFFU), al, bh, ah == 0x06);
        return true;
    case 0x08: {
        cursor_of(vm, bh, &row, &column);

        uint16_t cell = read_cell(vm, cell_at(vm, bh, row, column));

        if (!in_text(vm)) {
            GlyphPage shown = glyph_page(video, vm, bh);

            cell = glyphs_read(&shown, row, column);
        }
        regs->eax = (regs->eax & 0xFFFF0000U) | cell;
        return true;
    }
    case 0x09:
    case 0x0A:
        write_cells(video, vm, bh, al, bl, (uint16_t) (regs->ecx & 0xFFFFU), ah == 0x0A);
        return true;
    case 0x0B:
        if (vga_has_cga(&video->card)) {
            video_colours_cga(&video->card, bh, bl);
        } else if (bh == 0) {
            /* The border's, which CLS sets, and nobody shows (PROVISIONAL). */
            video->card.attribute[VGA_ATTRIBUTE_BORDER] = bl;
        }
        return true;
    case 0x0C:
    case 0x0D:
        return pixel_call(video, vm, regs, ah == 0x0C);
    case 0x0E:
        return video_teletype(video, vm, al, bh, bl);
    case 0x0F:
        set_byte(&regs->eax, 8, (uint8_t) columns(vm));
        /* The mode as it was asked for: its top bit when video memory was kept (PROVISIONAL). */
        set_byte(&regs->eax, 0,
                 (uint8_t) (data8(vm, DATA_MODE) | (data8(vm, DATA_CONTROL) & KEEP)));
        set_byte(&regs->ebx, 8, data8(vm, DATA_PAGE));
        return true;
    case 0x10:
        return video_colours_call(&video->card, vm, regs);
    case 0x11:
        if (al == 0x30) {
            give_font(vm, regs);
            return true;
        }
        return al >= 0x20 ? point_font(vm, regs) : load_font(video, vm, al, bh);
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
    case 0x4F:
        vesa_call(video, vm, regs);
        return true;
    /* By which a program looks for a Hercules card: a BIOS without it leaves them as they came. */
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
