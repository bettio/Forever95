/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_FRAME_H_
#define _GUI_FRAME_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_screen.h"
#include "user32_abi.h"

/*
 * The geometry of a top-level window's frame, as Windows 95 measured it at
 * 640x480 (Q06METR, MEASURED_OSR2). What the frame looks like is the theme's
 * business; how much room it takes decides the client rectangle a program is
 * told about, and that has to be Windows 95's. The screen's own size is
 * gui_screen.h's, which changes with the display's mode.
 */

/* SM_CXFRAME, SM_CXDLGFRAME, SM_CXBORDER. */
#define GUI_FRAME_THICK 4
#define GUI_FRAME_DIALOG 3
#define GUI_FRAME_BORDER 1

/* SM_CYMENU: a menu bar, which takes its height from the client (Q18RES). */
#define GUI_MENU_BAR_HEIGHT 19

/* SM_CYCAPTION: an 18-pixel caption and the line below it. */
#define GUI_FRAME_CAPTION 19
#define GUI_FRAME_CAPTION_BAR 18

/*
 * A tool window's small caption (WS_EX_TOOLWINDOW): SM_CYSMCAPTION, a
 * 15-pixel bar and the line below it (Q43USER adjust, i=5), with a close
 * box alone, 11 pixels square, 2 below the bar's top and 2 from the frame,
 * hit across iSmCaptionWidth, 13 (SHOTSU's tool window, run 4's shot U06).
 */
#define GUI_FRAME_SMALL_CAPTION 16
#define GUI_FRAME_SMALL_CAPTION_BAR 15
#define GUI_SMALL_CAPTION_BUTTON 11
#define GUI_SMALL_CAPTION_ZONE 13

/*
 * The caption's buttons: 16x14, 2 pixels below the caption's top, the close
 * box 2 pixels from the frame, the maximize button 2 pixels left of it and
 * minimize against that (Q15NCWIN). Each is hit across SM_CXSIZE, 18 pixels,
 * counted from the frame inwards, and the system menu's icon across 18 from
 * the left.
 */
#define GUI_CAPTION_BUTTON_WIDTH 16
#define GUI_CAPTION_BUTTON_HEIGHT 14
#define GUI_CAPTION_BUTTON_INSET 2
#define GUI_CAPTION_ZONE 18

/*
 * How big CW_USEDEFAULT makes a window, three quarters of the screen across
 * (gui_screen.h) and of the work area less 18 down: 480x342 on the whole
 * 640x480 screen (Q06METR),
 * 480x321 under Explorer's taskbar (SV4:119). How far each next one moves,
 * and how many places there are before the next goes back to 0,0: five on a
 * work area a taskbar shortens (0 to 88 on 452, SV4:105-116, SV5:25-41),
 * eight on the whole screen (PROVISIONAL: never counted under Program
 * Manager).
 */
#define GUI_DEFAULT_HEIGHT_LESS 18
#define GUI_DEFAULT_CASCADE 22
#define GUI_DEFAULT_PLACES_SHORT 5U
#define GUI_DEFAULT_PLACES_WHOLE 8U

/*
 * WM_GETMINMAXINFO's track limits, whatever the frame (Q06METR, Q15NCWIN):
 * the largest is the screen and three frames, 812x612 at 800x600 (V1's
 * Q105SWCH).
 */
#define GUI_MINMAX_MIN_TRACK_WIDTH 112
#define GUI_MINMAX_MIN_TRACK_HEIGHT 27
#define GUI_MINMAX_MAX_TRACK_MORE (3 * GUI_FRAME_THICK)

/* CW_USEDEFAULT, as CreateWindowExA receives it. */
#define GUI_USE_DEFAULT ((int32_t) 0x80000000)

/**
 * @brief The style a top-level window really has
 *
 * A top-level window that is not a pop-up always has a caption, whatever it
 * asked for, as in Win32. A child keeps the style it asked for.
 */
uint32_t gui_frame_top_level_style(uint32_t style);

/**
 * @brief The extended style a window has when a program asks for this one
 *
 * WS_EX_WINDOWEDGE is Windows 95's to set, whatever the program gives: a
 * window with WS_EX_DLGMODALFRAME has it, and so has one with a dialog frame, a
 * sizing frame or a caption (Q01CREAT), but for WS_EX_STATICEDGE, which takes
 * its place there. A window that is neither a pop-up nor a child has it always,
 * and a border alone does not bring it (Q26RBTN). Asked of Windows 95 for 952
 * windows on 2026-12-31 (gui.frame_styles).
 */
uint32_t gui_frame_ex_style(uint32_t style, uint32_t ex_style);

/**
 * @brief The style a window's frame is drawn and hit-tested by: a minimized
 * window's, without its sizing border and bars
 */
uint32_t gui_frame_shown_style(uint32_t style);

/*
 * What a frame is made of, from the outside in, as Windows 95 adds it up: a
 * raised edge for WS_EX_WINDOWEDGE, or else a sunken line for WS_EX_STATICEDGE;
 * the room that sizes the window; a border.
 */
#define GUI_FRAME_WINDOW_EDGE 2
#define GUI_FRAME_STATIC_EDGE 1
#define GUI_FRAME_SIZING 1

/** @brief Whether a frame has the raised edge, and not a sunken line */
bool gui_frame_has_window_edge(uint32_t style, uint32_t ex_style);

/**
 * @brief Whether a frame ends in a border of one pixel: one with WS_BORDER or a
 *        dialog frame, by its style or by WS_EX_DLGMODALFRAME
 */
bool gui_frame_has_border(uint32_t style, uint32_t ex_style);

/**
 * @brief A frame's width, its edges and its border together, without a client
 *        edge: 4 for a caption that can be sized, 3 for a dialog's, 1 for a
 *        border, 0 for none
 */
int32_t gui_frame_width(uint32_t style, uint32_t ex_style);

/** @brief Whether a window has a tool window's small caption: a caption and WS_EX_TOOLWINDOW */
bool gui_frame_is_small_caption(uint32_t style, uint32_t ex_style);

/** @brief The caption's height, its bar and the line below: 19, 16 for a small one, or 0 */
int32_t gui_frame_caption_height(uint32_t style, uint32_t ex_style);

/** @brief The caption's bar alone: 18, 15 for a small one, or 0 */
int32_t gui_frame_caption_bar(uint32_t style, uint32_t ex_style);

/**
 * @brief The client rectangle a window rectangle leaves for a style
 *
 * Matches Windows 95's AdjustWindowRectEx for every style measured: the
 * frame's width all round, and a caption of 19, or 16 for a tool window's
 * (Q43USER adjust). A client edge is gui_frame_client_ex's.
 */
RECT gui_frame_client(uint32_t style, uint32_t ex_style, RECT window);

/*
 * WS_EX_CLIENTEDGE: a sunken edge 2 pixels wide inside the frame and the
 * caption, around the client (Q16EDIT).
 */
#define GUI_FRAME_CLIENT_EDGE 2

/**
 * @brief The client rectangle, inside a client edge too
 */
RECT gui_frame_client_ex(uint32_t style, uint32_t ex_style, RECT window);

/**
 * @brief Where CW_USEDEFAULT puts the nth top-level window, given the work area
 */
RECT gui_frame_default_window(uint32_t nth, RECT work_area);

/**
 * @brief What WM_GETMINMAXINFO proposes for a style
 *
 * Maximized, the frame lies just off the screen, so the maximized size and
 * position follow the frame's width (Q15NCWIN: 648x488 at -4,-4 for a sizing
 * frame, 646x486 at -3,-3 for a dialog frame). The track limits do not. It is
 * the work area that is filled, not the screen: with a 28-pixel taskbar
 * Windows 95 maximized to 648x460 (the reference machine's first runs), its
 * 640x452 work area and the frame. An icon's own frame is thinner, and counts
 * for nothing here: it is opened with its window's (PROVISIONAL).
 */
MINMAXINFO gui_frame_minmax(uint32_t style, uint32_t ex_style, RECT work_area);

/** @brief Where a caption's buttons are drawn; an absent one is empty. */
typedef struct GuiCaptionButtons
{
    RECT close;
    RECT maximize;
    RECT minimize;
    /* WS_EX_CONTEXTHELP's "?" button, where a maximize button would be. */
    RECT help;
} GuiCaptionButtons;

/**
 * @brief Where a window's caption buttons are drawn, in the window's own
 *        coordinates
 *
 * A caption has buttons only with a system menu: the close box always, and
 * the maximize and minimize buttons both when the style asks for either
 * (PROVISIONAL: only both together were measured). A small caption has its
 * small close box alone (U06).
 */
GuiCaptionButtons gui_frame_caption_buttons(uint32_t style, uint32_t ex_style, RECT window);

/**
 * @brief Whether a caption shows the system menu's icon: with a system menu,
 *        but not on a dialog frame's (Q21MBOX: a message box's caption has
 *        none, its title starts at the left; CALC's dialog has one), nor on
 *        a small caption (U06). A dialog frame's does show an icon it was
 *        given: USER32 asks for one without WS_EX_DLGMODALFRAME then
 *        (user32_caption_ex_style)
 */
bool gui_frame_has_icon(uint32_t style, uint32_t ex_style);

/**
 * @brief Which part of a window a point on the screen is on, as
 *        DefWindowProcA's WM_NCHITTEST answers (Q15NCWIN)
 *
 * A sizing frame's corners reach the caption's height plus the frame along
 * both edges; a dialog frame or a border is HTBORDER all round. In the
 * caption, the system menu's icon and each button are hit across their
 * zones; a caption with no icon is caption there (PROVISIONAL: Wine's rule,
 * not measured). A maximized window answers the same.
 */
uint32_t gui_frame_hit_test(uint32_t style, uint32_t ex_style, RECT window, RECT client, int32_t x,
                            int32_t y);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_FRAME_H_ */
