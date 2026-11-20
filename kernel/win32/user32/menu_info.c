/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * Where a menu's items are, as Windows 95 answers it (Q82MEX rct, mfp, hil).
 * A window's own menu bar answers in screen coordinates. Any other menu
 * answers in its open window's client coordinates, offset by the client
 * origin of the window the caller names, wherever that window is; a menu no
 * window shows answers an empty rectangle at that origin. The last error is
 * never set.
 */

#include "user32.h"

#include "gui_font.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

#define MF_BYPOSITION 0x0400U
#define MF_HILITE 0x0080U

/* MenuItemFromPoint's answer for a point on no item. */
#define NO_ITEM 0xFFFFFFFFU

/* The window showing @p menu, or NULL when it is not open. */
static const GuiWindow *window_showing(uint32_t menu)
{
    GuiWindows *windows = &user32_desktop()->windows;
    uint32_t cursor = 0;

    for (const GuiWindow *window = gui_window_next(windows, &cursor); window != NULL;
         window = gui_window_next(windows, &cursor)) {
        if (user32_is_menu_window(window) && window->visible && window->control_state == menu) {
            return window;
        }
    }

    return NULL;
}

/* Where item @p position is, in the space the caller names (see above). */
static bool item_rect(const GuiWindow *window, uint32_t handle, uint32_t position, RECT *rect_out)
{
    const GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, handle);
    GfxFace face = gui_font_interface_face(GuiFontMenu);

    if (menu == NULL || position >= menu->count) {
        return false;
    }
    if (window->menu == handle) {
        *rect_out = gui_menu_bar_item(menu, user32_menu_bar_rect(window), position, &face,
                                      (window->class_style & CS_BYTEALIGNCLIENT) != 0);
        return true;
    }

    const GuiWindow *open = window_showing(handle);
    RECT origin = {window->client.left, window->client.top, window->client.left,
                   window->client.top};

    if (open == NULL) {
        *rect_out = origin;
        return true;
    }

    RECT item = gui_menu_popup_item(menu, open->window, position);

    *rect_out =
        gui_rect_offset(item, origin.left - open->client.left, origin.top - open->client.top);

    return true;
}

/* A NULL or dead window is FALSE, the rectangle left as it was. */
BOOL WINAPI u32_GetMenuItemRect(DWORD hWnd, DWORD hMenu, DWORD uItem, RECT *lprcItem)
{
    GuiCall call;
    RECT rect;
    bool found = false;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        found = item_rect(window, hMenu, uItem, &rect);
    }

    gui_gateway_leave(&call);

    if (found && !process_copy_out(lprcItem, &rect, sizeof(rect))) {
        found = false;
    }

    return found ? TRUE : FALSE;
}

/* The item whose rectangle, as GetMenuItemRect gives it, holds the point, or -1. */
LONG WINAPI u32_MenuItemFromPoint(DWORD hWnd, DWORD hMenu, LONG x, LONG y)
{
    GuiCall call;
    uint32_t found = NO_ITEM;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    const GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, hMenu);

    for (uint32_t position = 0; window != NULL && menu != NULL && position < menu->count;
         position++) {
        RECT rect;

        if (item_rect(window, hMenu, position, &rect) && x >= rect.left && x < rect.right &&
            y >= rect.top && y < rect.bottom) {
            found = position;
            break;
        }
    }

    gui_gateway_leave(&call);

    return (LONG) found;
}

/*
 * The item's MF_HILITE set or cleared, by position or command, and a
 * window's own bar drawn again. Any menu takes it, not only the window's
 * bar, and an item that is not there answers TRUE all the same; only a
 * window that is not there is FALSE (Q82MEX hil). Drawing the window's bar
 * with the highlight follows the flag (PROVISIONAL).
 */
BOOL WINAPI u32_HiliteMenuItem(DWORD hWnd, DWORD hMenu, DWORD uIDHiliteItem, DWORD uHilite)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpMenu);

    GuiWindow *window = user32_window(hWnd);
    GuiMenuPlace place;

    if (window != NULL) {
        answer = TRUE;
        if (gui_menu_locate(&user32_desktop()->menus, hMenu, uIDHiliteItem,
                            (uHilite & MF_BYPOSITION) != 0, &place)) {
            GuiMenuItem *item = &place.menu->items[place.position];
            uint32_t before =
                window->menu_highlight != 0 ? window->menu_highlight - 1U : GUI_MENU_NO_POSITION;

            item->flags = (uHilite & MF_HILITE) != 0 ? item->flags | GUI_MF_HILITE
                                                     : item->flags & ~GUI_MF_HILITE;
            if (window->menu == hMenu && place.menu->handle == hMenu) {
                uint32_t reached = (uHilite & MF_HILITE) != 0 ? place.position
                                   : before == place.position ? GUI_MENU_NO_POSITION
                                                              : before;

                window->menu_highlight = reached != GUI_MENU_NO_POSITION ? reached + 1U : 0;
                user32_paint_menu_bar(&call, hWnd, before, reached);
            }
        }
    }

    gui_gateway_leave(&call);

    return answer;
}
