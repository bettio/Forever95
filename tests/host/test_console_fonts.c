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

/* The largest window on Explorer's work area of 640 by 452 (D2). */
static const FontListSize largest = {652, 464};

static bool is(FontListSize size, int32_t width, int32_t height)
{
    return size.width == width && size.height == height;
}

/* Windows 95's list, read from its combo box (D2, w3.LOG's F0). */
static void test_items(void)
{
    static const struct
    {
        const char *text;
        uint32_t data;
    } items[] = {
        {"\001Auto", 0x0000FFFE},    {"\t 4\tx\t 6", 0x00000008}, {"\t 5\tx\t12", 0x00000010},
        {"\t 6\tx\t 8", 0x00000018}, {"\t 6\tx\t12", 0x000D0048}, {"\t 7\tx\t12", 0x00000020},
        {"\t 7\tx\t14", 0x000E0050}, {"\t 7\tx\t15", 0x000F0058}, {"\t 8\tx\t 8", 0x00000038},
        {"\t 8\tx\t12", 0x00000000}, {"\t 8\tx\t16", 0x00100060}, {"\t10\tx\t18", 0x00000028},
        {"\t10\tx\t20", 0x00140070}, {"\t12\tx\t16", 0x00000030}, {"\t12\tx\t22", 0x00160078},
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
    host_expect("6 x 12 is marked TrueType", font_list_cell(4)->truetype);
    host_expect("6 x 8 is not", !font_list_cell(3)->truetype);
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
    host_expect("6 x 8 without its toolbar (V09)",
                is(font_list_window(font_list_cell(3), &bare, largest), 492, 231));
    host_expect("6 x 12 asked 400 by 200 keeps it (FXS)",
                is(font_list_window(font_list_cell(4), &with_band, asked), 400, 200));
    host_expect("4 x 6 asked 400 by 200 is a scroll bar wider than its text (FS1)",
                is(font_list_window(font_list_cell(1), &with_band, asked), 348, 200));
}

void test_console_fonts(void)
{
    test_items();
    test_windows();
}
