/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The desktop onto the screen (ADR-403): its 32-bit pixels into whatever the
 * mode stores, each colour's top bits at its field's place. A screen whose
 * pixel is the desktop's own takes rows as they are. An exclusive program's
 * 16-bit buffer goes through a table of every word (ADR-415), each field widened as
 * a card shows a 16-bit mode, its bits moved up with nothing below them, so
 * that a screen of the buffer's own kind takes the words as they are. A
 * 256-colour buffer's bytes go through a table of its 256 colours, in
 * functions of their own beside the words'. Pure.
 */

#include "present.h"

#include <stddef.h>
#include <stdbool.h>

/* A colour of the desktop's, without the byte it leaves unused. */
#define COLOUR_BITS 0x00FFFFFFU
/* How many words of a program's are looked up before the screen's pixels are made of them. */
#define STRIP_PIXELS 64U

/* Whether the screen keeps each colour's byte where the desktop does, in however many a pixel. */
static bool colours_as_desktop(const PresentScreen *screen)
{
    return screen->red.size == 8U && screen->red.position == 16U && screen->green.size == 8U &&
           screen->green.position == 8U && screen->blue.size == 8U && screen->blue.position == 0U;
}

static uint32_t field_of(uint32_t value, PresentField field)
{
    return (value >> (8U - field.size)) << field.position;
}

uint32_t present_pack(const PresentScreen *screen, uint32_t xrgb)
{
    return field_of((xrgb >> 16) & 0xFFU, screen->red) |
           field_of((xrgb >> 8) & 0xFFU, screen->green) | field_of(xrgb & 0xFFU, screen->blue);
}

static uint32_t bytes_per_pixel(const PresentScreen *screen)
{
    return (screen->bits_per_pixel + 7U) / 8U;
}

static uint8_t *put_three_bytes(uint8_t *into, uint32_t value)
{
    into[0] = (uint8_t) value;
    into[1] = (uint8_t) (value >> 8);
    into[2] = (uint8_t) (value >> 16);

    return into + 3;
}

/*
 * Pixels as a 24-bit screen keeps them, in three bytes each: four are three
 * words, written whole where the screen's words begin. A write to a card's
 * memory costs a turn on its bus whether it carries one byte or four.
 */
static void put_packed(uint8_t *into, const uint32_t *values, uint32_t count)
{
    for (; count != 0 && ((uintptr_t) into & 3U) != 0; count--) {
        into = put_three_bytes(into, *values++);
    }

    uint32_t *words = (uint32_t *) (void *) into;

    for (; count >= 4U; count -= 4U) {
        uint32_t second = values[1] & COLOUR_BITS;
        uint32_t third = values[2] & COLOUR_BITS;

        words[0] = (values[0] & COLOUR_BITS) | second << 24;
        words[1] = second >> 8 | third << 16;
        words[2] = third >> 16 | values[3] << 8;
        words += 3;
        values += 4;
    }
    into = (uint8_t *) words;
    for (; count != 0; count--) {
        into = put_three_bytes(into, *values++);
    }
}

/*
 * Pixels the screen keeps as the desktop does, by the string instruction: it
 * takes no more time than a loop where a processor is emulated, and less where
 * it is not, because a processor moves such a run in more than words.
 */
static void copy_pixels(uint32_t *into, const uint32_t *out_of, uint32_t count)
{
#if defined(__i386__) || defined(__x86_64__)
    size_t left = count;

    __asm__ volatile("rep movsl" : "+D"(into), "+S"(out_of), "+c"(left) : : "memory");
#else
    for (uint32_t x = 0; x < count; x++) {
        into[x] = out_of[x];
    }
#endif
}

static void copy_row(const PresentScreen *screen, uint8_t *into, const uint32_t *out_of,
                     uint32_t count)
{
    uint32_t bytes = bytes_per_pixel(screen);

    if (colours_as_desktop(screen) && bytes == 4U) {
        copy_pixels((uint32_t *) (void *) into, out_of, count);
        return;
    }
    if (colours_as_desktop(screen) && bytes == 3U) {
        put_packed(into, out_of, count);
        return;
    }
    for (uint32_t x = 0; x < count; x++) {
        uint32_t value = present_pack(screen, out_of[x]);

        for (uint32_t byte = 0; byte < bytes; byte++) {
            into[x * bytes + byte] = (uint8_t) (value >> (8U * byte));
        }
    }
}

/* A rectangle cut to what the screen and the source both have; false when nothing is left. */
static bool cut(const PresentScreen *screen, uint32_t source_width, uint32_t source_height,
                int32_t *left, int32_t *top, int32_t *right, int32_t *bottom)
{
    uint32_t width = screen->width < source_width ? screen->width : source_width;
    uint32_t height = screen->height < source_height ? screen->height : source_height;

    if (*left < 0) {
        *left = 0;
    }
    if (*top < 0) {
        *top = 0;
    }
    if (*right > (int32_t) width) {
        *right = (int32_t) width;
    }
    if (*bottom > (int32_t) height) {
        *bottom = (int32_t) height;
    }

    return *left < *right && *top < *bottom;
}

void present_rect(const PresentScreen *screen, const PresentDesktop *desktop, int32_t left,
                  int32_t top, int32_t right, int32_t bottom)
{
    if (!cut(screen, desktop->width, desktop->height, &left, &top, &right, &bottom)) {
        return;
    }

    uint32_t bytes = bytes_per_pixel(screen);

    for (int32_t y = top; y < bottom; y++) {
        const uint32_t *out_of =
            (const uint32_t *) (desktop->pixels + (uint32_t) y * desktop->pitch) + left;
        uint8_t *into = screen->pixels + (uint32_t) y * screen->pitch + (uint32_t) left * bytes;

        copy_row(screen, into, out_of, (uint32_t) (right - left));
    }
}

static uint32_t widened(uint32_t value, uint32_t bits)
{
    return value << (8U - bits);
}

void present_table_make(PresentTable *table, const PresentScreen *screen, present_words_t words)
{
    table->words = words;
    for (uint32_t word = 0; word < PRESENT_WORDS; word++) {
        uint32_t red =
            words == PresentWords565 ? widened(word >> 11, 5U) : widened((word >> 10) & 0x1FU, 5U);
        uint32_t green = words == PresentWords565 ? widened((word >> 5) & 0x3FU, 6U)
                                                  : widened((word >> 5) & 0x1FU, 5U);
        uint32_t blue = widened(word & 0x1FU, 5U);

        table->value[word] = present_pack(screen, red << 16 | green << 8 | blue);
    }
}

/* Whether the screen stores the words as they are: 5:6:5 in 16 bits, or 5:5:5 in 15. */
static bool same_as_words(const PresentScreen *screen, present_words_t words)
{
    uint32_t green_bits = words == PresentWords565 ? 6U : 5U;

    return screen->bits_per_pixel == (words == PresentWords565 ? 16U : 15U) &&
           screen->red.size == 5U && screen->red.position == 5U + green_bits &&
           screen->green.size == green_bits && screen->green.position == 5U &&
           screen->blue.size == 5U && screen->blue.position == 0U;
}

/* Pixels as the screen stores them, in the @p bytes each takes there. */
static void put_values(uint8_t *into, const uint32_t *values, uint32_t count, uint32_t bytes)
{
    if (bytes == 3U) {
        put_packed(into, values, count);
        return;
    }
    for (uint32_t x = 0; x < count; x++) {
        if (bytes == 4U) {
            ((uint32_t *) (void *) into)[x] = values[x];
        } else {
            ((uint16_t *) (void *) into)[x] = (uint16_t) values[x];
        }
    }
}

/* A row of words onto the screen, looked up a strip at a time. */
static void put_words(uint8_t *into, const PresentTable *table, const uint16_t *words,
                      uint32_t count, uint32_t bytes)
{
    uint32_t values[STRIP_PIXELS];

    while (count != 0) {
        uint32_t strip = count < STRIP_PIXELS ? count : STRIP_PIXELS;

        for (uint32_t x = 0; x < strip; x++) {
            values[x] = table->value[words[x]];
        }
        put_values(into, values, strip, bytes);
        into += strip * bytes;
        words += strip;
        count -= strip;
    }
}

void present_words_rect(const PresentScreen *screen, const PresentTable *table,
                        const PresentBuffer *buffer, int32_t left, int32_t top, int32_t right,
                        int32_t bottom)
{
    if (!cut(screen, buffer->width, buffer->height, &left, &top, &right, &bottom)) {
        return;
    }

    uint32_t bytes = bytes_per_pixel(screen);
    bool as_they_are = same_as_words(screen, table->words);

    for (int32_t y = top; y < bottom; y++) {
        const uint16_t *out_of =
            (const uint16_t *) (buffer->pixels + (uint32_t) y * buffer->pitch) + left;
        uint8_t *into = screen->pixels + (uint32_t) y * screen->pitch + (uint32_t) left * bytes;
        uint32_t count = (uint32_t) (right - left);

        if (as_they_are) {
            for (uint32_t x = 0; x < count; x++) {
                ((uint16_t *) into)[x] = out_of[x];
            }
        } else if (bytes == 4U) {
            for (uint32_t x = 0; x < count; x++) {
                ((uint32_t *) into)[x] = table->value[out_of[x]];
            }
        } else {
            put_words(into, table, out_of, count, bytes);
        }
    }
}

/*
 * Whether @p count words differ, and their copy, two words at a time where
 * both runs allow it: a row is compared at every present, and a byte at a
 * time it costs more than converting it would.
 */
static bool words_differ(const uint8_t *first, const uint8_t *second, uint32_t count)
{
    const uint16_t *a = (const uint16_t *) (const void *) first;
    const uint16_t *b = (const uint16_t *) (const void *) second;

    if (count != 0 && ((uintptr_t) a & 2U) != 0) {
        if (*a++ != *b++) {
            return true;
        }
        count--;
    }
    if (((uintptr_t) b & 2U) == 0) {
        const uint32_t *wide_a = (const uint32_t *) (const void *) a;
        const uint32_t *wide_b = (const uint32_t *) (const void *) b;

        for (; count >= 2U; count -= 2U) {
            if (*wide_a++ != *wide_b++) {
                return true;
            }
        }
        a = (const uint16_t *) (const void *) wide_a;
        b = (const uint16_t *) (const void *) wide_b;
    }
    for (; count != 0; count--) {
        if (*a++ != *b++) {
            return true;
        }
    }

    return false;
}

static void words_copy(uint8_t *into, const uint8_t *out_of, uint32_t count)
{
    uint16_t *to = (uint16_t *) (void *) into;
    const uint16_t *from = (const uint16_t *) (const void *) out_of;

    if (count != 0 && ((uintptr_t) to & 2U) != 0) {
        *to++ = *from++;
        count--;
    }
    if (((uintptr_t) from & 2U) == 0) {
        uint32_t *wide_to = (uint32_t *) (void *) to;
        const uint32_t *wide_from = (const uint32_t *) (const void *) from;

        for (; count >= 2U; count -= 2U) {
            *wide_to++ = *wide_from++;
        }
        to = (uint16_t *) (void *) wide_to;
        from = (const uint16_t *) (const void *) wide_from;
    }
    for (; count != 0; count--) {
        *to++ = *from++;
    }
}

/*
 * The rows of a rectangle whose words differ from @p shown's, a copy of the
 * words the screen shows laid out as the buffer is, written and copied there;
 * the rows from @p forced_top to @p forced_bottom are written whatever they
 * hold, where the screen shows something else (a pointer's picture). A row
 * the screen already shows is not written again: a program that presents an
 * unchanged picture many times a second would otherwise keep rewriting the
 * card's memory, which an emulator then has to show again each time. Gives
 * how many rows were written.
 */
uint32_t present_words_changed(const PresentScreen *screen, const PresentTable *table,
                               const PresentBuffer *buffer, uint8_t *shown, int32_t left,
                               int32_t top, int32_t right, int32_t bottom, int32_t forced_top,
                               int32_t forced_bottom)
{
    if (!cut(screen, buffer->width, buffer->height, &left, &top, &right, &bottom)) {
        return 0;
    }

    uint32_t count = (uint32_t) (right - left);
    uint32_t written = 0;
    int32_t run = -1;

    for (int32_t y = top; y <= bottom; y++) {
        bool write = false;

        if (y < bottom) {
            uint32_t at = (uint32_t) y * buffer->pitch + (uint32_t) left * 2U;

            write = (y >= forced_top && y < forced_bottom) ||
                    words_differ(buffer->pixels + at, shown + at, count);
            if (write) {
                words_copy(shown + at, buffer->pixels + at, count);
                written++;
            }
        }
        if (write && run < 0) {
            run = y;
        } else if (!write && run >= 0) {
            present_words_rect(screen, table, buffer, left, run, right, y);
            run = -1;
        }
    }

    return written;
}

void present_colours_make(PresentColours *colours, const PresentScreen *screen,
                          const volatile uint32_t *xrgb)
{
    for (uint32_t index = 0; index < PRESENT_COLOURS; index++) {
        colours->value[index] = present_pack(screen, xrgb[index]);
    }
}

void present_indexes_rect(const PresentScreen *screen, const PresentColours *colours,
                          const PresentBuffer *buffer, int32_t left, int32_t top, int32_t right,
                          int32_t bottom)
{
    if (!cut(screen, buffer->width, buffer->height, &left, &top, &right, &bottom)) {
        return;
    }

    uint32_t bytes = bytes_per_pixel(screen);
    uint32_t values[STRIP_PIXELS];

    for (int32_t y = top; y < bottom; y++) {
        const uint8_t *out_of = buffer->pixels + (uint32_t) y * buffer->pitch + (uint32_t) left;
        uint8_t *into = screen->pixels + (uint32_t) y * screen->pitch + (uint32_t) left * bytes;
        uint32_t count = (uint32_t) (right - left);

        if (bytes == 4U) {
            for (uint32_t x = 0; x < count; x++) {
                ((uint32_t *) (void *) into)[x] = colours->value[out_of[x]];
            }
            continue;
        }
        while (count != 0) {
            uint32_t strip = count < STRIP_PIXELS ? count : STRIP_PIXELS;

            for (uint32_t x = 0; x < strip; x++) {
                values[x] = colours->value[out_of[x]];
            }
            put_values(into, values, strip, bytes);
            into += strip * bytes;
            out_of += strip;
            count -= strip;
        }
    }
}

/*
 * Whether @p count bytes differ, four at a time past the first few: both runs
 * begin at one place of rows laid out alike, so what aligns one aligns the other.
 */
static bool bytes_differ(const uint8_t *a, const uint8_t *b, uint32_t count)
{
    for (; count != 0 && ((uintptr_t) a & 3U) != 0; count--) {
        if (*a++ != *b++) {
            return true;
        }
    }
    for (; count >= 4U; count -= 4U) {
        if (*(const uint32_t *) (const void *) a != *(const uint32_t *) (const void *) b) {
            return true;
        }
        a += 4;
        b += 4;
    }
    for (; count != 0; count--) {
        if (*a++ != *b++) {
            return true;
        }
    }

    return false;
}

static void bytes_copy(uint8_t *into, const uint8_t *out_of, uint32_t count)
{
    for (; count != 0 && ((uintptr_t) into & 3U) != 0; count--) {
        *into++ = *out_of++;
    }
    for (; count >= 4U; count -= 4U) {
        *(uint32_t *) (void *) into = *(const uint32_t *) (const void *) out_of;
        into += 4;
        out_of += 4;
    }
    for (; count != 0; count--) {
        *into++ = *out_of++;
    }
}

/* As present_words_changed; a change of colours alone is the caller's to force. */
uint32_t present_indexes_changed(const PresentScreen *screen, const PresentColours *colours,
                                 const PresentBuffer *buffer, uint8_t *shown, int32_t left,
                                 int32_t top, int32_t right, int32_t bottom, int32_t forced_top,
                                 int32_t forced_bottom)
{
    if (!cut(screen, buffer->width, buffer->height, &left, &top, &right, &bottom)) {
        return 0;
    }

    uint32_t count = (uint32_t) (right - left);
    uint32_t written = 0;

    for (int32_t y = top; y < bottom; y++) {
        uint32_t at = (uint32_t) y * buffer->pitch + (uint32_t) left;

        if ((y >= forced_top && y < forced_bottom) ||
            bytes_differ(buffer->pixels + at, shown + at, count)) {
            bytes_copy(shown + at, buffer->pixels + at, count);
            present_indexes_rect(screen, colours, buffer, left, y, right, y + 1);
            written++;
        }
    }

    return written;
}

void present_box_indexes(PresentBox *box, const PresentColours *colours,
                         const PresentBuffer *buffer, int32_t left, int32_t top)
{
    uint32_t *value = box->value;

    box->left = left;
    box->top = top;
    for (int32_t y = top; y < top + (int32_t) PRESENT_POINTER_SIZE; y++) {
        bool row = y >= 0 && y < (int32_t) buffer->height;
        const uint8_t *indexes = row ? buffer->pixels + (uint32_t) y * buffer->pitch : NULL;

        for (int32_t x = left; x < left + (int32_t) PRESENT_POINTER_SIZE; x++) {
            bool held = row && x >= 0 && x < (int32_t) buffer->width;

            *value++ = held ? colours->value[indexes[x]] : 0U;
        }
    }
}

void present_box_words(PresentBox *box, const PresentTable *table, const PresentBuffer *buffer,
                       int32_t left, int32_t top)
{
    uint32_t *value = box->value;

    box->left = left;
    box->top = top;
    for (int32_t y = top; y < top + (int32_t) PRESENT_POINTER_SIZE; y++) {
        const uint16_t *words = NULL;

        if (y >= 0 && y < (int32_t) buffer->height) {
            words =
                (const uint16_t *) (const void *) (buffer->pixels + (uint32_t) y * buffer->pitch);
        }
        for (int32_t x = left; x < left + (int32_t) PRESENT_POINTER_SIZE; x++) {
            bool held = words != NULL && x >= 0 && x < (int32_t) buffer->width;

            *value++ = held ? table->value[words[x]] : 0U;
        }
    }
}

void present_box_desktop(PresentBox *box, const PresentScreen *screen,
                         const PresentDesktop *desktop, int32_t left, int32_t top, int32_t right,
                         int32_t bottom)
{
    int32_t size = (int32_t) PRESENT_POINTER_SIZE;

    if (left < box->left) {
        left = box->left;
    }
    if (top < box->top) {
        top = box->top;
    }
    if (right > box->left + size) {
        right = box->left + size;
    }
    if (bottom > box->top + size) {
        bottom = box->top + size;
    }
    if (!cut(screen, desktop->width, desktop->height, &left, &top, &right, &bottom)) {
        return;
    }
    for (int32_t y = top; y < bottom; y++) {
        const uint32_t *out_of =
            (const uint32_t *) (const void *) (desktop->pixels + (uint32_t) y * desktop->pitch);

        for (int32_t x = left; x < right; x++) {
            box->value[(y - box->top) * size + (x - box->left)] = present_pack(screen, out_of[x]);
        }
    }
}

/*
 * A pointer drawn as Windows draws a cursor: each pixel ANDed with its mask
 * bit's all or nothing, then XORed with its colour as the screen stores it.
 */
void present_box_pointer(PresentBox *box, const PresentScreen *screen, const uint8_t *and_mask,
                         const uint32_t *colours)
{
    for (uint32_t bit = 0; bit < PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE; bit++) {
        bool keep = (and_mask[bit / 8U] & (0x80U >> (bit % 8U))) != 0;

        box->value[bit] = (keep ? box->value[bit] : 0U) ^ present_pack(screen, colours[bit]);
    }
}

/*
 * The box onto the screen, no further than the buffer goes, as the desktop's
 * own pointer ends where the desktop does: a screen can be the larger one,
 * and nothing takes away again what is drawn past the buffer.
 */
void present_box(const PresentScreen *screen, const PresentBuffer *buffer, const PresentBox *box)
{
    int32_t size = (int32_t) PRESENT_POINTER_SIZE;
    int32_t left = box->left;
    int32_t top = box->top;
    int32_t right = left + size;
    int32_t bottom = top + size;
    uint32_t bytes = bytes_per_pixel(screen);

    if (!cut(screen, buffer->width, buffer->height, &left, &top, &right, &bottom)) {
        return;
    }
    for (int32_t y = top; y < bottom; y++) {
        put_values(screen->pixels + (uint32_t) y * screen->pitch + (uint32_t) left * bytes,
                   box->value + (y - box->top) * size + (left - box->left),
                   (uint32_t) (right - left), bytes);
    }
}

void present_clear_outside(const PresentScreen *screen, const PresentDesktop *desktop)
{
    uint32_t bytes = bytes_per_pixel(screen);

    for (uint32_t y = 0; y < screen->height; y++) {
        uint32_t from = y < desktop->height ? desktop->width : 0;
        uint8_t *row = screen->pixels + y * screen->pitch;

        for (uint32_t at = from * bytes; at < screen->width * bytes; at++) {
            row[at] = 0;
        }
    }
}
