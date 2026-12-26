/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The display driver's presenting (ADR-403): the desktop's 32-bit pixels as
 * each kind of screen stores them, a rectangle cut to what both have, and the
 * screen past the desktop cleared; and an exclusive program's 16-bit words, each
 * field moved up as a card shows a 16-bit mode (ADR-415).
 */

#include "host_test.h"

#include <string.h>

#include "present.h"

#define DESKTOP_WIDTH 4U
#define DESKTOP_HEIGHT 2U

static const uint32_t desktop_pixels[DESKTOP_WIDTH * DESKTOP_HEIGHT] = {
    0x00FF0000, 0x0000FF00, 0x000000FF, 0x00123456, 0x00FFFFFF, 0x00000000, 0x00808080, 0x00F8FCF8,
};

static const PresentDesktop desktop = {(const uint8_t *) desktop_pixels, DESKTOP_WIDTH,
                                       DESKTOP_HEIGHT, DESKTOP_WIDTH * 4};

static PresentScreen screen_of(uint8_t *pixels, uint32_t width, uint32_t height, uint32_t pitch,
                               uint32_t bits, PresentField red, PresentField green,
                               PresentField blue)
{
    return (PresentScreen) {pixels, width, height, pitch, bits, red, green, blue};
}

static void test_display_present_formats(void)
{
    uint8_t pixels[6 * 3 * 4];
    PresentScreen screen;

    memset(pixels, 0xAA, sizeof(pixels));
    screen = screen_of(pixels, 4, 2, 16, 32, (PresentField) {8, 16}, (PresentField) {8, 8},
                       (PresentField) {8, 0});
    present_rect(&screen, &desktop, 0, 0, 4, 2);
    host_expect("32 bits as the desktop's, as they are", memcmp(pixels, desktop_pixels, 32) == 0);

    screen = screen_of(pixels, 4, 2, 16, 32, (PresentField) {8, 0}, (PresentField) {8, 8},
                       (PresentField) {8, 16});
    present_rect(&screen, &desktop, 0, 0, 4, 2);
    host_expect("32 bits, blue high",
                ((uint32_t *) pixels)[0] == 0x000000FF && ((uint32_t *) pixels)[3] == 0x00563412);

    memset(pixels, 0xAA, sizeof(pixels));
    screen = screen_of(pixels, 4, 2, 12, 24, (PresentField) {8, 16}, (PresentField) {8, 8},
                       (PresentField) {8, 0});
    present_rect(&screen, &desktop, 0, 0, 4, 2);
    host_expect("24 bits, blue first",
                pixels[0] == 0x00 && pixels[1] == 0x00 && pixels[2] == 0xFF && pixels[9] == 0x56 &&
                    pixels[10] == 0x34 && pixels[11] == 0x12 && pixels[12] == 0xFF);

    memset(pixels, 0xAA, sizeof(pixels));
    screen = screen_of(pixels, 4, 2, 8, 16, (PresentField) {5, 11}, (PresentField) {6, 5},
                       (PresentField) {5, 0});
    present_rect(&screen, &desktop, 0, 0, 4, 2);
    host_expect("16 bits, 5:6:5", pixels[0] == 0x00 && pixels[1] == 0xF8 && pixels[2] == 0xE0 &&
                                      pixels[3] == 0x07 && pixels[4] == 0x1F && pixels[5] == 0x00);
    host_expect("16 bits, the top bits kept",
                present_pack(&screen, 0x00123456) ==
                    ((0x12U >> 3) << 11 | (0x34U >> 2) << 5 | (0x56U >> 3)));

    screen = screen_of(pixels, 4, 2, 8, 15, (PresentField) {5, 10}, (PresentField) {5, 5},
                       (PresentField) {5, 0});
    host_expect("15 bits, 5:5:5", present_pack(&screen, 0x00FF0000) == 0x7C00 &&
                                      present_pack(&screen, 0x0000FF00) == 0x03E0 &&
                                      present_pack(&screen, 0x00F8FCF8) == 0x7FFF);
}

static void test_display_present_cuts(void)
{
    uint32_t pixels[6 * 3];
    PresentScreen screen = {(uint8_t *) pixels, 6, 3, 24, 32, {8, 16}, {8, 8}, {8, 0}};

    memset(pixels, 0xAA, sizeof(pixels));
    present_rect(&screen, &desktop, -5, -5, 2, 1);
    host_expect("a rectangle cut at the top left",
                pixels[0] == 0x00FF0000 && pixels[1] == 0x0000FF00 && pixels[2] == 0xAAAAAAAA &&
                    pixels[6] == 0xAAAAAAAA);
    present_rect(&screen, &desktop, 3, 1, 50, 50);
    host_expect("cut to the desktop's size", pixels[6 + 3] == 0x00F8FCF8 &&
                                                 pixels[6 + 4] == 0xAAAAAAAA &&
                                                 pixels[12 + 3] == 0xAAAAAAAA);
    present_rect(&screen, &desktop, 2, 2, 1, 1);
    host_expect("an empty one touches nothing", pixels[6 + 2] == 0xAAAAAAAA);

    present_clear_outside(&screen, &desktop);
    host_expect("past the desktop cleared", pixels[4] == 0 && pixels[5] == 0 &&
                                                pixels[6 + 4] == 0 && pixels[12] == 0 &&
                                                pixels[17] == 0);
    host_expect("the desktop's part left", pixels[0] == 0x00FF0000 && pixels[6 + 3] == 0x00F8FCF8);
}

/* Red, green, blue and white; then each field's lowest step, black and two greys. */
static const uint16_t words_565[DESKTOP_WIDTH * DESKTOP_HEIGHT] = {
    0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0821, 0x0000, 0x8410, 0x7BEF,
};
static const uint16_t words_555[DESKTOP_WIDTH] = {0x7C00, 0x03E0, 0x001F, 0x8000};
static PresentTable table;

static void test_display_present_words(void)
{
    uint8_t pixels[6 * 3 * 4];
    uint32_t *wide = (uint32_t *) pixels;
    PresentBuffer buffer = {(const uint8_t *) words_565, DESKTOP_WIDTH, DESKTOP_HEIGHT,
                            DESKTOP_WIDTH * 2};
    PresentBuffer row_555 = {(const uint8_t *) words_555, DESKTOP_WIDTH, 1, DESKTOP_WIDTH * 2};
    PresentScreen screen = screen_of(pixels, 4, 2, 16, 32, (PresentField) {8, 16},
                                     (PresentField) {8, 8}, (PresentField) {8, 0});

    present_table_make(&table, &screen, PresentWords565);
    memset(pixels, 0xAA, sizeof(pixels));
    present_words_rect(&screen, &table, &buffer, 0, 0, 4, 2);
    host_expect("5:6:5 onto 32 bits, each field moved up",
                wide[0] == 0x00F80000 && wide[1] == 0x0000FC00 && wide[2] == 0x000000F8 &&
                    wide[3] == 0x00F8FCF8);
    host_expect("5:6:5's lowest steps, black and greys", wide[4] == 0x00080408 && wide[5] == 0 &&
                                                             wide[6] == 0x00808080 &&
                                                             wide[7] == 0x00787C78);

    screen = screen_of(pixels, 4, 2, 12, 24, (PresentField) {8, 16}, (PresentField) {8, 8},
                       (PresentField) {8, 0});
    present_table_make(&table, &screen, PresentWords565);
    memset(pixels, 0xAA, sizeof(pixels));
    present_words_rect(&screen, &table, &buffer, 0, 0, 4, 2);
    host_expect("5:6:5 onto 24 bits, blue first",
                pixels[0] == 0x00 && pixels[1] == 0x00 && pixels[2] == 0xF8 && pixels[3] == 0x00 &&
                    pixels[4] == 0xFC && pixels[5] == 0x00 && pixels[12] == 0x08 &&
                    pixels[13] == 0x04 && pixels[14] == 0x08);

    screen = screen_of(pixels, 4, 2, 8, 16, (PresentField) {5, 11}, (PresentField) {6, 5},
                       (PresentField) {5, 0});
    present_table_make(&table, &screen, PresentWords565);
    memset(pixels, 0xAA, sizeof(pixels));
    present_words_rect(&screen, &table, &buffer, 0, 0, 4, 2);
    host_expect("5:6:5 onto 5:6:5, the words as they are",
                memcmp(pixels, words_565, sizeof(words_565)) == 0);
    host_expect("the table gives a 5:6:5 screen its own words",
                table.value[0x7BEF] == 0x7BEF && table.value[0x0821] == 0x0821);

    screen = screen_of(pixels, 4, 2, 16, 32, (PresentField) {8, 16}, (PresentField) {8, 8},
                       (PresentField) {8, 0});
    present_table_make(&table, &screen, PresentWords555);
    memset(pixels, 0xAA, sizeof(pixels));
    present_words_rect(&screen, &table, &row_555, 0, 0, 4, 1);
    host_expect("5:5:5 onto 32 bits, its top bit unused",
                wide[0] == 0x00F80000 && wide[1] == 0x0000F800 && wide[2] == 0x000000F8 &&
                    wide[3] == 0);

    screen = screen_of(pixels, 4, 2, 8, 15, (PresentField) {5, 10}, (PresentField) {5, 5},
                       (PresentField) {5, 0});
    present_table_make(&table, &screen, PresentWords555);
    memset(pixels, 0xAA, sizeof(pixels));
    present_words_rect(&screen, &table, &row_555, 0, 0, 4, 1);
    host_expect("5:5:5 onto 5:5:5, the words as they are",
                memcmp(pixels, words_555, sizeof(words_555)) == 0);

    screen = screen_of(pixels, 6, 3, 24, 32, (PresentField) {8, 16}, (PresentField) {8, 8},
                       (PresentField) {8, 0});
    present_table_make(&table, &screen, PresentWords565);
    memset(pixels, 0xAA, sizeof(pixels));
    present_words_rect(&screen, &table, &buffer, -3, 1, 50, 50);
    host_expect("words cut to the buffer's size",
                wide[0] == 0xAAAAAAAA && wide[6] == 0x00080408 && wide[6 + 3] == 0x00787C78 &&
                    wide[6 + 4] == 0xAAAAAAAA && wide[12] == 0xAAAAAAAA);
}

/*
 * Only the rows that differ from the copy of what the screen shows are
 * written, and copied there, so that an unchanged picture presented again
 * writes nothing; rows under the pointer are written whatever they hold.
 */
static void test_display_present_changed(void)
{
    uint16_t words[4 * 3] = {
        0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0821, 0x0000,
        0x8410, 0x7BEF, 0x1111, 0x2222, 0x3333, 0x4444,
    };
    uint16_t shown[4 * 3];
    uint8_t pixels[4 * 3 * 4];
    uint32_t *wide = (uint32_t *) pixels;
    PresentBuffer buffer = {(const uint8_t *) words, 4, 3, 8};
    PresentScreen screen = screen_of(pixels, 4, 3, 16, 32, (PresentField) {8, 16},
                                     (PresentField) {8, 8}, (PresentField) {8, 0});

    present_table_make(&table, &screen, PresentWords565);
    memcpy(shown, words, sizeof(words));
    shown[5] = 0x1234;
    memset(pixels, 0xAA, sizeof(pixels));
    host_expect(
        "only the row that differs from what the screen shows is written",
        present_words_changed(&screen, &table, &buffer, (uint8_t *) shown, 0, 0, 4, 3, 0, 0) == 1 &&
            wide[0] == 0xAAAAAAAA && wide[4] == 0x00080408 && wide[8] == 0xAAAAAAAA);
    host_expect("and copied, so that presenting it again writes nothing",
                shown[5] == 0x0000 &&
                    present_words_changed(&screen, &table, &buffer, (uint8_t *) shown, 0, 0, 4, 3,
                                          0, 0) == 0);
    host_expect(
        "a row under the pointer is written whatever it holds",
        present_words_changed(&screen, &table, &buffer, (uint8_t *) shown, 0, 0, 4, 3, 2, 3) == 1 &&
            wide[8] == table.value[0x1111] && wide[0] == 0xAAAAAAAA);
    words[3] = 0x0001;
    host_expect(
        "a word changed outside the rectangle is left for its own post",
        present_words_changed(&screen, &table, &buffer, (uint8_t *) shown, 0, 0, 3, 3, 0, 0) == 0);
    host_expect(
        "and written by it",
        present_words_changed(&screen, &table, &buffer, (uint8_t *) shown, 2, 0, 4, 3, 0, 0) == 1 &&
            wide[3] == table.value[0x0001] && wide[2] == table.value[0x001F] &&
            wide[1] == 0xAAAAAAAA);
}

/* A 256-colour buffer: each byte its colour, and the same bytes in other colours. */
static void test_display_present_indexes(void)
{
    static uint32_t xrgb[PRESENT_COLOURS];
    static PresentColours colours;
    static PresentBox under;
    uint8_t indexes[8 * 3] = {
        0, 1, 2, 3, 4, 5, 255, 9, 7, 7, 7, 7, 7, 7, 7, 7, 1, 2, 3, 4, 5, 6, 7, 8,
    };
    uint8_t shown[8 * 3];
    uint8_t pixels[8 * 3 * 4];
    uint32_t *wide = (uint32_t *) (void *) pixels;
    uint16_t *narrow = (uint16_t *) (void *) pixels;
    PresentBuffer buffer = {indexes, 7, 3, 8};
    PresentScreen screen = screen_of(pixels, 8, 3, 32, 32, (PresentField) {8, 16},
                                     (PresentField) {8, 8}, (PresentField) {8, 0});
    PresentScreen small = screen_of(pixels, 8, 3, 16, 16, (PresentField) {5, 11},
                                    (PresentField) {6, 5}, (PresentField) {5, 0});
    PresentScreen packed = screen_of(pixels, 8, 3, 24, 24, (PresentField) {8, 16},
                                     (PresentField) {8, 8}, (PresentField) {8, 0});

    for (uint32_t i = 0; i < PRESENT_COLOURS; i++) {
        xrgb[i] = i << 16 | (255U - i) << 8 | (i ^ 0x55U);
    }
    present_colours_make(&colours, &screen, xrgb);
    memset(pixels, 0xAA, sizeof(pixels));
    present_indexes_rect(&screen, &colours, &buffer, 0, 0, 100, 1);
    host_expect("each byte shows its colour, all eight bits of it, and none past the buffer",
                wide[0] == 0x0000FF55 && wide[1] == 0x0001FE54 && wide[6] == 0x00FF00AA &&
                    wide[7] == 0xAAAAAAAA && wide[8] == 0xAAAAAAAA);
    present_colours_make(&colours, &packed, xrgb);
    memset(pixels, 0xAA, sizeof(pixels));
    present_indexes_rect(&packed, &colours, &buffer, 1, 0, 7, 1);
    host_expect("in three bytes a pixel, from the second on",
                pixels[2] == 0xAA && pixels[3] == 0x54 && pixels[4] == 0xFE && pixels[5] == 0x01 &&
                    pixels[18] == 0xAA && pixels[19] == 0x00 && pixels[20] == 0xFF &&
                    pixels[21] == 0xAA);
    present_colours_make(&colours, &small, xrgb);
    memset(pixels, 0xAA, sizeof(pixels));
    present_indexes_rect(&small, &colours, &buffer, 5, 0, 7, 1);
    host_expect("and in two, each colour's top bits",
                narrow[4] == 0xAAAA && narrow[5] == present_pack(&small, xrgb[5]) &&
                    narrow[6] == present_pack(&small, xrgb[255]) && narrow[7] == 0xAAAA);

    present_colours_make(&colours, &screen, xrgb);
    memcpy(shown, indexes, sizeof(shown));
    shown[8 + 6] = 1;
    memset(pixels, 0xAA, sizeof(pixels));
    host_expect("a byte left of the change is not enough to write its row",
                present_indexes_changed(&screen, &colours, &buffer, shown, 0, 0, 6, 3, 0, 0) == 0);
    host_expect("only the row whose bytes differ is written, and copied",
                present_indexes_changed(&screen, &colours, &buffer, shown, 1, 0, 7, 3, 0, 0) == 1 &&
                    wide[1] == 0xAAAAAAAA && wide[8] == 0xAAAAAAAA && wide[9] == xrgb[7] &&
                    wide[14] == xrgb[7] && wide[17] == 0xAAAAAAAA && shown[8 + 6] == 7 &&
                    present_indexes_changed(&screen, &colours, &buffer, shown, 0, 0, 7, 3, 0, 0) ==
                        0);
    xrgb[7] = 0x00123456;
    present_colours_make(&colours, &screen, xrgb);
    host_expect("the same bytes in other colours are written where they are forced",
                present_indexes_changed(&screen, &colours, &buffer, shown, 0, 0, 7, 3, 1, 3) == 2 &&
                    wide[8] == 0x00123456 && wide[16 + 6] == 0x00123456 && wide[0] == 0xAAAAAAAA);

    present_box_indexes(&under, &colours, &buffer, -1, 1);
    host_expect("under the pointer the buffer's colours, and nothing outside it",
                under.value[0] == 0 && under.value[1] == 0x00123456 &&
                    under.value[7] == 0x00123456 && under.value[8] == 0 &&
                    under.value[PRESENT_POINTER_SIZE + 1U] == xrgb[1] &&
                    under.value[2U * PRESENT_POINTER_SIZE + 1U] == 0);
}

/* The word whose colour lies under the pointers below, and what a 32-bit screen shows for it. */
#define UNDER_WORD 0x2ACE
#define UNDER 0x00285870U

static PresentBox box;

/* A pointer over a buffer of one word, as the driver shows it, at (left, top). */
static void show_pointer(const PresentScreen *screen, const uint8_t *and_mask,
                         const uint32_t *colours, int32_t left, int32_t top)
{
    static uint16_t words[4 * 2];
    PresentBuffer buffer = {(const uint8_t *) words, 4, 2, 8};

    for (uint32_t i = 0; i < 8; i++) {
        words[i] = UNDER_WORD;
    }
    present_words_rect(screen, &table, &buffer, 0, 0, 4, 2);
    present_box_words(&box, &table, &buffer, left, top);
    present_box_pointer(&box, screen, and_mask, colours);
    present_box(screen, &buffer, &box);
}

/* A pointer's picture: its top left pixel black, the next white, the next inverting, the rest left.
 */
static void test_display_present_pointer(void)
{
    uint32_t pixels[4 * 2];
    uint8_t and_mask[PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE / 8];
    uint32_t colours[PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE];
    PresentScreen screen = screen_of((uint8_t *) pixels, 4, 2, 16, 32, (PresentField) {8, 16},
                                     (PresentField) {8, 8}, (PresentField) {8, 0});

    present_table_make(&table, &screen, PresentWords565);
    memset(and_mask, 0xFF, sizeof(and_mask));
    memset(colours, 0, sizeof(colours));
    and_mask[0] = 0x3F;
    colours[1] = 0x00FFFFFF;
    colours[2] = 0x00FFFFFF;
    show_pointer(&screen, and_mask, colours, 0, 0);
    host_expect("a pointer's black, white, inverted and clear pixels",
                pixels[0] == 0 && pixels[1] == 0x00FFFFFF && pixels[2] == (UNDER ^ 0x00FFFFFF) &&
                    pixels[3] == UNDER && pixels[4] == UNDER);

    show_pointer(&screen, and_mask, colours, 3, 1);
    host_expect("a pointer cut at the screen's corner",
                pixels[7] == 0 && pixels[6] == UNDER && pixels[3] == UNDER);

    show_pointer(&screen, and_mask, colours, -1, 0);
    host_expect("a pointer left of the screen draws its part on it",
                pixels[0] == 0x00FFFFFF && pixels[1] == (UNDER ^ 0x00FFFFFF) &&
                    pixels[2] == UNDER && pixels[5] == UNDER);
}

/* ---- any rectangle, by its definition ----------------------------------------- */

/* Wider than two of the strips a row of words goes in, and a part of a third. */
#define ANY_WIDTH 149U
#define ANY_HEIGHT 7U
#define ANY_ROUNDS 1500
/* The most a row of the screen has past its pixels. */
#define ANY_GAP 12U

static uint8_t any_pixels[(ANY_WIDTH * 4U + ANY_GAP) * ANY_HEIGHT];
static uint8_t any_before[sizeof(any_pixels)];
static uint32_t any_desktop[ANY_WIDTH * ANY_HEIGHT];
static uint16_t any_words[ANY_WIDTH * ANY_HEIGHT];
static uint32_t any_seed;

static int32_t any_number(int32_t low, int32_t high)
{
    any_seed = any_seed * 1103515245U + 12345U;

    return low + (int32_t) ((any_seed >> 16) % (uint32_t) (high - low + 1));
}

static const struct
{
    uint32_t bits;
    PresentField red;
    PresentField green;
    PresentField blue;
} any_kinds[] = {
    {32, {8, 16}, {8, 8}, {8, 0}}, {32, {8, 0}, {8, 8}, {8, 16}}, {24, {8, 16}, {8, 8}, {8, 0}},
    {24, {8, 0}, {8, 8}, {8, 16}}, {16, {5, 11}, {6, 5}, {5, 0}}, {15, {5, 10}, {5, 5}, {5, 0}},
};

#define ANY_KINDS (sizeof(any_kinds) / sizeof(any_kinds[0]))

/* A screen of a kind over any_pixels, a little smaller than what is shown on it. */
static PresentScreen any_screen(uint32_t kind)
{
    return screen_of(any_pixels, ANY_WIDTH - 2U, ANY_HEIGHT - 1U,
                     ANY_WIDTH * ((any_kinds[kind].bits + 7U) / 8U), any_kinds[kind].bits,
                     any_kinds[kind].red, any_kinds[kind].green, any_kinds[kind].blue);
}

typedef struct
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
    uint32_t width;
    uint32_t height;
} AnyRect;

/* A rectangle of a source, now and then past its edges or empty. */
static AnyRect any_rect(void)
{
    return (AnyRect) {any_number(-4, (int32_t) ANY_WIDTH),
                      any_number(-3, (int32_t) ANY_HEIGHT),
                      any_number(0, (int32_t) ANY_WIDTH + 4),
                      any_number(0, (int32_t) ANY_HEIGHT + 3),
                      (uint32_t) any_number(1, (int32_t) ANY_WIDTH),
                      (uint32_t) any_number(1, (int32_t) ANY_HEIGHT)};
}

/*
 * Whether the screen holds the rectangle's pixels, each in its bytes, and
 * everything else what it held: the pixels around it and what a row has past
 * its last one. @p words is the table of a program's buffer; with none it is the desktop.
 */
static bool as_defined(const PresentScreen *screen, const AnyRect *rect, const PresentTable *words)
{
    uint32_t bytes = (screen->bits_per_pixel + 7U) / 8U;
    bool as_is = words != NULL ? screen->bits_per_pixel == 15U && words->words == PresentWords555
                               : screen->bits_per_pixel == 32U && screen->red.position == 16U;

    for (int32_t y = 0;
         y < (int32_t) (screen->height < rect->height ? screen->height : rect->height); y++) {
        for (int32_t x = 0;
             x < (int32_t) (screen->width < rect->width ? screen->width : rect->width); x++) {
            uint32_t at = (uint32_t) y * ANY_WIDTH + (uint32_t) x;
            uint8_t *stored = any_before + (uint32_t) y * screen->pitch + (uint32_t) x * bytes;
            uint32_t source = words != NULL ? any_words[at] : any_desktop[at];
            uint32_t value = as_is           ? source
                             : words != NULL ? words->value[source]
                                             : present_pack(screen, source);

            if (x < rect->left || x >= rect->right || y < rect->top || y >= rect->bottom) {
                continue;
            }
            for (uint32_t byte = 0; byte < bytes; byte++) {
                stored[byte] = (uint8_t) (value >> (8U * byte));
            }
        }
    }

    return memcmp(any_pixels, any_before, sizeof(any_pixels)) == 0;
}

/*
 * Rectangles of a desktop and of a program's words, anywhere, on each kind of
 * screen, its rows any distance apart: whatever way a row takes, each pixel is
 * the definition's. The bits a source leaves unused hold anything, and go
 * nowhere but to the same bits of a screen that stores its pixels as they are.
 */
static void test_display_present_any(void)
{
    bool desktop_shown = true;
    bool words_shown = true;

    any_seed = 5;
    for (uint32_t kind = 0; kind < ANY_KINDS; kind++) {
        PresentScreen screen = any_screen(kind);
        uint32_t bytes = screen.pitch / ANY_WIDTH;

        present_table_make(&table, &screen, kind % 2U == 0 ? PresentWords565 : PresentWords555);
        for (uint32_t round = 0; round < ANY_ROUNDS; round++) {
            AnyRect rect = any_rect();
            uint32_t gap = (uint32_t) any_number(0, (int32_t) ANY_GAP);
            PresentDesktop from = {(const uint8_t *) any_desktop, rect.width, rect.height,
                                   ANY_WIDTH * 4U};
            PresentBuffer buffer = {(const uint8_t *) any_words, rect.width, rect.height,
                                    ANY_WIDTH * 2U};

            for (uint32_t i = 0; i < ANY_WIDTH * ANY_HEIGHT; i++) {
                any_desktop[i] =
                    (uint32_t) any_number(0, 0xFFFF) << 16 | (uint32_t) any_number(0, 0xFFFF);
                any_words[i] = (uint16_t) any_number(0, 0xFFFF);
            }
            screen.pitch = ANY_WIDTH * bytes + (bytes == 3U ? gap : gap / bytes * bytes);
            memset(any_pixels, 0x5A, sizeof(any_pixels));
            memset(any_before, 0x5A, sizeof(any_before));
            present_rect(&screen, &from, rect.left, rect.top, rect.right, rect.bottom);
            desktop_shown = as_defined(&screen, &rect, NULL) && desktop_shown;
            memcpy(any_before, any_pixels, sizeof(any_before));
            rect.left += any_number(0, 3);
            present_words_rect(&screen, &table, &buffer, rect.left, rect.top, rect.right,
                               rect.bottom);
            words_shown = as_defined(&screen, &rect, &table) && words_shown;
        }
    }
    host_expect("any rectangle of the desktop, on any screen", desktop_shown);
    host_expect("any rectangle of words, on any screen", words_shown);
}

/* What a screen shows at (x, y) of the pointer's box, with @p over's windows above the buffer. */
static uint32_t defined_pointer(const PresentScreen *screen, const PresentDesktop *from,
                                const AnyRect *over, uint32_t count, const uint8_t *and_mask,
                                const uint32_t *colours, int32_t x, int32_t y)
{
    uint32_t at = (uint32_t) y * ANY_WIDTH + (uint32_t) x;
    uint32_t bit = (uint32_t) ((y - box.top) * (int32_t) PRESENT_POINTER_SIZE + (x - box.left));
    uint32_t under = table.value[any_words[at]];

    for (uint32_t i = 0; i < count; i++) {
        if (x >= over[i].left && x < over[i].right && y >= over[i].top && y < over[i].bottom &&
            x < (int32_t) from->width && y < (int32_t) from->height) {
            under = present_pack(screen, any_desktop[at]);
        }
    }
    if ((and_mask[bit / 8U] >> (7U - bit % 8U) & 1U) == 0) {
        under = 0;
    }

    return under ^ present_pack(screen, colours[bit]);
}

/*
 * A program's pointer anywhere, over its buffer and up to two windows above
 * it, on each kind of screen: the box shows what the definition says, and
 * nothing outside it or past the buffer is written.
 */
static void test_display_present_any_pointer(void)
{
    uint8_t and_mask[PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE / 8];
    uint32_t colours[PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE];
    bool shown = true;

    for (uint32_t round = 0; round < ANY_ROUNDS; round++) {
        PresentScreen screen = any_screen(round * ANY_KINDS / ANY_ROUNDS);
        uint32_t bytes = screen.pitch / ANY_WIDTH;
        AnyRect over[2] = {any_rect(), any_rect()};
        uint32_t count = (uint32_t) any_number(0, 2);
        PresentDesktop from = {(const uint8_t *) any_desktop, over[0].width, over[0].height,
                               ANY_WIDTH * 4U};
        PresentBuffer buffer = {(const uint8_t *) any_words, over[1].width, over[1].height,
                                ANY_WIDTH * 2U};
        int32_t size = (int32_t) PRESENT_POINTER_SIZE;

        if (round % 50U == 0) {
            present_table_make(&table, &screen,
                               any_number(0, 1) == 0 ? PresentWords565 : PresentWords555);
            for (uint32_t i = 0; i < ANY_WIDTH * ANY_HEIGHT; i++) {
                any_desktop[i] =
                    (uint32_t) any_number(0, 0xFFFF) << 8 ^ (uint32_t) any_number(0, 0xFFFF);
                any_words[i] = (uint16_t) any_number(0, 0xFFFF);
            }
        }
        for (uint32_t i = 0; i < PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE; i++) {
            colours[i] =
                any_number(0, 2) == 0 ? 0 : (uint32_t) any_number(0, 0xFFFF) * 0x101U & 0xFFFFFFU;
            and_mask[i / 8U] = (uint8_t) any_number(0, 0xFF);
        }
        memset(any_pixels, 0x5A, sizeof(any_pixels));
        memset(any_before, 0x5A, sizeof(any_before));
        present_box_words(&box, &table, &buffer, any_number(-size - 2, (int32_t) ANY_WIDTH + 2),
                          any_number(-size - 2, (int32_t) ANY_HEIGHT + 2));
        for (uint32_t i = 0; i < count; i++) {
            present_box_desktop(&box, &screen, &from, over[i].left, over[i].top, over[i].right,
                                over[i].bottom);
        }
        present_box_pointer(&box, &screen, and_mask, colours);
        present_box(&screen, &buffer, &box);
        for (int32_t y = 0; y < (int32_t) screen.height && y < (int32_t) buffer.height; y++) {
            for (int32_t x = 0; x < (int32_t) screen.width && x < (int32_t) buffer.width; x++) {
                if (x < box.left || x >= box.left + size || y < box.top || y >= box.top + size) {
                    continue;
                }

                uint32_t value =
                    defined_pointer(&screen, &from, over, count, and_mask, colours, x, y);

                for (uint32_t byte = 0; byte < bytes; byte++) {
                    any_before[(uint32_t) y * screen.pitch + (uint32_t) x * bytes + byte] =
                        (uint8_t) (value >> (8U * byte));
                }
            }
        }
        shown = memcmp(any_pixels, any_before, sizeof(any_pixels)) == 0 && shown;
    }
    host_expect("any pointer, over a buffer and the windows above it", shown);
}

void test_display_present(void)
{
    test_display_present_formats();
    test_display_present_cuts();
    test_display_present_words();
    test_display_present_changed();
    test_display_present_indexes();
    test_display_present_pointer();
    test_display_present_any();
    test_display_present_any_pointer();
}
