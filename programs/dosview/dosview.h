/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#ifndef _DOSVIEW_H_
#define _DOSVIEW_H_

#include "dos_view.h"
#include "win32.h"

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1

/* What picture_look found. */
typedef enum
{
    /* No picture. */
    PictureNone,
    /* One as large as before, or larger or smaller: the second only once. */
    PictureThere,
    PictureResized
} picture_t;

/** @brief The host's block, looked at from now on */
void picture_start(const DosViewBlock *block);

/** @brief What the host's program shows by now */
picture_t picture_look(void);

/** @brief The picture's size on the screen, in the screen's pixels */
void picture_extent(int *width_out, int *height_out);

/** @brief What changed since the last time, or @p all of it, in the middle of @p window */
void picture_draw(HWND window, HDC dc, BOOL all);

/** @brief The screen as small as holds @p width by @p height, as long as this program has it */
void screen_take(int width, int height);

/** @brief The screen as it was, if it was changed */
void screen_give_back(void);

#endif /* _DOSVIEW_H_ */
