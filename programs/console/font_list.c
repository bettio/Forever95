/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "font_list.h"

#define AUTO_TEXT "\001Auto"
#define AUTO_DATA 0x0000FFFEUL

static const FontListCell cells[] = {
    {4, 6, false, 0x00000008UL},   {5, 12, false, 0x00000010UL},  {6, 8, false, 0x00000018UL},
    {6, 12, true, 0x000D0048UL},   {7, 12, false, 0x00000020UL},  {7, 14, true, 0x000E0050UL},
    {7, 15, true, 0x000F0058UL},   {8, 8, false, 0x00000038UL},   {8, 12, false, 0x00000000UL},
    {8, 16, true, 0x00100060UL},   {10, 18, false, 0x00000028UL}, {10, 20, true, 0x00140070UL},
    {12, 16, false, 0x00000030UL}, {12, 22, true, 0x00160078UL},
};

#define CELL_COUNT ((int) (sizeof(cells) / sizeof(cells[0])))

int font_list_count(void)
{
    return 1 + CELL_COUNT;
}

const FontListCell *font_list_cell(int item)
{
    return item >= 1 && item <= CELL_COUNT ? &cells[item - 1] : 0;
}

uint32_t font_list_data(int item)
{
    const FontListCell *cell = font_list_cell(item);

    return cell != 0 ? cell->data : AUTO_DATA;
}

/* A number of one or two digits, two characters wide. */
static char *put_number(char *out, int number)
{
    *out++ = number >= 10 ? (char) ('0' + number / 10) : ' ';
    *out++ = (char) ('0' + number % 10);

    return out;
}

void font_list_text(int item, char text[FONT_LIST_TEXT_SIZE])
{
    const FontListCell *cell = font_list_cell(item);

    if (cell == 0) {
        const char *from = AUTO_TEXT;

        while ((*text++ = *from++) != '\0') {
        }
        return;
    }
    *text++ = '\t';
    text = put_number(text, cell->width);
    *text++ = '\t';
    *text++ = 'x';
    *text++ = '\t';
    text = put_number(text, cell->height);
    *text = '\0';
}

/* The window that holds a cell's text whole. */
static FontListSize whole(const FontListCell *cell, const FontListFrame *frame)
{
    FontListSize size = {frame->columns * cell->width + frame->around.width,
                         frame->rows * cell->height + frame->around.height};

    return size;
}

/*
 * Windows 95 gives a window that cuts its text scroll bars, and a bar takes
 * its room from the other direction: a window cut in width is higher by a
 * bar where it has the room, and one cut in height wider (D2: 12 x 16's
 * window on a work area of 640 by 452 is 464 high, where its text makes 459;
 * 4 x 6's asked 400 by 200 is 348 wide, where its text makes 332).
 */
FontListSize font_list_window(const FontListCell *cell, const FontListFrame *frame,
                              FontListSize room)
{
    FontListSize text = whole(cell, frame);
    FontListSize size = text;

    if (text.width > room.width) {
        size.height += frame->bars.height;
    }
    if (text.height > room.height) {
        size.width += frame->bars.width;
    }
    if (size.width > room.width) {
        size.width = room.width;
    }
    if (size.height > room.height) {
        size.height = room.height;
    }

    return size;
}
