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
 * handles and still drew in its console). A flush reads the active
 * page where the CRTC's start address says, compares it with what the console
 * was last given, and writes the rows from the first changed to the last in
 * one call, so the console's window repaints once. The cursor goes over only
 * when it moved or changed its look: its place is the CRTC's, less the
 * start; its look the CRTC's lines as a share of the character's height,
 * off with bit 5, and a hidden cursor keeps the size it had. A VGA attribute
 * is the console's bit for bit; blinking shows as a bright background.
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
 * A program that leaves
 * its cursor on that last row has the rows come up one, so the cursor stays
 * in the console (PROVISIONAL: D1 had no child scroll in a parent's console).
 */
#include "screen.h"

#define VIDEO_BYTES (SCREEN_ROWS * SCREEN_COLUMNS * 2)
#define VIDEO_MEMORY 0x8000U
#define DATA_SEGMENT 0x0040U
#define DATA_COLUMNS 0x4AU
#define DATA_CURSOR 0x50U
#define DATA_HEIGHT 0x85U
#define CURSOR_OFF 0x20U
#define CURSOR_LINES 0x1FU
#define FULL 100U
#define DEFAULT_SIZE 12U

/* A page as video memory holds it, and as the console takes it: statics, kept off the stack. */
static uint8_t cells[VIDEO_BYTES];
static CHAR_INFO now[SCREEN_ROWS * SCREEN_COLUMNS];

static void copy_cells(CHAR_INFO *to, const CHAR_INFO *from, DWORD count)
{
    for (DWORD at = 0; at < count; at++) {
        to[at] = from[at];
    }
}

static BOOL same_cell(const CHAR_INFO *a, const CHAR_INFO *b)
{
    return a->Char.AsciiChar == b->Char.AsciiChar && a->Attributes == b->Attributes;
}

/* Page 0 as it starts, into the console and the shadow, whatever the console showed. */
static void first_flush(Screen *screen, Vm *vm)
{
    COORD shape = {SCREEN_COLUMNS, SCREEN_ROWS};
    COORD origin = {0, 0};
    SMALL_RECT region = {0, screen->top, SCREEN_COLUMNS - 1, (SHORT) (screen->top + SCREEN_ROWS - 1)};

    if (!cpu_read(vm, 0xB800, 0, cells, sizeof(cells))) {
        return;
    }
    for (DWORD at = 0; at < SCREEN_ROWS * SCREEN_COLUMNS; at++) {
        now[at].Char.UnicodeChar = 0;
        now[at].Char.AsciiChar = (char) cells[at * 2];
        now[at].Attributes = cells[at * 2 + 1];
    }
    WriteConsoleOutputA(screen->output, now, shape, origin, &region);
    copy_cells(screen->shadow, now, SCREEN_ROWS * SCREEN_COLUMNS);
    screen->shadow_valid = TRUE;
}

void screen_start(Screen *screen, Vm *vm, HANDLE output, BOOL shared)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    COORD size = {SCREEN_COLUMNS, SCREEN_ROWS};
    SMALL_RECT window = {0, 0, SCREEN_COLUMNS - 1, SCREEN_ROWS - 1};

    screen->output = output;
    screen->shown = FALSE;
    screen->shared = shared;
    screen->top = 0;
    screen->shadow_valid = FALSE;
    screen->cursor_valid = FALSE;
    for (DWORD at = 0; at < VIDEO_BYTES; at += 2) {
        cells[at] = ' ';
        cells[at + 1] = 0x07;
    }
    for (uint32_t at = 0; at < VIDEO_MEMORY; at += VIDEO_BYTES) {
        uint32_t part = VIDEO_MEMORY - at < VIDEO_BYTES ? VIDEO_MEMORY - at : VIDEO_BYTES;

        (void) cpu_write(vm, 0xB800, at, cells, part);
    }
    if (!GetConsoleScreenBufferInfo(output, &info)) {
        return;
    }
    screen->shown = TRUE;
    if (!shared) {
        SetConsoleScreenBufferSize(output, size);
        SetConsoleWindowInfo(output, TRUE, &window);
        first_flush(screen, vm);
        return;
    }

    /* The window's cells and cursor, as the program's screen at its start. */
    SHORT height = (SHORT) (info.srWindow.Bottom - info.srWindow.Top + 1);
    SHORT rows = height < SCREEN_ROWS ? height : SCREEN_ROWS;
    COORD origin = {0, 0};
    COORD shape = {SCREEN_COLUMNS, rows};
    SMALL_RECT region = {0, info.srWindow.Top, SCREEN_COLUMNS - 1,
                         (SHORT) (info.srWindow.Top + rows - 1)};

    screen->old_size = info.dwSize;
    screen->old_window = info.srWindow;
    screen->top = info.srWindow.Top;
    if (ReadConsoleOutputA(output, screen->shadow, shape, origin, &region)) {
        for (DWORD at = 0; at < (DWORD) rows * SCREEN_COLUMNS; at++) {
            cells[at * 2] = (uint8_t) screen->shadow[at].Char.AsciiChar;
            cells[at * 2 + 1] = (uint8_t) screen->shadow[at].Attributes;
        }
    }
    (void) cpu_write(vm, 0xB800, 0, cells, sizeof(cells));

    SHORT row = (SHORT) (info.dwCursorPosition.Y - info.srWindow.Top);

    if (row < 0) {
        row = 0;
    } else if (row >= SCREEN_ROWS) {
        row = SCREEN_ROWS - 1;
    }

    uint16_t place = (uint16_t) ((row << 8) | (uint8_t) info.dwCursorPosition.X);

    (void) cpu_write16(vm, DATA_SEGMENT, DATA_CURSOR, place);
    if (info.dwSize.Y < screen->top + SCREEN_ROWS) {
        COORD grown = {info.dwSize.X, (SHORT) (screen->top + SCREEN_ROWS)};

        SetConsoleScreenBufferSize(output, grown);
    }

    SMALL_RECT shown = {0, screen->top, SCREEN_COLUMNS - 1, (SHORT) (screen->top + SCREEN_ROWS - 1)};

    SetConsoleWindowInfo(output, TRUE, &shown);
    first_flush(screen, vm);
}

static void flush_cursor(Screen *screen, Vm *vm, const Video *video, uint16_t start)
{
    uint16_t columns = 0;
    uint16_t height = 0;
    uint16_t at = (uint16_t) ((video->crtc[VIDEO_CRTC_CURSOR_HIGH] << 8) |
                              video->crtc[VIDEO_CRTC_CURSOR_LOW]);
    uint8_t first = video->crtc[VIDEO_CRTC_CURSOR_START];
    uint8_t last = video->crtc[VIDEO_CRTC_CURSOR_END];

    (void) cpu_read16(vm, DATA_SEGMENT, DATA_COLUMNS, &columns);
    (void) cpu_read16(vm, DATA_SEGMENT, DATA_HEIGHT, &height);
    if (columns == 0) {
        columns = SCREEN_COLUMNS;
    }
    if (height == 0) {
        height = 16;
    }

    uint16_t offset = (uint16_t) (at - start);
    COORD place = {(SHORT) (offset % columns), (SHORT) (screen->top + offset / columns)};
    BOOL visible = (first & CURSOR_OFF) == 0 && (first & CURSOR_LINES) <= (last & CURSOR_LINES);
    DWORD size = ((last & CURSOR_LINES) - (first & CURSOR_LINES) + 1U) * FULL / height;

    if (!visible) {
        size = screen->cursor_size != 0 ? screen->cursor_size : DEFAULT_SIZE;
    }

    if (size < 1U) {
        size = 1U;
    }
    if (size > FULL) {
        size = FULL;
    }
    if (offset / columns >= SCREEN_ROWS) {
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
    uint16_t start = (uint16_t) ((video->crtc[VIDEO_CRTC_START_HIGH] << 8) |
                                 video->crtc[VIDEO_CRTC_START_LOW]);
    int first = -1;
    int last = -1;

    if (!screen->shown || !cpu_read(vm, 0xB800, (uint32_t) start * 2U % 0x8000U, cells,
                                    sizeof(cells))) {
        return;
    }
    for (int row = 0; row < SCREEN_ROWS; row++) {
        for (int column = 0; column < SCREEN_COLUMNS; column++) {
            int at = row * SCREEN_COLUMNS + column;

            now[at].Char.UnicodeChar = 0;
            now[at].Char.AsciiChar = (char) cells[at * 2];
            now[at].Attributes = cells[at * 2 + 1];
            if (!screen->shadow_valid || !same_cell(&now[at], &screen->shadow[at])) {
                if (first < 0) {
                    first = row;
                }
                last = row;
            }
        }
    }
    if (first >= 0) {
        COORD shape = {SCREEN_COLUMNS, (SHORT) (last - first + 1)};
        COORD origin = {0, 0};
        SMALL_RECT region = {0, (SHORT) (screen->top + first), SCREEN_COLUMNS - 1,
                             (SHORT) (screen->top + last)};

        WriteConsoleOutputA(screen->output, &now[first * SCREEN_COLUMNS], shape, origin, &region);
        copy_cells(screen->shadow, now, SCREEN_ROWS * SCREEN_COLUMNS);
        screen->shadow_valid = TRUE;
    }
    flush_cursor(screen, vm, video, start);
}

void screen_take_back(Screen *screen, Vm *vm, Video *video)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    uint16_t start =
        (uint16_t) ((video->crtc[VIDEO_CRTC_START_HIGH] << 8) | video->crtc[VIDEO_CRTC_START_LOW]);
    COORD shape = {SCREEN_COLUMNS, SCREEN_ROWS};
    COORD origin = {0, 0};
    SMALL_RECT region = {0, screen->top, SCREEN_COLUMNS - 1,
                         (SHORT) (screen->top + SCREEN_ROWS - 1)};

    if (!screen->shown || !ReadConsoleOutputA(screen->output, now, shape, origin, &region)) {
        return;
    }
    for (int at = 0; at < SCREEN_ROWS * SCREEN_COLUMNS; at++) {
        cells[at * 2] = (uint8_t) now[at].Char.AsciiChar;
        cells[at * 2 + 1] = (uint8_t) now[at].Attributes;
    }
    (void) cpu_write(vm, 0xB800, (uint32_t) start * 2U % 0x8000U, cells,
                     SCREEN_ROWS * SCREEN_COLUMNS * 2U);
    copy_cells(screen->shadow, now, SCREEN_ROWS * SCREEN_COLUMNS);
    screen->shadow_valid = TRUE;
    if (!GetConsoleScreenBufferInfo(screen->output, &info)) {
        return;
    }

    int row = info.dwCursorPosition.Y - screen->top;
    int column = info.dwCursorPosition.X;

    if (row < 0) {
        row = 0;
    }
    if (row >= SCREEN_ROWS) {
        row = SCREEN_ROWS - 1;
    }

    uint16_t place = (uint16_t) (start + row * SCREEN_COLUMNS + column);

    (void) cpu_write16(vm, DATA_SEGMENT, DATA_CURSOR, (uint16_t) ((row << 8) | column));
    video->crtc[VIDEO_CRTC_CURSOR_HIGH] = (uint8_t) (place >> 8);
    video->crtc[VIDEO_CRTC_CURSOR_LOW] = (uint8_t) (place & 0xFFU);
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
        SMALL_RECT moved = {0, (SHORT) (screen->top + beyond), SCREEN_COLUMNS - 1,
                            (SHORT) (screen->top + SCREEN_ROWS - 1)};
        COORD to = {0, screen->top};
        CHAR_INFO fill;

        fill.Char.UnicodeChar = 0;
        fill.Char.AsciiChar = ' ';
        fill.Attributes = 0x07;
        ScrollConsoleScreenBufferA(screen->output, &moved, 0, to, &fill);
        screen->cursor.Y = (SHORT) (screen->cursor.Y - beyond);
    }
    SetConsoleWindowInfo(screen->output, TRUE, &screen->old_window);
    SetConsoleScreenBufferSize(screen->output, screen->old_size);
    SetConsoleCursorPosition(screen->output, screen->cursor);
}

BOOL screen_blank(const Screen *screen)
{
    if (!screen->shown || !screen->shadow_valid) {
        return TRUE;
    }
    for (DWORD at = 0; at < SCREEN_ROWS * SCREEN_COLUMNS; at++) {
        if (screen->shadow[at].Char.AsciiChar != ' ' || screen->shadow[at].Attributes != 0x07) {
            return FALSE;
        }
    }

    return TRUE;
}
