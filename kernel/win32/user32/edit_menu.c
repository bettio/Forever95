/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_menu.h"
#include "libk.h"
#include "user32_internal.h"

/*
 * A text box's context menu (ADR-124), as Windows 95's EDIT shows it on
 * WM_CONTEXTMENU (Q26RBTN, edit_copy to memo_cut): the box takes the focus,
 * paints what it owes, and runs a menu of the window system's own at the
 * point, which tells it of no loop and no menu. Each item's command is the
 * message the box is then sent, Select All being EM_SETSEL(0, -1), and an
 * item is grayed by what the box can do now.
 */

#define ES_PASSWORD 0x0020U
#define ES_READONLY 0x0800U
#define TPM_RIGHTBUTTON 0x0002U
#define EDIT_MENU_SELECT_ALL 0x0401U

typedef struct EditMenuItem
{
    uint16_t id;
    const char *text;
} EditMenuItem;

static const EditMenuItem items[] = {
    {WM_UNDO, "&Undo"},
    {0, NULL},
    {WM_CUT, "Cu&t"},
    {WM_COPY, "&Copy"},
    {WM_PASTE, "&Paste"},
    {WM_CLEAR, "&Delete"},
    {0, NULL},
    {EDIT_MENU_SELECT_ALL, "Select &All"},
};

#define EDIT_MENU_ITEMS (sizeof(items) / sizeof(items[0]))

/*
 * Grayed as Q26RBTN's four states show: Undo without anything to undo, Cut,
 * Copy and Delete without a selection, Paste without text on the clipboard,
 * Select All in an empty box. A read-only box changes nothing, a password
 * box gives nothing away, and Select All with everything selected is grayed
 * (PROVISIONAL: none of the three was measured).
 */
static bool enabled(const GuiCall *call, uint16_t id, const User32EditState *state, uint32_t style)
{
    bool selection = state->start != state->end;
    bool writable = (style & ES_READONLY) == 0;
    bool readable = (style & ES_PASSWORD) == 0;
    uint32_t length = 0;

    switch (id) {
    case WM_UNDO:
        return state->can_undo && writable;
    case WM_CUT:
        return selection && writable && readable;
    case WM_COPY:
        return selection && readable;
    case WM_PASTE:
        return writable && user32_clipboard_text(call, &length) != NULL;
    case WM_CLEAR:
        return selection && writable;
    case EDIT_MENU_SELECT_ALL:
        return state->length != 0 && !(state->start == 0 && state->end == state->length);
    default:
        return false;
    }
}

static uint32_t build(const GuiCall *call, const User32EditState *state, uint32_t style)
{
    GuiMenus *menus = &user32_desktop()->menus;
    uint32_t menu = gui_menu_new(menus, call->context.pid);

    for (uint32_t index = 0; menu != 0 && index < EDIT_MENU_ITEMS; index++) {
        const EditMenuItem *item = &items[index];
        uint32_t flags = item->text == NULL
                             ? GUI_MF_SEPARATOR
                             : (enabled(call, item->id, state, style) ? 0U : GUI_MF_GRAYED);

        if (!gui_menu_append(menus, menu, flags, item->id, item->text)) {
            (void) gui_menu_destroy(menus, menu);
            menu = 0;
        }
    }

    return menu;
}

/*
 * The keyboard's request names no point: the menu opens at the middle of
 * the box (PROVISIONAL: where Windows 95 opens it then was not measured).
 */
static void place(const GuiWindow *window, uint32_t lparam, int32_t *x_out, int32_t *y_out)
{
    if (lparam == CONTEXT_FROM_KEYBOARD) {
        *x_out = window->window.left + (window->window.right - window->window.left) / 2;
        *y_out = window->window.top + (window->window.bottom - window->window.top) / 2;
        return;
    }

    *x_out = (int16_t) (lparam & 0xFFFFU);
    *y_out = (int16_t) (lparam >> 16);
}

uint32_t user32_edit_context_menu(const GuiCall *call, uint32_t hwnd, uint32_t lparam,
                                  const User32EditState *state)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !gui_op_may_block(call->op)) {
        return 0;
    }
    if (user32_desktop()->focus != hwnd) {
        user32_set_focus(call, hwnd);
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return 0;
    }

    int32_t x;
    int32_t y;
    uint32_t menu = build(call, state, window->style);

    place(window, lparam, &x, &y);
    if (menu == 0) {
        return 0;
    }

    uint32_t chosen =
        user32_track_popup_menu(call, menu, TPM_RIGHTBUTTON, x, y, NULL, hwnd, true, NULL);

    (void) gui_menu_destroy(&user32_desktop()->menus, menu);
    if (chosen == EDIT_MENU_SELECT_ALL) {
        user32_send(call, hwnd, EM_SETSEL, 0, 0xFFFFFFFFU, NULL);
    } else if (chosen != 0) {
        user32_send(call, hwnd, chosen, 0, 0, NULL);
    }

    return 0;
}
