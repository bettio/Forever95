/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The cell the console's text is drawn in, and its glyphs. The font list
 * (font_list.c) names the cells; each is drawn from a table of this
 * program's own glyphs (tools/console_font.py). STAND-IN: so are the six
 * cells Windows 95 draws in a TrueType face, until TrueType.
 *
 * What the list was last told is either a cell, and the text is drawn in
 * it, or Auto, and then the window's size says which cell (view.c).
 */

#include "console_glyphs.h"
#include "view.h"

/* A cell's glyphs, found by the cell's size. */
static const ViewFace faces[] = {
    {4, 6, console_glyphs_4x6},     {5, 12, console_glyphs_5x12},   {6, 8, console_glyphs_6x8},
    {6, 12, console_glyphs_6x12},   {7, 12, console_glyphs_7x12},   {7, 14, console_glyphs_7x14},
    {7, 15, console_glyphs_7x15},   {8, 8, console_glyphs_8x8},     {8, 12, console_glyphs_8x12},
    {8, 16, console_glyphs_8x16},   {10, 18, console_glyphs_10x18}, {10, 20, console_glyphs_10x20},
    {12, 16, console_glyphs_12x16}, {12, 22, console_glyphs_12x22},
};

/* The cell a window is in until its start takes one: 6 x 12 (Q57CON, K01). */
#define START_ITEM 4

static int chosen = FONT_LIST_AUTO;
static int drawn = START_ITEM;

const ViewFace *fonts_face(void)
{
    const FontListCell *cell = font_list_cell(drawn);
    unsigned int index;

    for (index = 0; index < sizeof(faces) / sizeof(faces[0]); index++) {
        if (faces[index].width == cell->width && faces[index].height == cell->height) {
            return &faces[index];
        }
    }

    return &faces[START_ITEM - 1];
}

int fonts_chosen(void)
{
    return chosen;
}

int fonts_drawn(void)
{
    return drawn;
}

BOOL fonts_draw_in(int item)
{
    if (font_list_cell(item) == 0 || item == drawn) {
        return FALSE;
    }
    drawn = item;

    return TRUE;
}

/* Auto keeps the cell the text is in until the window is next sized. */
BOOL fonts_choose(int item)
{
    if (item < 0 || item >= font_list_count()) {
        return FALSE;
    }
    chosen = item;
    if (font_list_cell(item) == 0) {
        return FALSE;
    }
    drawn = item;

    return TRUE;
}
