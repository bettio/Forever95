/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_MDI_H_
#define _GUI_MDI_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_scrollbar.h"
#include "gui_text_store.h"
#include "user32_abi.h"

/*
 * What Windows 95's multiple document interface reckons with no window in
 * sight (Q40MDI and Q41MDIB; PROVISIONAL where they are silent): where a new
 * child goes, what the Window menu and the frame's title say, and what a
 * client's scroll bars range over. Pure, so the host can hold each to the
 * traces.
 */

/* The children a Window menu lists; the tenth's line stands for all the others. */
#define GUI_MDI_LISTED 9U

/* The frame's title has 159 characters at most, whatever the child's adds. */
#define GUI_MDI_TITLE_SIZE 160U

/* A line's mnemonic, number and space, then a title of 160 characters, its &s doubled. */
#define GUI_MDI_LINE_SIZE 164U

/*
 * What an MDI frame's client window keeps of its children, which are its own
 * windows: their ids, counted from the first one's, are the order the Window
 * menu lists them in.
 */
typedef struct GuiMdiClient
{
    /* The window is a client, whatever class it is of: MDICLIENT's procedure made it. */
    bool made;
    /* The scroll bars it was made with, the only ones its children can bring back. */
    bool across;
    bool down;
    /* It has posted itself the word to see to its scroll bars, and not taken it yet. */
    bool bars_asked;
    /* It is moving its children itself: that asks for no scroll bars. */
    bool moving;
    /* A maximized child is taking the place of another. */
    bool replacing;
    uint16_t first_id;
    /* The active child, or 0. */
    uint32_t active;
    /* The maximized child, whose menu and buttons are in the frame's menu bar, or 0. */
    uint32_t maximized;
    /* The frame's own title: its text is made of that and the maximized child's. */
    GuiTextRun title;
    /* The menu its children are listed in, or 0. */
    uint32_t window_menu;
    /* How many children it counts: one destroyed behind its back stays counted (Q40MDI outside). */
    uint32_t children;
    /* How many it ever had: the next one's place follows from it. */
    uint32_t placed;
} GuiMdiClient;

/* A client's scroll bar as its children need it, in units of eight pixels, its position 0. */
typedef struct
{
    bool shown;
    int32_t min;
    int32_t max;
    int32_t page;
} GuiMdiBar;

typedef struct
{
    GuiMdiBar across;
    GuiMdiBar down;
} GuiMdiBars;

/**
 * @brief Where a child that names no place or no size of its own goes in a
 *        client of @p width by @p height, as the last window of a cascade of
 *        @p placed + 1 (Q40MDI places: 482x244 at 0,0, 22,22 and 44,44 in
 *        592x354; Q41MDIB: at 0,0 again after six)
 */
RECT gui_mdi_default_place(int32_t width, int32_t height, uint32_t placed);

/**
 * @brief The text of a line of the Window menu's list: "&1 title", an & in
 *        the title doubled to show as one
 *
 * @param line The line, from 0, below GUI_MDI_LISTED
 * @param[out] out GUI_MDI_LINE_SIZE bytes
 */
void gui_mdi_line_text(char *out, uint32_t line, const char *title);

/**
 * @brief The frame's title while a child is maximized: "own - [child]", as
 *        much of the child's as fits (Q41MDIB max)
 *
 * It is the frame's own alone without a child's, or with no room for one, and
 * nothing at all for a frame with no title.
 *
 * @param[out] out GUI_MDI_TITLE_SIZE bytes
 */
void gui_mdi_frame_title(char *out, const char *own, const char *child);

/**
 * @brief The scroll bars a client needs for its children (Q40MDI bars and
 *        bars2)
 *
 * None while every child is inside. Otherwise they range over the client and
 * all of its children together: a bar shows when that is larger than the room
 * the other one leaves.
 *
 * @param width The client's, with the room of the bars it shows now
 * @param height The same
 * @param children The smallest rectangle around its visible children, from
 *                 its corner; an empty one with a maximized child, which
 *                 needs no bars
 * @param across Whether it may show a horizontal bar
 * @param down Whether it may show a vertical one
 */
GuiMdiBars gui_mdi_bars(int32_t width, int32_t height, RECT children, bool across, bool down);

/**
 * @brief Where a client's bar goes for WM_HSCROLL's or WM_VSCROLL's @p code,
 *        never past its last page: a line is three units, and a thumb still
 *        held moves nothing
 *
 * @param thumb Where SB_THUMBPOSITION let go of it
 */
int32_t gui_mdi_scrolled(const GuiScrollBar *bar, uint32_t code, int32_t thumb);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_MDI_H_ */
