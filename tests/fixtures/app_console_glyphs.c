/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console glyph program: shown with its window, it writes a line, every
 * byte's glyph in a block of 32 by 8, each colour on each background, and a
 * box whose double lines meet a single one, puts the cursor on the last
 * row, and waits to read, so that the window its console is drawn in can be
 * held still and looked at. Given a number, it first chooses that item of
 * the window's font list, so that the same is drawn in another cell; given
 * the number past the list's last item, it brings the list down instead and
 * leaves it so.
 */

#include "app_console_pick.h"
#include "app_support.h"

typedef struct
{
    short X;
    short Y;
} COORD;

typedef struct
{
    short Left;
    short Top;
    short Right;
    short Bottom;
} SMALL_RECT;

typedef struct
{
    char AsciiChar;
    char pad;
    unsigned short Attributes;
} CHAR_INFO;

__declspec(dllimport) int __stdcall WriteConsoleOutputA(void *hConsoleOutput,
                                                       const CHAR_INFO *lpBuffer,
                                                       COORD dwBufferSize, COORD dwBufferCoord,
                                                       SMALL_RECT *lpWriteRegion);
__declspec(dllimport) int __stdcall WriteConsoleOutputCharacterA(void *hConsoleOutput,
                                                                const char *lpCharacter,
                                                                unsigned long nLength,
                                                                COORD dwWriteCoord,
                                                                unsigned long *lpWritten);
__declspec(dllimport) int __stdcall SetConsoleCursorPosition(void *hConsoleOutput,
                                                            COORD dwCursorPosition);
__declspec(dllimport) int __stdcall ReadConsoleA(void *hConsoleInput, void *lpBuffer,
                                                unsigned long nNumberOfCharsToRead,
                                                unsigned long *lpNumberOfCharsRead,
                                                void *lpReserved);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);

#define GLYPH_COLUMNS 32
#define GLYPH_ROWS 8
#define SWATCH_LEFT 40

/* Read nothing, which no one types: the program is left waiting. */
#define EXIT_READ 1U
/* The font list's item could not be chosen. */
#define EXIT_NOT_CHOSEN 2U

/* The font list's items; the number after the last asks for the list down. */
#define LIST_ITEMS 15

/* The console's title, the program's name as it is booted. */
#define WINDOW_TITLE "APP"

/* The screen's far corner, where the pointer is left out of the picture's way. */
#define CORNER_X 639
#define CORNER_Y 479

void mainCRTStartup(void);

static CHAR_INFO glyphs[GLYPH_ROWS * GLYPH_COLUMNS];
static CHAR_INFO swatches[16 * 32];

static void write_block(void *out, const CHAR_INFO *cells, short columns, short rows, short left,
                        short top)
{
    COORD size;
    COORD origin = {0, 0};
    SMALL_RECT region;

    size.X = columns;
    size.Y = rows;
    region.Left = left;
    region.Top = top;
    region.Right = (short) (left + columns - 1);
    region.Bottom = (short) (top + rows - 1);
    WriteConsoleOutputA(out, cells, size, origin, &region);
}

static void write_at(void *out, const char *text, unsigned long length, short x, short y)
{
    COORD at;
    unsigned long written;

    at.X = x;
    at.Y = y;
    WriteConsoleOutputCharacterA(out, text, length, at, &written);
}

/* The number the command line ends with, or -1 when it ends with none. */
static int item_asked(void)
{
    const char *line = GetCommandLineA();
    unsigned long end = app_strlen(line);
    unsigned long start = end;
    int item = 0;

    while (start > 0 && line[start - 1] >= '0' && line[start - 1] <= '9') {
        start--;
    }
    if (start == end || start == 0 || line[start - 1] != ' ') {
        return -1;
    }
    for (; start < end; start++) {
        item = 10 * item + (line[start] - '0');
    }

    return item;
}

static int choose(int item)
{
    void *window = console_pick_window(WINDOW_TITLE);
    void *list = window != 0 ? console_pick_list(window) : 0;
    int done = list != 0 && (item == LIST_ITEMS ? console_pick_drop(window, list)
                                                 : console_pick_item(window, list, item));

    SetCursorPos(CORNER_X, CORNER_Y);

    return done;
}

void mainCRTStartup(void)
{
    static const char hex[] = "0123456789ABCDEF";
    static const char top[] = "\xC9\xCD\xCD\xCD\xD1\xCD\xCD\xCD\xBB";
    static const char middle[] = "\xBA A \xB3 B \xBA";
    static const char bottom[] = "\xC8\xCD\xCD\xCD\xCF\xCD\xCD\xCD\xBC";
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    unsigned long count;
    char line[4];
    COORD cursor;
    int item = item_asked();
    int index;

    if (item >= 0 && !choose(item)) {
        ExitProcess(EXIT_NOT_CHOSEN);
    }
    app_write_text(out, "Forever95 console glyphs\r\n\tand a tab\r\n");

    for (index = 0; index < GLYPH_ROWS * GLYPH_COLUMNS; index++) {
        glyphs[index].AsciiChar = (char) index;
        glyphs[index].Attributes = 0x07;
    }
    write_block(out, glyphs, GLYPH_COLUMNS, GLYPH_ROWS, 0, 3);

    /* Each colour on each background: its digit, then a half block of it. */
    for (index = 0; index < 16 * 16; index++) {
        unsigned short attribute = (unsigned short) (((index / 16) << 4) | (index % 16));

        swatches[2 * index].AsciiChar = hex[index % 16];
        swatches[2 * index].Attributes = attribute;
        swatches[2 * index + 1].AsciiChar = (char) 0xDD;
        swatches[2 * index + 1].Attributes = attribute;
    }
    write_block(out, swatches, 32, 16, SWATCH_LEFT, 3);

    write_at(out, top, sizeof(top) - 1, 0, 13);
    write_at(out, middle, sizeof(middle) - 1, 0, 14);
    write_at(out, bottom, sizeof(bottom) - 1, 0, 15);

    cursor.X = 0;
    cursor.Y = 23;
    SetConsoleCursorPosition(out, cursor);

    ReadConsoleA(GetStdHandle(STD_INPUT_HANDLE), line, sizeof(line), &count, 0);
    ExitProcess(EXIT_READ);
}
