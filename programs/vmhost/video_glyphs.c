/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS's letters in a graphics mode (ADR-366). A letter is drawn from the
 * table INT 43h points to, and the second half of them from INT 1Fh's in a
 * CGA's modes, so that a program shows its own by pointing them elsewhere.
 *
 * PROVISIONAL: no probe has asked for text in these modes. The rules are those
 * IBM gives for a VGA's BIOS; VESA leaves its modes to each card's, and there
 * the letters are drawn the same way.
 */
#include "video_glyphs.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "vga_memory.h"

#define GLYPHS 0x100U
#define GLYPHS_HALF 0x80U
#define DOTS 8U
/* A letter's lines, as many as the CRTC can count, and the widest row's bytes: 255 letters'. */
#define LINES_MOST 32U
#define ROW_MOST 0x0800U

/* A colour's bit that turns the dots instead. */
#define TURNED 0x80U

#define MODE_256 0x13U
#define MODE_256_PITCH 320U
#define PIXEL_SEGMENT 0xA000U
#define CGA_SEGMENT 0xB800U
#define CGA_PITCH 80U
#define CGA_ODD_LINES 0x2000U
#define BYTE_BITS 8U

/* How a mode keeps its pixels. */
typedef enum
{
    /* A bit each in the card's four planes. */
    CanvasPlanes,
    /* Two bits each or one at B800h, the odd lines 8 KB after the even ones. */
    CanvasCga,
    /* A byte each at A000h, as the processor sees it: 13h's. */
    CanvasWindow,
    /* A byte each in the card's memory, whatever part of it A000h shows: VESA's. */
    CanvasCard
} canvas_kind_t;

typedef struct
{
    canvas_kind_t kind;
    uint32_t start;
    uint32_t pitch;
    uint32_t planes;
    /* A pixel's bits in a plane, which are the bytes that a letter's eight take too. */
    uint32_t bits;
} Canvas;

static bool canvas_of(const GlyphPage *page, Canvas *canvas_out)
{
    const Vga *card = &page->video->card;
    Canvas canvas = {.start = 0, .planes = 1, .bits = BYTE_BITS};
    bool there = page->video->memory != NULL;

    if (card->large.shown) {
        canvas.kind = CanvasCard;
        canvas.pitch = card->large.pitch;
    } else if (page->mode == MODE_256) {
        canvas.kind = CanvasWindow;
        canvas.pitch = MODE_256_PITCH;
        there = true;
    } else if (vga_has_cga(card)) {
        canvas.kind = CanvasCga;
        canvas.pitch = CGA_PITCH;
        canvas.bits = (card->graphics[VGA_GRAPHICS_MODE] & VGA_GRAPHICS_TWO_BITS) != 0 ? 2U : 1U;
        there = true;
    } else {
        canvas.kind = CanvasPlanes;
        canvas.start = page->start;
        canvas.pitch = page->columns;
        canvas.planes = VGA_PLANES;
        canvas.bits = 1;
        there = there && vga_has_planes(card);
    }
    *canvas_out = canvas;

    return there && page->height != 0 && page->height <= LINES_MOST;
}

/* @p size bytes of line @p line from its byte @p from on, read into @p bytes or written. */
static void line_move(const GlyphPage *page, const Canvas *canvas, uint32_t plane, uint32_t line,
                      uint32_t from, uint8_t *bytes, uint32_t size, bool write)
{
    uint32_t segment = canvas->kind == CanvasCga ? CGA_SEGMENT : PIXEL_SEGMENT;
    uint32_t at = canvas->start + from;

    if (canvas->kind == CanvasCga) {
        at += line / 2U * canvas->pitch + (line & 1U) * CGA_ODD_LINES;
    } else {
        at += line * canvas->pitch;
    }
    if (canvas->kind == CanvasCga || canvas->kind == CanvasWindow) {
        if (write) {
            (void) cpu_low_write(page->vm, (uint16_t) segment, at, bytes, size);
        } else {
            (void) cpu_low_read(page->vm, (uint16_t) segment, at, bytes, size);
        }
        return;
    }

    uint32_t wrap = canvas->kind == CanvasPlanes ? VGA_PLANE_SIZE : VGA_CARD_MEMORY;
    volatile uint8_t *memory = &page->video->memory[plane * VGA_PLANE_SIZE];

    for (uint32_t i = 0; i < size; i++) {
        if (write) {
            memory[(at + i) % wrap] = bytes[i];
        } else {
            bytes[i] = memory[(at + i) % wrap];
        }
    }
}

/* Where a pixel's bits are in its byte, and which of the bytes that is. */
static uint32_t pixel_shift(const Canvas *canvas, uint32_t pixel)
{
    return BYTE_BITS - canvas->bits - pixel * canvas->bits % BYTE_BITS;
}

static uint32_t pixel_byte(const Canvas *canvas, uint32_t pixel)
{
    return pixel * canvas->bits / BYTE_BITS;
}

/* Eight pixels as @p plane has them, those of @p dots in @p colour and the others 0. */
static void dots_colour(const Canvas *canvas, uint32_t plane, uint8_t dots, uint8_t colour,
                        uint8_t *bytes)
{
    uint32_t value = (uint32_t) (colour >> plane) & ((1U << canvas->bits) - 1U);

    for (uint32_t i = 0; i < canvas->bits; i++) {
        bytes[i] = 0;
    }
    for (uint32_t pixel = 0; pixel < DOTS; pixel++) {
        if ((dots & (TURNED >> pixel)) != 0) {
            bytes[pixel_byte(canvas, pixel)] |= (uint8_t) (value << pixel_shift(canvas, pixel));
        }
    }
}

/* Which of eight pixels are any colour but 0. */
static uint8_t dots_shown(const Canvas *canvas, const uint8_t *bytes)
{
    uint8_t dots = 0;

    for (uint32_t pixel = 0; pixel < DOTS; pixel++) {
        uint32_t value = (uint32_t) bytes[pixel_byte(canvas, pixel)] >> pixel_shift(canvas, pixel);

        if ((value & ((1U << canvas->bits) - 1U)) != 0) {
            dots |= (uint8_t) (TURNED >> pixel);
        }
    }

    return dots;
}

static void glyph_lines(const GlyphPage *page, const Canvas *canvas, uint8_t c, uint8_t *lines_out)
{
    uint32_t index = c;
    uint32_t vector = GLYPHS_VECTOR;
    uint16_t segment;
    uint16_t offset;

    if (canvas->kind == CanvasCga && c >= GLYPHS_HALF) {
        vector = GLYPHS_VECTOR_CGA;
        index -= GLYPHS_HALF;
    }
    glyphs_pointed(page->vm, vector, &segment, &offset);
    for (uint32_t line = 0; line < page->height; line++) {
        lines_out[line] = 0;
        (void) cpu_low_read(page->vm, segment,
                            (uint16_t) (offset + index * page->height + line), &lines_out[line], 1);
    }
}

uint16_t glyphs_rom(uint32_t height)
{
    if (height == 8U) {
        return GLYPHS_ROM_8;
    }

    return height == 14U ? GLYPHS_ROM_14 : GLYPHS_ROM_16;
}

void glyphs_point(Vm *vm, uint32_t vector, uint16_t segment, uint16_t offset)
{
    (void) cpu_low_write16(vm, 0, vector * 4U, offset);
    (void) cpu_low_write16(vm, 0, vector * 4U + 2U, segment);
}

void glyphs_pointed(Vm *vm, uint32_t vector, uint16_t *segment_out, uint16_t *offset_out)
{
    *segment_out = 0;
    *offset_out = 0;
    (void) cpu_low_read16(vm, 0, vector * 4U, offset_out);
    (void) cpu_low_read16(vm, 0, vector * 4U + 2U, segment_out);
}

void glyphs_draw(const GlyphPage *page, uint32_t row, uint32_t column, uint8_t c, uint8_t colour)
{
    uint8_t lines[LINES_MOST];
    uint8_t bytes[DOTS];
    uint8_t old[DOTS];
    Canvas canvas;

    if (!canvas_of(page, &canvas) || column >= page->columns) {
        return;
    }

    bool turned = (colour & TURNED) != 0 && canvas.bits < BYTE_BITS;

    glyph_lines(page, &canvas, c, lines);
    for (uint32_t line = 0; line < page->height; line++) {
        for (uint32_t plane = 0; plane < canvas.planes; plane++) {
            uint32_t at = row * page->height + line;

            dots_colour(&canvas, plane, lines[line], colour, bytes);
            if (turned) {
                line_move(page, &canvas, plane, at, column * canvas.bits, old, canvas.bits, false);
                for (uint32_t i = 0; i < canvas.bits; i++) {
                    bytes[i] ^= old[i];
                }
            }
            line_move(page, &canvas, plane, at, column * canvas.bits, bytes, canvas.bits, true);
        }
    }
    page->video->drawn = true;
}

uint8_t glyphs_read(const GlyphPage *page, uint32_t row, uint32_t column)
{
    uint8_t shown[LINES_MOST];
    uint8_t lines[LINES_MOST];
    uint8_t bytes[DOTS];
    Canvas canvas;

    if (!canvas_of(page, &canvas) || column >= page->columns) {
        return 0;
    }
    for (uint32_t line = 0; line < page->height; line++) {
        shown[line] = 0;
        for (uint32_t plane = 0; plane < canvas.planes; plane++) {
            line_move(page, &canvas, plane, row * page->height + line, column * canvas.bits, bytes,
                      canvas.bits, false);
            shown[line] |= dots_shown(&canvas, bytes);
        }
    }
    for (uint32_t c = 0; c < GLYPHS; c++) {
        uint32_t line = 0;

        glyph_lines(page, &canvas, (uint8_t) c, lines);
        while (line < page->height && lines[line] == shown[line]) {
            line++;
        }
        if (line == page->height) {
            return (uint8_t) c;
        }
    }

    return 0;
}

void glyphs_scroll(const GlyphPage *page, const GlyphArea *area, uint32_t rows, uint8_t colour,
                   bool up)
{
    static uint8_t bytes[ROW_MOST];
    uint8_t blank[DOTS];
    Canvas canvas;

    if (!canvas_of(page, &canvas)) {
        return;
    }

    uint32_t first = area->top * page->height;
    uint32_t count = (area->bottom - area->top + 1U) * page->height;
    uint32_t by = rows * page->height;
    uint32_t left = area->left * canvas.bits;
    uint32_t size = (area->right - area->left + 1U) * canvas.bits;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t line = up ? first + i : first + count - 1U - i;

        for (uint32_t plane = 0; plane < canvas.planes; plane++) {
            if (i + by < count) {
                line_move(page, &canvas, plane, up ? line + by : line - by, left, bytes, size,
                          false);
            } else {
                dots_colour(&canvas, plane, 0xFF, colour, blank);
                for (uint32_t at = 0; at < size; at++) {
                    bytes[at] = blank[at % canvas.bits];
                }
            }
            line_move(page, &canvas, plane, line, left, bytes, size, true);
        }
    }
    page->video->drawn = true;
}
