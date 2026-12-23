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
 * them (K01-K04): cells of the size its font list chose, in the VGA's
 * sixteen colours, and the cursor a bar on the cell's last lines, inverted.
 * Each row of cells is one 4-bit DIB, its pixels this program's own glyphs,
 * so no face is added to GDI's. The console is read again at each paint;
 * once it can no longer be read, the window keeps what it last showed.
 *
 * The text is as large as the console's own window: 25 rows at least, and as
 * many as it has beyond them (D2MODE's windows of 28 and 50 rows); 80
 * columns, or 40 for a console of just that width (the same).
 */

#include "view.h"

/* Four bits a pixel: a line of 80 cells or 40 is whole 32-bit words whatever the cell's width. */
#define LINE_BYTES_MAX (VIEW_COLUMNS * VIEW_CELL_WIDTH_MAX / 2)

/* What the console's window shows, in memory that grows with it. */
static CHAR_INFO *cells;
static int cells_held;
static int shown_columns;
static int shown_rows;
static int text_columns = VIEW_COLUMNS;
static int text_rows = VIEW_ROWS;
static CONSOLE_SCREEN_BUFFER_INFO screen;
static CONSOLE_CURSOR_INFO cursor;

static BYTE row_bits[VIEW_CELL_HEIGHT_MAX * LINE_BYTES_MAX];

/*
 * One row of cells, its width and height the cell's when it is drawn;
 * colour n is attribute n's, at the VGA DAC's levels (K02).
 */
static struct
{
    BITMAPINFOHEADER header;
    RGBQUAD colors[16];
} row_info = {
    {sizeof(BITMAPINFOHEADER), 0, 0, 1, 4, BI_RGB, 0, 0, 0, 16, 16},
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
static int caret_width;
static int caret_height;

int render_columns(void)
{
    return text_columns;
}

int render_rows(void)
{
    return text_rows;
}

/* Room for @p count cells, those there were gone when there was less. */
static BOOL hold(int count)
{
    if (count <= cells_held) {
        return TRUE;
    }
    if (cells != 0) {
        HeapFree(GetProcessHeap(), 0, cells);
    }
    cells = HeapAlloc(GetProcessHeap(), 0, (DWORD) count * sizeof(CHAR_INFO));
    cells_held = cells != 0 ? count : 0;
    shown_columns = 0;
    shown_rows = 0;

    return cells != 0;
}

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

        /* A wider window shows its left (PROVISIONAL). */
        if (columns > VIEW_COLUMNS) {
            columns = VIEW_COLUMNS;
            region.Right = (SHORT) (region.Left + VIEW_COLUMNS - 1);
        }
        size.X = (SHORT) columns;
        size.Y = (SHORT) rows;
        if (hold(columns * rows) && ReadConsoleOutputA(output, cells, size, origin, &region)) {
            shown_columns = columns;
            shown_rows = rows;
            text_columns = columns == VIEW_COLUMNS_HALF ? VIEW_COLUMNS_HALF : VIEW_COLUMNS;
            text_rows = rows > VIEW_ROWS ? rows : VIEW_ROWS;
            screen = info;
            cursor = look;
        }
    }
    CloseHandle(output);
}

BOOL render_read(void)
{
    int columns = text_columns;
    int rows = text_rows;

    read_console();

    return columns != text_columns || rows != text_rows;
}

/* One line of a glyph, its leftmost pixel in bit 15. */
static UINT glyph_line(const ViewFace *face, BYTE glyph, int line)
{
    UINT row = (UINT) glyph * face->height + (UINT) line;

    if (face->width > 8) {
        return ((UINT) face->glyphs[2 * row] << 8) | face->glyphs[2 * row + 1];
    }

    return (UINT) face->glyphs[row] << 8;
}

/* Rows past the console's window, such as the 25th under 80x24, are blank (K01). */
static void draw_row(HDC dc, int row, int text_top)
{
    const ViewFace *face = fonts_face();
    int width = face->width;
    int height = face->height;
    int line_bytes = text_columns * width / 2;
    int line;

    for (line = 0; line < height; line++) {
        /* A DIB keeps its bottom line first. */
        BYTE *out = &row_bits[(height - 1 - line) * line_bytes];
        int pixel = 0;
        int column;

        for (column = 0; column < text_columns; column++) {
            UINT bits = 0;
            BYTE ink = 0;
            BYTE paper = 0;
            int x;

            if (row < shown_rows && column < shown_columns) {
                const CHAR_INFO *cell = &cells[row * shown_columns + column];

                bits = glyph_line(face, (BYTE) cell->Char.AsciiChar, line);
                ink = (BYTE) (cell->Attributes & 0x0F);
                paper = (BYTE) ((cell->Attributes >> 4) & 0x0F);
            }
            for (x = 0; x < width; x++, pixel++) {
                BYTE color = (bits & (0x8000U >> x)) != 0 ? ink : paper;

                if (pixel % 2 == 0) {
                    out[pixel / 2] = (BYTE) (color << 4);
                } else {
                    out[pixel / 2] |= color;
                }
            }
        }
    }
    row_info.header.biWidth = text_columns * width;
    row_info.header.biHeight = height;
    SetDIBitsToDevice(dc, VIEW_TEXT_LEFT, text_top + row * height, (DWORD) (text_columns * width),
                      (DWORD) height, 0, 0, 0, (UINT) height, row_bits,
                      (const BITMAPINFO *) &row_info, DIB_RGB_COLORS);
}

void render_text(HDC dc, const RECT *area)
{
    int height = fonts_face()->height;
    int text_top = view_edge_top() + VIEW_EDGE;
    int first = (area->top - text_top) / height;
    int last = (area->bottom - 1 - text_top) / height;
    int row;

    if (first < 0) {
        first = 0;
    }
    if (last >= text_rows) {
        last = text_rows - 1;
    }
    for (row = first; row <= last; row++) {
        draw_row(dc, row, text_top);
    }
}

/* A percentage of the cell's height, a line at least (Q57CON's 12 is one line of twelve, K02). */
static int cursor_height(void)
{
    int cell = fonts_face()->height;
    int height = (int) (cursor.dwSize * (DWORD) cell / 100);

    if (height < 1) {
        return 1;
    }

    return height > cell ? cell : height;
}

void render_cursor(HWND window)
{
    const ViewFace *face = fonts_face();
    int column = screen.dwCursorPosition.X - screen.srWindow.Left;
    int row = screen.dwCursorPosition.Y - screen.srWindow.Top;
    BOOL lit = cursor.bVisible && column >= 0 && column < shown_columns && row >= 0 &&
               row < shown_rows;
    int height = cursor_height();
    int text_top = view_edge_top() + VIEW_EDGE;

    if (!focused) {
        return;
    }
    /* The caret is a cell wide, so another cell makes another caret. */
    if (caret_made && (height != caret_height || face->width != caret_width)) {
        DestroyCaret();
        caret_made = FALSE;
    }
    if (!caret_made) {
        CreateCaret(window, 0, face->width, height);
        caret_made = TRUE;
        caret_lit = FALSE;
        caret_width = face->width;
        caret_height = height;
    }
    if (lit) {
        SetCaretPos(VIEW_TEXT_LEFT + column * face->width,
                    text_top + row * face->height + face->height - height);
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
