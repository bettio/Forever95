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
    /* One as before, or of another size or kind: the second only once. */
    PictureThere,
    PictureResized
} picture_t;

/* What a window has of the picture. */
typedef enum
{
    /* The picture. */
    PictureDrawn,
    /* Nothing, for only the whole screen shows this one. */
    PictureWholeOnly,
    /* Nothing, for its program has ended. */
    PictureFinished
} picture_kind_t;

/** @brief The host's block, looked at from now on */
void picture_start(const DosViewBlock *block);

/** @brief What the host's program shows by now */
picture_t picture_look(void);

/** @brief What a window has of it */
picture_kind_t picture_kind(void);

/** @brief The picture's size on the screen, in the screen's pixels */
void picture_extent(int *width_out, int *height_out);

/** @brief The picture's pixel at @p x, @p y of that size, or the nearest to there */
void picture_pixel(int x, int y, int *x_out, int *y_out);

/** @brief What changed since the last time, the picture's corner at @p left, @p top */
void picture_draw(HDC dc, int left, int top);

/** @brief All of it as it was drawn last, for a window that lost some of it */
void picture_paint(HDC dc, int left, int top);

/** @brief Nothing of it is on the screen: the next picture_draw draws it all */
void picture_lost(void);

/** @brief The records for the host's program go into @p block from now on */
void records_start(DosViewBlock *block);

/** @brief A record for the host's program; FALSE when there is no room for it */
BOOL records_put(const INPUT_RECORD *record);

/** @brief The buttons a mouse message's @p wparam has down, as a record has them */
DWORD records_buttons_in(WPARAM wparam);

/** @brief The buttons the host's program has been told of */
DWORD records_buttons(void);

/** @brief The mouse went @p x and @p y, or with DOS_VIEW_PLACE is there, the buttons @p now down */
void records_mouse(int x, int y, DWORD now, DWORD flags);

/** @brief Every key and button the program holds down, let go */
void records_let_go(void);

/** @brief The box the console's window has open, which this program's waits for; 0 for none */
HWND console_box(void);

/** @brief The picture's pane in @p window and the band above it, as @p console has one, unseen */
BOOL frame_create(HWND window, HINSTANCE instance, HWND console);

/** @brief The pane and the band shown, the band if the console's is, or both hidden */
void frame_show(HWND window, BOOL show);

/** @brief The pane and its scroll bars made to fit the window and the picture */
void frame_layout(HWND window);

/** @brief The pane to be painted, for what it shows is another thing */
void frame_refresh(void);

/** @brief What changed in the picture, into the pane */
void frame_draw(void);

/** @brief Whether a message of @p window was the frame's, and its answer */
BOOL frame_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam, LRESULT *answer_out);

/** @brief The screen as small as holds @p width by @p height, as long as this program has it */
void screen_take(int width, int height);

/** @brief The screen as it was, if it was changed */
void screen_give_back(void);

#endif /* _DOSVIEW_H_ */
