/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built
 * by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * The text screen a DOS program draws in video memory, shown in DOSHOST's
 * console: a copy of the active page in the console's cells, the CRTC's
 * cursor as the console's. DOSHOST only.
 */

#ifndef _VMHOST_SCREEN_H_
#define _VMHOST_SCREEN_H_

#include "win32.h"
#include "cpu.h"
#include "video.h"

/* The text a program finds at its start. */
#define SCREEN_ROWS 25
#define SCREEN_COLUMNS 80

typedef struct
{
    HANDLE output;
    /* Whether the output is a console, so video memory is shown in it. */
    BOOL shown;
    /* A parent's console, whose size and window go back at the end. */
    BOOL shared;
    /* The console's row where video memory's first row is shown. */
    SHORT top;
    COORD old_size;
    SMALL_RECT old_window;
    /* The columns and rows the console was last made for, and those of them it shows. */
    COORD asked;
    COORD shape;
    /* What the console was last given, shape's cells, and whether it holds anything yet. */
    CHAR_INFO *shadow;
    BOOL shadow_valid;
    COORD cursor;
    DWORD cursor_size;
    BOOL cursor_visible;
    BOOL cursor_valid;
} Screen;

/**
 * @brief Show video memory in @p output if it is a console: DOSHOST's own made
 *        80x25, or a parent's, whose window's cells and cursor seed video
 *        memory and the data area, of the program's size while it runs
 *
 * Video memory starts blank, every page, as the BIOS's mode 3 leaves it, and
 * a console gets its first page at once. Called before video_start, which
 * takes the cursor from the data area.
 */
void screen_start(Screen *screen, Vm *vm, HANDLE output, BOOL shared);

/**
 * @brief Give the console the card's columns and rows, what changed in them, and the cursor
 *
 * While the card shows a picture the console keeps the text it had.
 */
void screen_flush(Screen *screen, Vm *vm, const Video *video);

/**
 * @brief The program has ended: a last flush, and a parent's console as it was,
 *        scrolled up if the program's cursor went below its last row; the
 *        cursor's look stays as the program left it
 */
void screen_end(Screen *screen, Vm *vm, const Video *video);

/*
 * The console's cells and cursor as the screen's again, after a program that
 * wrote to the console itself: into video memory, the shadow, and the
 * cursor the BIOS and the CRTC keep, so the DOS program goes on below its
 * text (ADR-324).
 */
void screen_take_back(Screen *screen, Vm *vm, Video *video);

/**
 * @brief Whether the screen the console last got is blank: every cell a space
 *        in attribute 07h, wherever the cursor is
 *
 * It is what Windows 95 goes by when a DOS program ends in a window of its
 * own: a blank screen closes the window at once, and anything else keeps it,
 * a blank in another attribute or a NUL included, though they look the same
 * (D2DRAW's endings). A screen no console shows has nothing to keep.
 */
BOOL screen_blank(const Screen *screen);

#endif /* _VMHOST_SCREEN_H_ */
