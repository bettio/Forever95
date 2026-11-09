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
 * class tty whose text is 80 columns by 25 rows of 6x12 cells, inside a
 * sunken edge 2 pixels wide.
 */

#include "win32.h"

#define VIEW_CLASS "tty"

#define VIEW_COLUMNS 80
#define VIEW_ROWS 25
#define VIEW_CELL_WIDTH 6
#define VIEW_CELL_HEIGHT 12
#define VIEW_EDGE 2

#define VIEW_TEXT_WIDTH (VIEW_COLUMNS * VIEW_CELL_WIDTH)
#define VIEW_TEXT_HEIGHT (VIEW_ROWS * VIEW_CELL_HEIGHT)

/* The client the text and its edge take, and where the text starts in it. */
#define VIEW_CLIENT_WIDTH (VIEW_TEXT_WIDTH + 2 * VIEW_EDGE)
#define VIEW_CLIENT_HEIGHT (VIEW_TEXT_HEIGHT + 2 * VIEW_EDGE)
#define VIEW_TEXT_LEFT VIEW_EDGE
#define VIEW_TEXT_TOP VIEW_EDGE

/**
 * @brief The window procedure of class tty
 */
LRESULT WINAPI view_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

/**
 * @brief Draw the rows of cells @p area touches, as the console holds them now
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

/**
 * @brief Give the window's system menu the console window's items
 */
void menu_extend(HWND window);

/**
 * @brief Hand a key the window retrieved to the console whose input @p input names
 *
 * @return Whether the console took it, and the message is done with
 */
BOOL keys_take(HANDLE input, const MSG *message);

#endif /* _VIEW_H_ */
