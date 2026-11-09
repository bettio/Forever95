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
 * The console's cells and cursor, drawn as Windows 95's console window drew
 * them (K01-K04): 6x12 cells in the VGA's sixteen colours, and the cursor a
 * bar on the cell's last lines, inverted. Each row of cells is one 4-bit
 * DIB, its pixels this program's own glyphs, so no face is added to GDI's.
 * The console is read again at each paint; once it can no longer be read,
 * the window keeps what it last showed.
 */

#include "console_glyphs.h"
#include "view.h"

/* Four bits a pixel, so a cell's six pixels are three bytes. */
#define ROW_STRIDE (VIEW_TEXT_WIDTH / 2)
#define CELL_BYTES (VIEW_CELL_WIDTH / 2)

static CHAR_INFO cells[VIEW_ROWS * VIEW_COLUMNS];
static int shown_columns;
static int shown_rows;
static CONSOLE_SCREEN_BUFFER_INFO screen;
static CONSOLE_CURSOR_INFO cursor;

static BYTE row_bits[VIEW_CELL_HEIGHT * ROW_STRIDE];

/* One row of cells; colour n is attribute n's, at the VGA DAC's levels (K02). */
static const struct
{
    BITMAPINFOHEADER header;
    RGBQUAD colors[16];
} row_info = {
    {sizeof(BITMAPINFOHEADER), VIEW_TEXT_WIDTH, VIEW_CELL_HEIGHT, 1, 4, BI_RGB, 0, 0, 0, 16, 16},
    {
        {0x00, 0x00, 0x00, 0},
        {0xA8, 0x00, 0x00, 0},
        {0x00, 0xA8, 0x00, 0},
        {0xA8, 0xA8, 0x00, 0},
        {0x00, 0x00, 0xA8, 0},
        {0xA8, 0x00, 0xA8, 0},
        {0x00, 0x54, 0xA8, 0},
        {0xA8, 0xA8, 0xA8, 0},
        {0x54, 0x54, 0x54, 0},
        {0xFC, 0x54, 0x54, 0},
        {0x54, 0xFC, 0x54, 0},
        {0xFC, 0xFC, 0x54, 0},
        {0x54, 0x54, 0xFC, 0},
        {0xFC, 0x54, 0xFC, 0},
        {0x54, 0xFC, 0xFC, 0},
        {0xFC, 0xFC, 0xFC, 0},
    },
};

static BOOL focused;
static BOOL caret_made;
static BOOL caret_lit;
static int caret_height;

/* The window's part of the screen buffer, its cursor and its cursor's look. */
static void read_console(void)
{
    HANDLE output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    CONSOLE_SCREEN_BUFFER_INFO info;
    CONSOLE_CURSOR_INFO look;

    if (output == INVALID_HANDLE_VALUE) {
        return;
    }
    if (GetConsoleScreenBufferInfo(output, &info) && GetConsoleCursorInfo(output, &look)) {
        SMALL_RECT region = info.srWindow;
        COORD origin = {0, 0};
        COORD size;
        int columns = region.Right - region.Left + 1;
        int rows = region.Bottom - region.Top + 1;

        /* A window larger than the view shows its top left (PROVISIONAL). */
        if (columns > VIEW_COLUMNS) {
            columns = VIEW_COLUMNS;
            region.Right = (SHORT) (region.Left + VIEW_COLUMNS - 1);
        }
        if (rows > VIEW_ROWS) {
            rows = VIEW_ROWS;
            region.Bottom = (SHORT) (region.Top + VIEW_ROWS - 1);
        }
        size.X = (SHORT) columns;
        size.Y = (SHORT) rows;
        if (ReadConsoleOutputA(output, cells, size, origin, &region)) {
            shown_columns = columns;
            shown_rows = rows;
            screen = info;
            cursor = look;
        }
    }
    CloseHandle(output);
}

/* Rows past the console's window, such as the 25th under 80x24, are blank (K01). */
static void draw_row(HDC dc, int row, int text_top)
{
    int line;

    for (line = 0; line < VIEW_CELL_HEIGHT; line++) {
        /* A DIB keeps its bottom line first. */
        BYTE *out = &row_bits[(VIEW_CELL_HEIGHT - 1 - line) * ROW_STRIDE];
        int column;

        for (column = 0; column < VIEW_COLUMNS; column++) {
            BYTE glyph = 0;
            BYTE ink = 0;
            BYTE paper = 0;
            int x;

            if (row < shown_rows && column < shown_columns) {
                const CHAR_INFO *cell = &cells[row * shown_columns + column];

                glyph = console_glyphs[(BYTE) cell->Char.AsciiChar][line];
                ink = (BYTE) (cell->Attributes & 0x0F);
                paper = (BYTE) ((cell->Attributes >> 4) & 0x0F);
            }
            for (x = 0; x < CELL_BYTES; x++) {
                BYTE left = (glyph & (0x80 >> (2 * x))) != 0 ? ink : paper;
                BYTE right = (glyph & (0x40 >> (2 * x))) != 0 ? ink : paper;

                out[column * CELL_BYTES + x] = (BYTE) ((left << 4) | right);
            }
        }
    }
    SetDIBitsToDevice(dc, VIEW_TEXT_LEFT, text_top + row * VIEW_CELL_HEIGHT, VIEW_TEXT_WIDTH,
                      VIEW_CELL_HEIGHT, 0, 0, 0, VIEW_CELL_HEIGHT, row_bits,
                      (const BITMAPINFO *) &row_info, DIB_RGB_COLORS);
}

void render_text(HDC dc, const RECT *area)
{
    int text_top = view_edge_top() + VIEW_EDGE;
    int first = (area->top - text_top) / VIEW_CELL_HEIGHT;
    int last = (area->bottom - 1 - text_top) / VIEW_CELL_HEIGHT;
    int row;

    read_console();
    if (first < 0) {
        first = 0;
    }
    if (last >= VIEW_ROWS) {
        last = VIEW_ROWS - 1;
    }
    for (row = first; row <= last; row++) {
        draw_row(dc, row, text_top);
    }
}

/* A percentage of the cell's height, a line at least (Q57CON's 12 is one line, K02). */
static int cursor_height(void)
{
    int height = (int) (cursor.dwSize * VIEW_CELL_HEIGHT / 100);

    if (height < 1) {
        return 1;
    }

    return height > VIEW_CELL_HEIGHT ? VIEW_CELL_HEIGHT : height;
}

void render_cursor(HWND window)
{
    int column = screen.dwCursorPosition.X - screen.srWindow.Left;
    int row = screen.dwCursorPosition.Y - screen.srWindow.Top;
    BOOL lit = cursor.bVisible && column >= 0 && column < shown_columns && row >= 0 &&
               row < shown_rows;
    int height = cursor_height();
    int text_top = view_edge_top() + VIEW_EDGE;

    if (!focused) {
        return;
    }
    if (caret_made && height != caret_height) {
        DestroyCaret();
        caret_made = FALSE;
    }
    if (!caret_made) {
        CreateCaret(window, 0, VIEW_CELL_WIDTH, height);
        caret_made = TRUE;
        caret_lit = FALSE;
        caret_height = height;
    }
    if (lit) {
        SetCaretPos(VIEW_TEXT_LEFT + column * VIEW_CELL_WIDTH,
                    text_top + row * VIEW_CELL_HEIGHT + VIEW_CELL_HEIGHT - height);
    }
    if (lit && !caret_lit) {
        ShowCaret(window);
    } else if (!lit && caret_lit) {
        HideCaret(window);
    }
    caret_lit = lit;
}

void render_focus(HWND window, BOOL now)
{
    focused = now;
    if (now) {
        render_cursor(window);
    } else if (caret_made) {
        DestroyCaret();
        caret_made = FALSE;
        caret_lit = FALSE;
    }
}
