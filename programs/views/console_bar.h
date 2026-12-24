/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The band across the top of a console's window, and what its system menu
 * has of its own. CONSOLE.EXE's window has them over a console's text,
 * DOSVIEW.EXE's over the picture a DOS program draws, which on Windows 95
 * are one window (D3).
 */

#ifndef _VIEWS_CONSOLE_BAR_H_
#define _VIEWS_CONSOLE_BAR_H_

#include "win32.h"

/* The band's rows, at the top of the client while it shows (K01). */
#define CONSOLE_BAR_HEIGHT 28

/* The control in it, its font list. */
#define CONSOLE_BAR_FONTS 1

/* The window's own commands in its system menu, as Windows 95 numbers them. */
#define CONSOLE_BAR_COPY 0xE000
#define CONSOLE_BAR_PASTE 0xE001
#define CONSOLE_BAR_MARK 0xE002
#define CONSOLE_BAR_SCROLL 0xE004
#define CONSOLE_BAR_PROPERTIES 0xE005
#define CONSOLE_BAR_TOOLBAR 0xE00E

/**
 * @brief Make the band's font list for @p window, its item @p chosen, and read
 *        the buttons' pictures, @p instance's BITMAP 1
 */
void console_bar_create(HWND window, HINSTANCE instance, int chosen);

/**
 * @brief Give the window's system menu the console window's items
 */
void console_bar_menu(HWND window);

/**
 * @brief Answer how high the font list's field and rows are
 *
 * @return Whether the question was the font list's
 */
BOOL console_bar_measure_item(MEASUREITEMSTRUCT *item);

/**
 * @brief Draw one item of the font list, in its field or in a row
 *
 * @return Whether the item was the font list's
 */
BOOL console_bar_draw_item(const DRAWITEMSTRUCT *item);

/**
 * @brief A notice from the band's font list, @p chosen the choice in force
 *
 * @return The item its user chose now, or CB_ERR
 */
int console_bar_command(HWND window, WPARAM wparam, int chosen);

/**
 * @brief Draw the band's part of @p area
 */
void console_bar_paint(HWND window, HDC dc, const RECT *area);

/**
 * @brief Whether the band shows
 */
BOOL console_bar_shown(void);

/**
 * @brief Show the band or hide it, as the window's menu then says
 */
void console_bar_show(HWND window, BOOL show);

#endif /* _VIEWS_CONSOLE_BAR_H_ */
