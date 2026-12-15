/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The console window's font list as Windows 95's (D2): Auto, then fourteen
 * cells in the order of their names, the same for a DOS program's window
 * and a console program's. And the rules that size a window by it, and by
 * which Auto takes a cell: pure, held on the host.
 */

#ifndef FONT_LIST_H
#define FONT_LIST_H

#include <stdbool.h>
#include <stdint.h>

/* The list's first item, which is no cell. */
#define FONT_LIST_AUTO 0

/* An item's text with its terminator, at most. */
#define FONT_LIST_TEXT_SIZE 16

typedef struct
{
    int32_t width;
    int32_t height;
} FontListSize;

/* One cell of the list. */
typedef struct
{
    uint8_t width;
    uint8_t height;
    /* Windows 95 draws the cell in a TrueType face, and its list marks it. */
    bool truetype;
    /* The list item's data, Windows 95's. */
    uint32_t data;
} FontListCell;

/* What a window is made of besides its cells, in pixels. */
typedef struct
{
    /* The text, in cells. */
    int32_t columns;
    int32_t rows;
    /* What the frame, the text's edge and the band add to the text. */
    FontListSize around;
    /* What a vertical scroll bar takes of the width, and a horizontal one of the height. */
    FontListSize bars;
} FontListFrame;

/**
 * @brief How many items the list holds, Auto among them
 */
int font_list_count(void);

/**
 * @brief An item's cell: none for Auto, or for an item the list lacks
 */
const FontListCell *font_list_cell(int item);

/**
 * @brief An item's data, Windows 95's
 */
uint32_t font_list_data(int item);

/**
 * @brief An item's text, as Windows 95's list holds it: its fields under tabs, a
 *        number two characters wide
 */
void font_list_text(int item, char text[FONT_LIST_TEXT_SIZE]);

/**
 * @brief The window of a text drawn in @p cell: the text with what is around it, cut to
 *        @p room, a direction that is cut taking a scroll bar's room from the other
 */
FontListSize font_list_window(const FontListCell *cell, const FontListFrame *frame,
                              FontListSize room);

/**
 * @brief The item Auto takes for a window of @p room: the last cell whose window fits it
 *        whole, the first cell when none does
 */
int font_list_auto(const FontListFrame *frame, FontListSize room);

/**
 * @brief The room Auto chooses in when a window is made, from the height the window
 *        system gave the new window
 */
FontListSize font_list_start_room(int32_t default_height);

#endif /* FONT_LIST_H */
