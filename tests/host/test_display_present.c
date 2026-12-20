/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The display driver's presenting (ADR-403): the desktop's 32-bit pixels as
 * each kind of screen stores them, a rectangle cut to what both have, and the
 * screen past the desktop cleared; and an exclusive program's 16-bit words, each
 * field moved up as a card shows a 16-bit mode (M4).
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

/* A pointer's picture: its top left pixel black, the next white, the next inverting, the rest left.
 */
static void test_display_present_pointer(void)
{
    uint32_t pixels[4 * 2];
    uint8_t and_mask[PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE / 8];
    uint32_t colours[PRESENT_POINTER_SIZE * PRESENT_POINTER_SIZE];
    PresentScreen screen = screen_of((uint8_t *) pixels, 4, 2, 16, 32, (PresentField) {8, 16},
                                     (PresentField) {8, 8}, (PresentField) {8, 0});

    memset(and_mask, 0xFF, sizeof(and_mask));
    memset(colours, 0, sizeof(colours));
    and_mask[0] = 0x3F;
    colours[1] = 0x00FFFFFF;
    colours[2] = 0x00FFFFFF;
    for (uint32_t i = 0; i < 8; i++) {
        pixels[i] = 0x00123456;
    }
    present_pointer(&screen, and_mask, colours, 0, 0);
    host_expect("a pointer's black, white, inverted and clear pixels",
                pixels[0] == 0 && pixels[1] == 0x00FFFFFF && pixels[2] == 0x00EDCBA9 &&
                    pixels[3] == 0x00123456 && pixels[4] == 0x00123456);

    present_pointer(&screen, and_mask, colours, 3, 1);
    host_expect("a pointer cut at the screen's corner",
                pixels[7] == 0 && pixels[6] == 0x00123456 && pixels[3] == 0x00123456);

    present_pointer(&screen, and_mask, colours, -1, 0);
    host_expect("a pointer left of the screen draws its part on it",
                pixels[0] == 0x00FFFFFF && pixels[1] == 0 && pixels[2] == 0x00EDCBA9 &&
                    pixels[5] == 0x00123456);
}

void test_display_present(void)
{
    test_display_present_formats();
    test_display_present_cuts();
    test_display_present_words();
    test_display_present_changed();
    test_display_present_pointer();
}
