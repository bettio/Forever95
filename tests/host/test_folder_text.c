/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "folder_text.h"

/* The status bar's sizes (SHOTSW6:161-183; pictures W45, W46; R11 C1 §5). */
static void test_sizes(void)
{
    char text[FOLDER_TEXT_SIZE];

    folder_text_size(330, 0, text);
    host_expect_string("under 1000, bytes", text, "330 bytes");
    folder_text_size(0, 0, text);
    host_expect_string("nothing at all", text, "0 bytes");
    folder_text_size(1000, 0, text);
    host_expect_string("1000 is 0.97KB, three digits truncated", text, "0.97KB");
    folder_text_size(1023, 0, text);
    host_expect_string("1023", text, "0.99KB");
    folder_text_size(1025, 0, text);
    host_expect_string("1025", text, "1.00KB");
    folder_text_size(1110, 0, text);
    host_expect_string("1110 (pix W46)", text, "1.08KB");
    folder_text_size(10239, 0, text);
    host_expect_string("10,239", text, "9.99KB");
    folder_text_size(10240, 0, text);
    host_expect_string("10,240", text, "10.0KB");
    folder_text_size(1048576, 0, text);
    host_expect_string("a mebibyte", text, "1.00MB");
    folder_text_size(1272127, 0, text);
    host_expect_string("SIZES with its hidden file", text, "1.21MB");
    folder_text_size(1072127, 0, text);
    host_expect_string("SIZES selected", text, "1.02MB");
    /* My Computer's 4,184,732 KB and 3,742,180 KB (SHOTSW6:freeex). */
    folder_text_size(4184732U << 10, 4184732U >> 22, text);
    host_expect_string("the reference's C: in all", text, "3.99GB");
    folder_text_size(3742180U << 10, 3742180U >> 22, text);
    host_expect_string("and free", text, "3.56GB");
}

/* Details' Size column (SHOTSW6:137-157; pix W25). */
static void test_kilobytes(void)
{
    char text[FOLDER_TEXT_SIZE];

    folder_text_kilobytes(0, 0, text);
    host_expect_string("an empty file", text, "0KB");
    folder_text_kilobytes(1023, 0, text);
    host_expect_string("1023 rounds up", text, "1KB");
    folder_text_kilobytes(1024, 0, text);
    host_expect_string("1024", text, "1KB");
    folder_text_kilobytes(1025, 0, text);
    host_expect_string("1025", text, "2KB");
    folder_text_kilobytes(1048576, 0, text);
    host_expect_string("a mebibyte, with its separator", text, "1,024KB");
    folder_text_kilobytes(1048576U * 1100, 0, text);
    host_expect_string("two separators", text, "1,126,400KB");
}

/* Details' Modified column (SHOTSW4:143-147; SHOTSW13:190). */
static void test_dates(void)
{
    char text[FOLDER_TEXT_SIZE];

    folder_text_date(1996, 8, 24, 10, 30, text);
    host_expect_string("a morning", text, "8/24/96 10:30 AM");
    folder_text_date(2026, 11, 25, 12, 40, text);
    host_expect_string("just after noon", text, "11/25/26 12:40 PM");
    folder_text_date(2026, 11, 19, 9, 1, text);
    host_expect_string("one hour digit", text, "11/19/26 9:01 AM");
    folder_text_date(2000, 1, 2, 0, 5, text);
    host_expect_string("midnight's hour is 12, year 00", text, "1/2/00 12:05 AM");
}

/* The status bar's first part (SHOTSW6:75-77, 184-187). */
static void test_objects(void)
{
    char text[FOLDER_TEXT_SIZE];

    folder_text_objects(6, 1, false, text);
    host_expect_string("with a hidden file", text, "6 object(s) (plus 1 hidden)");
    folder_text_objects(14, 0, false, text);
    host_expect_string("none hidden", text, "14 object(s)");
    folder_text_objects(6, 1, true, text);
    host_expect_string("selected", text, "6 object(s) selected");
}

/* SHOTSV4's twelve folders and V5's (R11:2109-2121). */
static void test_first_size(void)
{
    static const struct
    {
        uint32_t items;
        int32_t width;
        int32_t height;
    } measured[] = {{0, 210, 201},  {2, 210, 201},  {3, 210, 219},  {4, 210, 219},
                    {5, 265, 219},  {6, 265, 219},  {7, 265, 294},  {10, 340, 294},
                    {13, 340, 340}, {17, 415, 340}, {26, 424, 340}, {40, 424, 340}};

    for (uint32_t index = 0; index < sizeof(measured) / sizeof(measured[0]); index++) {
        int32_t width = 0;
        int32_t height = 0;

        folder_text_first_size(measured[index].items, &width, &height);
        host_expect("a folder's first window",
                    width == measured[index].width && height == measured[index].height);
    }
}

static void test_help(void)
{
    /* Every row of the bar's menus has a line, and anything else has none. */
    static const uint32_t rows[] = {28688, 28689, 28690, 28691, 28696, 28697, 28698, 28699, 28700,
                                    28705, 28706, 28713, 28714, 28715, 28716, 28721, 28722, 28737,
                                    29232, 30793, 30794, 40993, 41058, 41059, 41060, 41061, 41218};

    for (uint32_t index = 0; index < sizeof(rows) / sizeof(rows[0]); index++) {
        host_expect("a bar menu's row has a line", folder_text_help(rows[index])[0] != '\0');
    }
    host_expect_string("no command", folder_text_help(0), "");
    host_expect_string("a document's Open, the item's", folder_text_help(30787), "");
    host_expect_string("a separator's id", folder_text_help(65535), "");
    host_expect_string("Close", folder_text_help(40993), "Closes the window.");
}

static void test_hidden(void)
{
    host_expect("a file with the hidden attribute", folder_text_hidden("README", 0x22U));
    host_expect("a system type, whatever its case",
                folder_text_hidden("CONFIG.SYS", 0x20U) && folder_text_hidden("x.Dll", 0x20U) &&
                    folder_text_hidden("a.vxd", 0x20U) && folder_text_hidden("b.386", 0x20U) &&
                    folder_text_hidden("c.drv", 0x20U));
    host_expect("other types, a longer one and none shown",
                !folder_text_hidden("Config.win", 0x20U) && !folder_text_hidden("a.drvx", 0x20U) &&
                    !folder_text_hidden("sys", 0x20U) && !folder_text_hidden("a.sy", 0x20U));
    host_expect("a folder only by its attribute",
                !folder_text_hidden("Sub.dll", 0x10U) && folder_text_hidden("Sub", 0x12U));
}

void test_folder_text(void)
{
    test_sizes();
    test_kilobytes();
    test_dates();
    test_objects();
    test_first_size();
    test_help();
    test_hidden();
}
