/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_ARRANGE_H_
#define _GUI_ARRANGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_region.h"

/*
 * Where CascadeWindows, TileWindows and SHELL32's ArrangeWindows put a set
 * of windows, as Windows 95 does (Q80SHL arrange): pure, so the host can hold
 * each to the probe's samples. The callers choose the windows, restore the
 * maximized ones and move them.
 */

/* What an arrangement does with one window of its list. */
typedef enum
{
    /* Moved and sized to its place. */
    GuiArrangeSized,
    /* Moved to its place's corner, its size kept: it has no sizing border. */
    GuiArrangeMoved,
    /* Restored to where it was, though it takes a place (a maximized window). */
    GuiArrangeRestored,
    /* Left where it is and taking no place: minimized, hidden, or disabled and skipped. */
    GuiArrangeLeft
} gui_arrange_kind_t;

/* One window of a cascade or tile: what is done with it, and where it goes. */
typedef struct
{
    gui_arrange_kind_t kind;
    RECT rect;
} GuiArrangeSlot;

/*
 * Each window's step from the last: SM_CYCAPTION and SM_CYFRAME less one,
 * Windows 3.1's MDI cascade's, 22 pixels here (Q80SHL arrange: cas, pcas).
 */
#define GUI_CASCADE_STEP 22

/**
 * @brief CascadeWindows: the list's last window first, each one a step down
 * and right of the last, as many steps as the area's height holds three
 * times over before starting again at its corner, every sized window the
 * area less that many steps (Q80SHL arrange: cas, casr, cassk, pcas)
 *
 * @param slots The windows in their list's order; each one's kind is the
 * caller's, its rect is written for every window that takes a place
 * @return How many windows take a place
 */
uint32_t gui_arrange_cascade(RECT area, GuiArrangeSlot *slots, uint32_t count);

/**
 * @brief TileWindows: the windows that take a place in columns of the square
 * root of their number, the last column taking the rest, each filled from the
 * top, in the list's order (Q80SHL arrange: tih, tihr, tiv, tivr, tivsk,
 * ptiv). MDITILE_HORIZONTAL swaps rows and columns.
 *
 * @return How many windows take a place
 */
uint32_t gui_arrange_tile(RECT area, bool horizontal, GuiArrangeSlot *slots, uint32_t count);

/**
 * @brief Whether the icon at @p a takes its place before the one at @p b, as
 * ArrangeIconicWindows puts them back: by the row they are nearest to, the
 * lowest first, then from the left; neither does when both are alike
 *
 * @param height The height of the area they lie in, their corners told from its own
 */
bool gui_arrange_icon_first(POINT a, POINT b, int32_t height);

/**
 * @brief Where the icon that takes its place after @p index others goes: along
 * the area's bottom from the left, as many to a row as it holds whole, and
 * one at least, the next row above
 */
POINT gui_arrange_icon_place(RECT area, uint32_t index);

/* One window of SHELL32's ArrangeWindows, and what its layout makes of it. */
typedef struct
{
    RECT rect;
    /* It holds another window whole, and stays out of the others' way. */
    bool covers;
    /* The edges that have met another's: across and down, the first and the second of each. */
    bool settled[2][2];
} GuiArrangeEntry;

/**
 * @brief SHELL32 #184 ArrangeWindows' layout: windows that lie over each other
 * part, and then each fills @p area as far as nothing is in its way
 *
 * Two windows that overlap meet in the middle of their two facing edges, or at
 * one of these edges where the middle runs into a third window (Q80SHL arrange:
 * aw0, aw0r, aw1r, paw). One that holds another whole is in nobody's way. The
 * order in which the pairs are taken, the way in which two part, and that a
 * window can end without a width or a height are PROVISIONAL.
 *
 * @param entries The windows' rectangles in, where they go out; all else 0
 */
void gui_arrange_layout(GuiArrangeEntry *entries, uint32_t count, RECT area);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_ARRANGE_H_ */
