/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_MENU_CASCADE_H_
#define _GUI_MENU_CASCADE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * Where Windows 95 opens a menu's levels (Q82MENU, Q82MDRW; the digest
 * specs/win95-menus-measured.md, "Placement"). Everything is in screen
 * coordinates.
 */

/* A submenu's left edge from its parent's right, and its top from its item's (82:66). */
#define GUI_MENU_CASCADE_OVERLAP 6
#define GUI_MENU_CASCADE_RISE 3
/* A submenu opened to the left ends this far inside its parent's left edge (82:535). */
#define GUI_MENU_CASCADE_LEFT_OVERLAP 3

/**
 * @brief Where a submenu @p width by @p height opens beside its parent level
 *
 * To the right, its left 6 pixels inside the parent's right edge and its
 * top 3 above the item's; when it does not fit there, or when a level above
 * it opened to the left (@p leftward), to the left, its right edge 3 pixels
 * inside the parent's left. When it does not fit below, its bottom is 3
 * pixels under the item's, so its last item lines up with the item. It is
 * not moved further (PROVISIONAL: a level that fits neither way).
 *
 * @param[in,out] leftward Whether the levels above went left; set when this one does
 */
RECT gui_menu_cascade_place(RECT parent, RECT item, int32_t width, int32_t height, RECT screen,
                            bool *leftward);

/**
 * @brief Where a menu bar's item opens its popup
 *
 * Under the item, at its left; above it, its bottom on the item's top, when
 * it does not fit under; at the screen's top when it fits neither way, with
 * no scrolling (82:943, 82D:334). It is moved in from the screen's right
 * edge (PROVISIONAL).
 */
RECT gui_menu_cascade_drop(RECT item, int32_t width, int32_t height, RECT screen);

/**
 * @brief TrackPopupMenuEx's level 1, @p rect already aligned to its point,
 *        kept on the screen
 *
 * With TPMPARAMS (@p exclude) a popup that runs off the screen goes to the
 * excluded rectangle's far side on its axis: with TPM_VERTICAL (@p
 * vertical) one running off the bottom ends on the rectangle's top,
 * otherwise one running off the right ends on its left with its top kept
 * (82:621, 756, 789). Then, as without, it is moved in from the screen's
 * edges, never flipped (82:723, 867, 900).
 */
RECT gui_menu_cascade_track(RECT rect, const RECT *exclude, bool vertical, RECT screen);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_MENU_CASCADE_H_ */
