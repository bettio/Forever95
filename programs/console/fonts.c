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
 * The console window's font list, as Windows 95's (D2): Auto, then fourteen
 * cells in the order of their names, the same for a DOS program's window
 * and a console program's. An item's text is Windows 95's, its fields under
 * tabs and a size's numbers two characters wide, and so is its data.
 *
 * Every cell is drawn from a table of this program's own glyphs
 * (tools/console_font.py). STAND-IN: so are the six cells Windows 95 draws
 * in a TrueType face, until TrueType.
 */

#include "console_glyphs.h"
#include "view.h"

#define AUTO_TEXT "\001Auto"
#define AUTO_DATA 0x0000FFFEUL

static const ViewFace faces[] = {
    {4, 6, FALSE, 0x00000008UL, console_glyphs_4x6},
    {5, 12, FALSE, 0x00000010UL, console_glyphs_5x12},
    {6, 8, FALSE, 0x00000018UL, console_glyphs_6x8},
    {6, 12, TRUE, 0x000D0048UL, console_glyphs_6x12},
    {7, 12, FALSE, 0x00000020UL, console_glyphs_7x12},
    {7, 14, TRUE, 0x000E0050UL, console_glyphs_7x14},
    {7, 15, TRUE, 0x000F0058UL, console_glyphs_7x15},
    {8, 8, FALSE, 0x00000038UL, console_glyphs_8x8},
    {8, 12, FALSE, 0x00000000UL, console_glyphs_8x12},
    {8, 16, TRUE, 0x00100060UL, console_glyphs_8x16},
    {10, 18, FALSE, 0x00000028UL, console_glyphs_10x18},
    {10, 20, TRUE, 0x00140070UL, console_glyphs_10x20},
    {12, 16, FALSE, 0x00000030UL, console_glyphs_12x16},
    {12, 22, TRUE, 0x00160078UL, console_glyphs_12x22},
};

#define FACE_COUNT ((int) (sizeof(faces) / sizeof(faces[0])))

/* The cell a window starts in, 6 x 12 (Q57CON, K01). */
#define START_FACE 3

static const ViewFace *face = &faces[START_FACE];
static int chosen = FONTS_AUTO;

int fonts_count(void)
{
    return 1 + FACE_COUNT;
}

const ViewFace *fonts_item(int item)
{
    return item >= 1 && item <= FACE_COUNT ? &faces[item - 1] : 0;
}

DWORD fonts_item_data(int item)
{
    const ViewFace *cell = fonts_item(item);

    return cell != 0 ? cell->data : AUTO_DATA;
}

/* A number of one or two digits, two characters wide. */
static char *put_number(char *out, int number)
{
    *out++ = number >= 10 ? (char) ('0' + number / 10) : ' ';
    *out++ = (char) ('0' + number % 10);

    return out;
}

void fonts_item_text(int item, char *text)
{
    const ViewFace *cell = fonts_item(item);

    if (cell == 0) {
        lstrcpyA(text, AUTO_TEXT);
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

const ViewFace *fonts_face(void)
{
    return face;
}

int fonts_chosen(void)
{
    return chosen;
}

/* Auto keeps the cell the text is in. */
BOOL fonts_choose(int item)
{
    const ViewFace *cell = fonts_item(item);

    if (item < 0 || item >= fonts_count()) {
        return FALSE;
    }
    chosen = item;
    if (cell == 0) {
        return FALSE;
    }
    face = cell;

    return TRUE;
}
