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

/* The client the text and its edge take. */
#define VIEW_CLIENT_WIDTH (VIEW_COLUMNS * VIEW_CELL_WIDTH + 2 * VIEW_EDGE)
#define VIEW_CLIENT_HEIGHT (VIEW_ROWS * VIEW_CELL_HEIGHT + 2 * VIEW_EDGE)

/**
 * @brief The window procedure of class tty
 */
LRESULT WINAPI view_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

#endif /* _VIEW_H_ */
