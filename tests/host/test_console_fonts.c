/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "font_list.h"

/* A window of 80 by 25 cells with its toolbar, and one without (D2: 12 by 59 around, or 31). */
static const FontListFrame with_band = {80, 25, {12, 59}, {16, 16}};
static const FontListFrame bare = {80, 25, {12, 31}, {16, 16}};
/* Bars of two sizes, to tell them apart: the one down the side 16 wide, the one below 18 high. */
static const FontListFrame odd_bars = {80, 25, {12, 59}, {16, 18}};

/* The largest window on Explorer's work area of 640 by 452 (D2). */
static const FontListSize largest = {652, 464};

static bool is(FontListSize size, int32_t width, int32_t height)
{
    return size.width == width && size.height == height;
}

/* Windows 95's list, read from its combo box (D2, w3.LOG's F0). */
static void test_items(void)
{
    /* The six sizes the list marks TrueType are the ones whose data has a high word. */
    static const struct
    {
        const char *text;
        uint32_t data;
        bool truetype;
    } items[] = {
        {"\001Auto", 0x0000FFFE, false},    {"\t 4\tx\t 6", 0x00000008, false},
        {"\t 5\tx\t12", 0x00000010, false}, {"\t 6\tx\t 8", 0x00000018, false},
        {"\t 6\tx\t12", 0x000D0048, true},  {"\t 7\tx\t12", 0x00000020, false},
        {"\t 7\tx\t14", 0x000E0050, true},  {"\t 7\tx\t15", 0x000F0058, true},
        {"\t 8\tx\t 8", 0x00000038, false}, {"\t 8\tx\t12", 0x00000000, false},
        {"\t 8\tx\t16", 0x00100060, true},  {"\t10\tx\t18", 0x00000028, false},
        {"\t10\tx\t20", 0x00140070, true},  {"\t12\tx\t16", 0x00000030, false},
        {"\t12\tx\t22", 0x00160078, true},
    };
    int item;

    host_expect_u32("fifteen items", (uint32_t) font_list_count(), 15);
    for (item = 0; item < 15; item++) {
        char text[FONT_LIST_TEXT_SIZE];

        font_list_text(item, text);
        host_expect_string("an item's text", text, items[item].text);
        host_expect_u32("an item's data", font_list_data(item), items[item].data);
    }
    host_expect("Auto is no cell", font_list_cell(FONT_LIST_AUTO) == 0);
    host_expect("nor is an item past the last", font_list_cell(15) == 0 && font_list_cell(-1) == 0);
    for (item = 1; item < 15; item++) {
        host_expect("a cell's TrueType mark",
                    font_list_cell(item)->truetype == items[item].truetype);
    }
}

/* Each cell's window on the taskbar's work area (D2, FP01 to FP14). */
static void test_windows(void)
{
    static const FontListSize windows[] = {
        {332, 209}, {412, 359}, {492, 259}, {492, 359}, {572, 359}, {572, 409}, {572, 434},
        {652, 259}, {652, 359}, {652, 459}, {652, 464}, {652, 464}, {652, 464}, {652, 464},
    };
    static const FontListSize asked = {400, 200};
    int item;

    for (item = 1; item < 15; item++) {
        FontListSize size = font_list_window(font_list_cell(item), &with_band, largest);

        host_expect_u32("a cell's window, across", (uint32_t) size.width,
                        (uint32_t) windows[item - 1].width);
        host_expect_u32("a cell's window, down", (uint32_t) size.height,
                        (uint32_t) windows[item - 1].height);
    }
    /* 12 x 16's text makes 459 down: cut across, the window is a scroll bar higher, then cut. */
    host_expect(
        "the bar's room is a cut too",
        is(font_list_window(font_list_cell(13), &with_band, (FontListSize) {652, 470}), 652, 470));
    /*
     * The rule's own sums, where no window was measured: a bar's room is the
     * bar of the other direction, and a text that just fits is not cut.
     */
    host_expect(
        "with the room, a window cut across is the bar below it higher",
        is(font_list_window(font_list_cell(13), &odd_bars, (FontListSize) {652, 600}), 652, 477));
    host_expect("and one cut down the bar beside it wider",
                is(font_list_window(font_list_cell(1), &odd_bars, asked), 348, 200));
    host_expect(
        "a window just as high as its text has no bar",
        is(font_list_window(font_list_cell(3), &with_band, (FontListSize) {600, 259}), 492, 259));
    host_expect("6 x 8 without its toolbar (V09)",
                is(font_list_window(font_list_cell(3), &bare, largest), 492, 231));
    host_expect("6 x 12 asked 400 by 200 keeps it (FXS)",
                is(font_list_window(font_list_cell(4), &with_band, asked), 400, 200));
    host_expect("4 x 6 asked 400 by 200 is a scroll bar wider than its text (FS1)",
                is(font_list_window(font_list_cell(1), &with_band, asked), 348, 200));
}

/* What Auto took in windows asked a size (D2, FS1 to FS3 and FR). */
static void test_auto(void)
{
    host_expect_u32("400 by 200 holds no text: the first cell",
                    (uint32_t) font_list_auto(&with_band, (FontListSize) {400, 200}), 1);
    host_expect_u32("600 by 400: 7 x 12",
                    (uint32_t) font_list_auto(&with_band, (FontListSize) {600, 400}), 5);
    host_expect_u32("492 by 259: 6 x 8",
                    (uint32_t) font_list_auto(&with_band, (FontListSize) {492, 259}), 3);
    host_expect_u32("652 by 464: 8 x 16", (uint32_t) font_list_auto(&with_band, largest), 10);
    host_expect_u32("a pixel under 6 x 8's window: 4 x 6",
                    (uint32_t) font_list_auto(&with_band, (FontListSize) {491, 259}), 1);
    host_expect_u32("a window that holds the last cell's text takes it",
                    (uint32_t) font_list_auto(&with_band, (FontListSize) {972, 609}), 14);
    host_expect_u32("without the toolbar a window of 492 by 331 holds 6 x 12",
                    (uint32_t) font_list_auto(&bare, (FontListSize) {492, 331}), 4);
}

/*
 * The cell a window starts in, by the height the window system made it
 * (D2's scan of work areas: the height made is the default one and 28).
 */
static void test_start(void)
{
    static const struct
    {
        int32_t default_height;
        int32_t made;
        int item;
    } starts[] = {
        /* Work areas 480, 472 and 465 high: 6 x 12. */
        {342, 370, 4},
        {336, 364, 4},
        {331, 359, 4},
        /* 464, the taskbar's 452, and 344: 6 x 8. */
        {330, 358, 3},
        {321, 349, 3},
        {240, 268, 3},
        {239, 268, 3},
        /* A work area 232 high would make a window of 156: taken as 240. */
        {156, 268, 3},
    };
    unsigned int index;

    for (index = 0; index < sizeof(starts) / sizeof(starts[0]); index++) {
        FontListSize room = font_list_start_room(starts[index].default_height);

        host_expect_u32("a new window is 492 wide", (uint32_t) room.width, 492);
        host_expect_u32("and 28 higher than the default", (uint32_t) room.height,
                        (uint32_t) starts[index].made);
        host_expect_u32("the cell it starts in", (uint32_t) font_list_auto(&with_band, room),
                        (uint32_t) starts[index].item);
    }
}

void test_console_fonts(void)
{
    test_items();
    test_windows();
    test_auto();
    test_start();
}
