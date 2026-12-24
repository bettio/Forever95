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
 * Video memory is the screen, and the console the host is in shows it,
 * whatever the program's handle 1 is (D1CON's child had none of D1CON's
 * handles and still drew in its console). A flush reads the rows the CRTC
 * says the card shows, compares them with what the console was last given,
 * and writes them from the first changed to the last in one call, so the
 * console's window repaints once. The cursor goes over only when it moved or
 * changed its look: its place is the CRTC's, less the start; its look the
 * CRTC's lines as a share of the character's height, off with bit 5, and a
 * hidden cursor keeps the size it had. A VGA attribute is the console's bit
 * for bit; blinking shows as a bright background.
 *
 * The console has the card's columns and rows: a program that asks for 50
 * rows, or for 40 columns, gets a console of that size, and its window
 * follows (D2MODE's windows).
 *
 * A DOS program in a parent's console finds there what the window showed,
 * as Windows 95 gave D1SCR the cells of D1CON's console, and the window
 * shows 25 rows while it runs. Afterwards the console is the size it was:
 * what the program drew on rows it kept stays, its last row is gone, and the
 * cursor keeps the look the program gave it (D1CON).
 *
 * A program that never changes its screen leaves no window behind: Windows
 * 95 ended D1's NOOUT programs, which wrote only to a file, without the
 * "Finished" window every program that drew kept (D1WIN), whether through
 * B800h, INT 10h or DOS. Moving the cursor alone is not drawing
 * (PROVISIONAL).
 *
 * A program that leaves its cursor on that last row has the rows come up one,
 * so the cursor stays in the console (PROVISIONAL: D1 had no child scroll in
 * a parent's console).
 */
#include "screen.h"

#define VIDEO_MEMORY 0x8000U
#define DATA_SEGMENT 0x0040U
#define DATA_CURSOR 0x50U
#define CURSOR_OFF 0x20U
#define CURSOR_LINES 0x1FU
#define FULL 100U
#define DEFAULT_SIZE 12U
#define BLANK_CELL ' '
#define BLANK_ATTRIBUTE 0x07

/* The CRTC counts a row's columns in eight bits. */
#define LINE_COLUMNS 256U

/* A row as video memory holds it: a static, kept off the stack. */
static uint8_t line[LINE_COLUMNS * 2U];

/* @p count cells of video memory from cell @p at on, going round at its end, into line. */
static BOOL read_line(Vm *vm, uint32_t at, uint32_t count)
{
    uint32_t first = at * 2U % VIDEO_MEMORY;
    uint32_t size = count * 2U;
    uint32_t part = VIDEO_MEMORY - first < size ? VIDEO_MEMORY - first : size;

    return cpu_low_read(vm, VIDEO_SEGMENT, first, line, part) &&
           (part == size || cpu_low_read(vm, VIDEO_SEGMENT, 0, line + part, size - part));
}

/* @p count cells into video memory from cell @p at on. */
static void write_line(Vm *vm, uint32_t at, const CHAR_INFO *cells, uint32_t count)
{
    uint32_t first = at * 2U % VIDEO_MEMORY;
    uint32_t size = count * 2U;
    uint32_t part = VIDEO_MEMORY - first < size ? VIDEO_MEMORY - first : size;

    for (uint32_t i = 0; i < count; i++) {
        line[i * 2U] = (uint8_t) cells[i].Char.AsciiChar;
        line[i * 2U + 1U] = (uint8_t) cells[i].Attributes;
    }
    (void) cpu_low_write(vm, VIDEO_SEGMENT, first, line, part);
    if (part != size) {
        (void) cpu_low_write(vm, VIDEO_SEGMENT, 0, line + part, size - part);
    }
}

static BOOL same_cell(const CHAR_INFO *cell, const uint8_t *shown)
{
    return (uint8_t) cell->Char.AsciiChar == shown[0] && cell->Attributes == shown[1];
}

static SHORT smaller(SHORT a, SHORT b)
{
    return a < b ? a : b;
}

static SHORT larger(SHORT a, SHORT b)
{
    return a > b ? a : b;
}

/*
 * The console made for @p asked columns and rows, its buffer and its window,
 * which has to lie in the buffer at every step. A parent's buffer never gets
 * smaller than it was. A console holds only so many cells: where the rows do
 * not all fit, it shows the first of them.
 */
static BOOL resize(Screen *screen, COORD asked)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    SMALL_RECT window = {0, screen->top, (SHORT) (asked.X - 1),
                         (SHORT) (screen->top + asked.Y - 1)};
    SMALL_RECT both;
    COORD size = {asked.X, (SHORT) (screen->top + asked.Y)};
    DWORD bytes;

    screen->asked = asked;
    screen->shadow_valid = FALSE;
    if (screen->shadow != 0) {
        HeapFree(GetProcessHeap(), 0, screen->shadow);
        screen->shadow = 0;
    }
    if (!GetConsoleScreenBufferInfo(screen->output, &info)) {
        return FALSE;
    }
    if (screen->shared) {
        size.X = larger(size.X, screen->old_size.X);
        size.Y = larger(size.Y, screen->old_size.Y);
    }
    both = window;
    both.Right = smaller(window.Right, info.srWindow.Right);
    both.Bottom = smaller(window.Bottom, larger(info.srWindow.Bottom, screen->top));
    SetConsoleWindowInfo(screen->output, TRUE, &both);
    if (!SetConsoleScreenBufferSize(screen->output, size)) {
        window.Right = smaller(window.Right, (SHORT) (info.dwSize.X - 1));
        window.Bottom = smaller(window.Bottom, (SHORT) (info.dwSize.Y - 1));
    }
    SetConsoleWindowInfo(screen->output, TRUE, &window);
    screen->shape.X = (SHORT) (window.Right + 1);
    screen->shape.Y = (SHORT) (window.Bottom - screen->top + 1);
    bytes = (DWORD) screen->shape.X * (DWORD) screen->shape.Y * sizeof(CHAR_INFO);
    screen->shadow = HeapAlloc(GetProcessHeap(), 0, bytes);

    return screen->shadow != 0;
}

/* Whether the console is as the card's text now is, made so if it was not. */
static BOOL follow(Screen *screen, const VideoShape *shape)
{
    COORD asked = {(SHORT) shape->columns, (SHORT) shape->rows};

    if (asked.X != screen->asked.X || asked.Y != screen->asked.Y) {
        return resize(screen, asked);
    }

    return screen->shadow != 0;
}

/* The rows of video memory that changed, from the first to the last, into the console. */
static void flush_cells(Screen *screen, Vm *vm, const VideoShape *shape)
{
    int first = -1;
    int last = -1;

    for (int row = 0; row < screen->shape.Y; row++) {
        CHAR_INFO *cells = &screen->shadow[row * screen->shape.X];
        uint32_t at = shape->start + (uint32_t) row * shape->pitch;

        if (!read_line(vm, at, (uint32_t) screen->shape.X)) {
            return;
        }
        for (int column = 0; column < screen->shape.X; column++) {
            const uint8_t *shown = &line[column * 2];

            if (screen->shadow_valid && same_cell(&cells[column], shown)) {
                continue;
            }
            cells[column].Char.UnicodeChar = 0;
            cells[column].Char.AsciiChar = (char) shown[0];
            cells[column].Attributes = shown[1];
            if (first < 0) {
                first = row;
            }
            last = row;
        }
    }
    if (first >= 0) {
        COORD size = {screen->shape.X, (SHORT) (last - first + 1)};
        COORD origin = {0, 0};
        SMALL_RECT region = {0, (SHORT) (screen->top + first), (SHORT) (screen->shape.X - 1),
                             (SHORT) (screen->top + last)};

        WriteConsoleOutputA(screen->output, &screen->shadow[first * screen->shape.X], size, origin,
                            &region);
        screen->shadow_valid = TRUE;
    }
}

void screen_start(Screen *screen, Vm *vm, HANDLE output, BOOL shared)
{
    static const CHAR_INFO blank = {{BLANK_CELL}, BLANK_ATTRIBUTE};
    static const VideoShape first = {0, SCREEN_COLUMNS, SCREEN_COLUMNS, SCREEN_ROWS, 0};
    CONSOLE_SCREEN_BUFFER_INFO info;

    screen->output = output;
    screen->shown = FALSE;
    screen->shared = shared;
    screen->top = 0;
    screen->asked.X = 0;
    screen->asked.Y = 0;
    screen->shadow = 0;
    screen->shadow_valid = FALSE;
    screen->cursor_valid = FALSE;
    for (uint32_t at = 0; at < VIDEO_MEMORY / 2U; at++) {
        write_line(vm, at, &blank, 1);
    }
    if (!GetConsoleScreenBufferInfo(output, &info)) {
        return;
    }
    screen->shown = TRUE;
    if (!shared) {
        if (follow(screen, &first)) {
            flush_cells(screen, vm, &first);
        }
        return;
    }

    /* The window's cells and cursor, as the program's screen at its start. */
    SHORT rows = smaller((SHORT) (info.srWindow.Bottom - info.srWindow.Top + 1), SCREEN_ROWS);
    COORD origin = {0, 0};
    COORD shape = {SCREEN_COLUMNS, rows};
    SMALL_RECT region = {0, info.srWindow.Top, SCREEN_COLUMNS - 1,
                         (SHORT) (info.srWindow.Top + rows - 1)};

    screen->old_size = info.dwSize;
    screen->old_window = info.srWindow;
    screen->top = info.srWindow.Top;
    if (!follow(screen, &first)) {
        return;
    }
    if (ReadConsoleOutputA(output, screen->shadow, shape, origin, &region)) {
        for (int row = 0; row < rows; row++) {
            write_line(vm, (uint32_t) row * SCREEN_COLUMNS, &screen->shadow[row * SCREEN_COLUMNS],
                       SCREEN_COLUMNS);
        }
    }

    SHORT row = (SHORT) (info.dwCursorPosition.Y - info.srWindow.Top);

    row = row < 0 ? 0 : smaller(row, SCREEN_ROWS - 1);
    (void) cpu_low_write16(vm, DATA_SEGMENT, DATA_CURSOR,
                           (uint16_t) ((row << 8) | (uint8_t) info.dwCursorPosition.X));
    flush_cells(screen, vm, &first);
}

static void flush_cursor(Screen *screen, const Video *video, const VideoShape *shape)
{
    uint16_t at = (uint16_t) ((video->card.crtc[VGA_CRTC_CURSOR_HIGH] << 8) |
                              video->card.crtc[VGA_CRTC_CURSOR_LOW]);
    uint8_t first = video->card.crtc[VGA_CRTC_CURSOR_START];
    uint8_t last = video->card.crtc[VGA_CRTC_CURSOR_END];
    uint16_t offset = (uint16_t) (at - shape->start);
    uint16_t pitch = shape->pitch != 0 ? shape->pitch : SCREEN_COLUMNS;
    COORD place = {(SHORT) (offset % pitch), (SHORT) (screen->top + offset / pitch)};
    BOOL visible = (first & CURSOR_OFF) == 0 && (first & CURSOR_LINES) <= (last & CURSOR_LINES);
    DWORD size = ((last & CURSOR_LINES) - (first & CURSOR_LINES) + 1U) * FULL / shape->height;

    if (!visible) {
        size = screen->cursor_size != 0 ? screen->cursor_size : DEFAULT_SIZE;
    }

    if (size < 1U) {
        size = 1U;
    }
    if (size > FULL) {
        size = FULL;
    }
    if (offset / pitch >= screen->shape.Y || offset % pitch >= screen->shape.X) {
        return;
    }
    if (!screen->cursor_valid || place.X != screen->cursor.X || place.Y != screen->cursor.Y) {
        SetConsoleCursorPosition(screen->output, place);
        screen->cursor = place;
    }
    if (!screen->cursor_valid || visible != screen->cursor_visible || size != screen->cursor_size) {
        CONSOLE_CURSOR_INFO look = {size, visible};

        SetConsoleCursorInfo(screen->output, &look);
        screen->cursor_visible = visible;
        screen->cursor_size = size;
    }
    screen->cursor_valid = TRUE;
}

void screen_flush(Screen *screen, Vm *vm, const Video *video)
{
    VideoShape shape;

    if (!screen->shown || vga_shows_graphics(&video->card)) {
        return;
    }
    video_shape(video, &shape);
    if (!follow(screen, &shape)) {
        return;
    }
    flush_cells(screen, vm, &shape);
    flush_cursor(screen, video, &shape);
}

void screen_take_back(Screen *screen, Vm *vm, Video *video)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    VideoShape shape;
    COORD origin = {0, 0};
    SMALL_RECT region = {0, screen->top, (SHORT) (screen->shape.X - 1),
                         (SHORT) (screen->top + screen->shape.Y - 1)};

    if (!screen->shown || screen->shadow == 0 || vga_shows_graphics(&video->card) ||
        !ReadConsoleOutputA(screen->output, screen->shadow, screen->shape, origin, &region)) {
        return;
    }
    video_shape(video, &shape);
    for (int row = 0; row < screen->shape.Y; row++) {
        write_line(vm, shape.start + (uint32_t) row * shape.pitch,
                   &screen->shadow[row * screen->shape.X], (uint32_t) screen->shape.X);
    }
    screen->shadow_valid = TRUE;
    if (!GetConsoleScreenBufferInfo(screen->output, &info)) {
        return;
    }

    SHORT row = (SHORT) (info.dwCursorPosition.Y - screen->top);
    SHORT column = smaller(info.dwCursorPosition.X, (SHORT) (screen->shape.X - 1));

    row = row < 0 ? 0 : smaller(row, (SHORT) (screen->shape.Y - 1));

    uint16_t place = (uint16_t) (shape.start + row * shape.pitch + column);

    (void) cpu_low_write16(vm, DATA_SEGMENT, DATA_CURSOR, (uint16_t) ((row << 8) | column));
    video->card.crtc[VGA_CRTC_CURSOR_HIGH] = (uint8_t) (place >> 8);
    video->card.crtc[VGA_CRTC_CURSOR_LOW] = (uint8_t) (place & 0xFFU);
}

void screen_end(Screen *screen, Vm *vm, const Video *video)
{
    if (!screen->shown) {
        return;
    }
    screen_flush(screen, vm, video);
    if (!screen->shared) {
        return;
    }

    /* The program's cursor below the console's last row: the rows above it come up (PROVISIONAL). */
    SHORT last = screen->old_window.Bottom;
    SHORT beyond = (SHORT) (screen->cursor.Y - last);

    if (beyond > 0) {
        SMALL_RECT moved = {0, (SHORT) (screen->top + beyond), (SHORT) (screen->shape.X - 1),
                            (SHORT) (screen->top + screen->shape.Y - 1)};
        COORD to = {0, screen->top};
        CHAR_INFO fill;

        fill.Char.UnicodeChar = 0;
        fill.Char.AsciiChar = BLANK_CELL;
        fill.Attributes = BLANK_ATTRIBUTE;
        ScrollConsoleScreenBufferA(screen->output, &moved, 0, to, &fill);
        screen->cursor.Y = (SHORT) (screen->cursor.Y - beyond);
    }
    SetConsoleWindowInfo(screen->output, TRUE, &screen->old_window);
    SetConsoleScreenBufferSize(screen->output, screen->old_size);
    SetConsoleCursorPosition(screen->output, screen->cursor);
}

BOOL screen_blank(const Screen *screen)
{
    if (!screen->shown || screen->shadow == 0 || !screen->shadow_valid) {
        return TRUE;
    }
    for (int at = 0; at < screen->shape.X * screen->shape.Y; at++) {
        if (screen->shadow[at].Char.AsciiChar != BLANK_CELL ||
            screen->shadow[at].Attributes != BLANK_ATTRIBUTE) {
            return FALSE;
        }
    }

    return TRUE;
}
