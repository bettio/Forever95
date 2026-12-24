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
 * The pictures a DOS program draws, on the screen: the card's memory shared
 * with DOSVIEW.EXE, a windowed program that shows it and gives the keys and
 * the mouse back (ADR-360). DOSHOST only.
 */

#ifndef _VMHOST_VIEWER_H_
#define _VMHOST_VIEWER_H_

#include <stdbool.h>
#include <stdint.h>

#include "dos_view.h"
#include "picture.h"
#include "win32.h"

typedef struct
{
    HANDLE mapping;
    DosViewBlock *block;
    /* DOSVIEW.EXE, while it runs; whether it was started, or could not be. */
    HANDLE process;
    BOOL started;
    /* It looks for the console's window still, by the mark at the title's end. */
    BOOL looking;
    /* The console's title, without that mark. */
    char title[DOS_VIEW_TITLE];
    /* Whether the console is this program's own, whose window goes when it ends. */
    BOOL console_ends;
} Viewer;

/**
 * @brief Memory for the card, shared with a viewer that comes later
 *
 * @return @p size bytes of zeroes, or NULL when there is none to have
 */
uint8_t *viewer_memory(Viewer *viewer, uint32_t size);

/** @brief The DOS program's 64 KB at A000h: that memory's from @p offset on, or its own */
bool viewer_window(Viewer *viewer, uint32_t offset);

/**
 * @brief What the card shows now, NULL for no picture: the viewer is told what
 *        changed, and started for the first picture
 *
 * @param console Whether the console has a window, which makes room for the picture
 */
void viewer_show(Viewer *viewer, const Picture *picture, const Vga *card, BOOL console);

/** @brief The console's title from now on, and the picture's window's */
void viewer_title(Viewer *viewer, const char *title);

/** @brief Whether the picture is in a window, which stays when its program ends */
BOOL viewer_windowed(const Viewer *viewer);

/** @brief The next key or movement the viewer gives back; FALSE for none */
BOOL viewer_record(Viewer *viewer, INPUT_RECORD *record_out);

/**
 * @brief Whether the viewer has gone and left the console's window hidden: then
 *        the program has nothing to be seen in, and nobody can close it
 */
BOOL viewer_gone(Viewer *viewer);

/** @brief The program has ended. @p console_ends when its console goes with it. */
void viewer_end(Viewer *viewer, BOOL console_ends);

/** @brief The program has ended, its picture in a window: that stays, and nothing is in it */
void viewer_finish(Viewer *viewer);

/** @brief Until the viewer has gone, and its window with it */
void viewer_wait(const Viewer *viewer);

#endif /* _VMHOST_VIEWER_H_ */
