/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#ifndef _VIEW_H_
#define _VIEW_H_

/*
 * The console's window, as Windows 95 drew it (Q57CON, K01): a window of
 * class tty whose text is 80 columns by 25 rows of cells, or what the
 * console's own window has beyond that, inside a sunken edge 2 pixels wide.
 * The cell is one of its font list's (font_list.c).
 */

#include "font_list.h"
#include "win32.h"

#define VIEW_CLASS "tty"

/* A text's columns at most, and what they are for a console half as wide. */
#define VIEW_COLUMNS 80
#define VIEW_COLUMNS_HALF 40
/* A text's rows at least. */
#define VIEW_ROWS 25
#define VIEW_EDGE 2

/* The font list's largest cell, which sizes what holds a row of cells. */
#define VIEW_CELL_WIDTH_MAX 12
#define VIEW_CELL_HEIGHT_MAX 22

/* The toolbar's band, across the top of the client while it shows (K01). */
#define VIEW_BAND_HEIGHT 28

/* Where the text starts, inside its edge. */
#define VIEW_TEXT_LEFT VIEW_EDGE

/* A cell of the font list, and the glyphs drawn in it. */
typedef struct
{
    BYTE width;
    BYTE height;
    /*
     * Code page 437: a byte's rows top first, a row one byte for a cell up
     * to eight pixels wide and two for a wider one, the leftmost pixel in
     * the first byte's bit 7.
     */
    const BYTE *glyphs;
} ViewFace;

/**
 * @brief The cell the text is drawn in now
 */
const ViewFace *fonts_face(void);

/**
 * @brief The item of the font list that was last chosen: Auto at the start
 */
int fonts_chosen(void);

/**
 * @brief The item of the font list whose cell the text is drawn in now
 */
int fonts_drawn(void);

/**
 * @brief Take an item of the list as the user's choice
 *
 * @return Whether the choice is a cell, which the window is then made to fit
 */
BOOL fonts_choose(int item);

/**
 * @brief Draw the text in an item's cell, the list's choice staying what it is
 *
 * @return Whether that is another cell than the text was in
 */
BOOL fonts_draw_in(int item);

/**
 * @brief The text's width in pixels, in the cell it is drawn in now
 */
int view_text_width(void);

/**
 * @brief The text's height in pixels, in the cell it is drawn in now
 */
int view_text_height(void);

/**
 * @brief The window's size for its text: the text with its edge, the band
 *        and the frame, cut to the largest window the work area leaves
 */
SIZE view_window_size(void);

/**
 * @brief Make the window the size of its text again, and move it left and
 *        up when it would pass the work area
 */
void view_fit(HWND window);

/**
 * @brief Give a window just made its first cell and size: Auto's, by the
 *        size the window system made it
 */
void view_start(HWND window);

/**
 * @brief How far down the client the text's edge starts: under the band while it shows
 */
int view_edge_top(void);

/**
 * @brief Whether the window has heard that its console is gone, and is to close
 */
BOOL view_console_gone(void);

/**
 * @brief The window procedure of class tty
 */
LRESULT WINAPI view_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/**
 * @brief Read the console again: what its window shows, its cursor and its size
 *
 * @return Whether the text has another size than it had
 */
BOOL render_read(void);

/**
 * @brief The text's columns, as the console last had them
 */
int render_columns(void);

/**
 * @brief The text's rows, as the console last had them
 */
int render_rows(void);

/**
 * @brief Draw the rows of cells @p area touches, as they were last read
 */
void render_text(HDC dc, const RECT *area);

/**
 * @brief Put the window's caret where the console's cursor was when last read
 */
void render_cursor(HWND window);

/**
 * @brief The window gained the focus, or lost it, and the caret with it
 */
void render_focus(HWND window, BOOL focused);

/* The console window's own commands in its system menu, as Windows 95 numbers them. */
#define VIEW_COMMAND_COPY 0xE000
#define VIEW_COMMAND_PASTE 0xE001
#define VIEW_COMMAND_MARK 0xE002
#define VIEW_COMMAND_SCROLL 0xE004
#define VIEW_COMMAND_PROPERTIES 0xE005
#define VIEW_COMMAND_TOOLBAR 0xE00E

/**
 * @brief Make the toolbar's band and its font list for the window
 */
void toolbar_create(HWND window, HINSTANCE instance);

/**
 * @brief Answer how high the font list's field and rows are
 *
 * @return Whether the question was the font list's
 */
BOOL toolbar_measure_item(MEASUREITEMSTRUCT *item);

/**
 * @brief Draw one item of the font list, in its field or in a row
 *
 * @return Whether the item was the font list's
 */
BOOL toolbar_draw_item(const DRAWITEMSTRUCT *item);

/**
 * @brief A notice from the band's font list
 *
 * @return Whether it chose another cell for the text
 */
BOOL toolbar_command(HWND window, WPARAM wparam);

/**
 * @brief Draw the band's part of @p area
 */
void toolbar_paint(HWND window, HDC dc, const RECT *area);

/**
 * @brief Whether the band shows
 */
BOOL toolbar_shown(void);

/**
 * @brief Show the band if it is hidden, hide it if it shows, the window
 *        growing or shrinking by its height
 */
void toolbar_toggle(HWND window);

/**
 * @brief Give the window's system menu the console window's items
 */
void menu_extend(HWND window);

/**
 * @brief Name the console the window's keys and close go to, by its input
 */
void keys_start(HANDLE input);

/**
 * @brief Hand a key the window retrieved to its console
 *
 * @return Whether the console took it, and the message is done with
 */
BOOL keys_take(const MSG *message);

/**
 * @brief The window's close: to the console's programs, once a DOS program
 *        that takes no close command has been asked about
 */
void keys_close(HWND window);

/**
 * @brief Whether the console has ended and its owner gone, as the kernel says it
 */
BOOL keys_console_gone(void);

/**
 * @brief Ask whether a DOS program that takes no close command is to be ended
 *
 * @return Whether the answer was Yes
 */
BOOL boxes_ask_close(HWND window);

/**
 * @brief Say that the window's DOS program has ended
 */
void boxes_tell_ended(HWND window);

/**
 * @brief Tell a DOS host taking the keys that every key it holds down was let go
 */
void keys_release(void);

/**
 * @brief A pointer message over the text, given to the DOS host that takes the
 *        console raw as a MOUSE_EVENT record: false when none takes it, or the
 *        pointer is elsewhere with no button down
 */
BOOL keys_pointer(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

#endif /* _VIEW_H_ */
