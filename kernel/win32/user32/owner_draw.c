/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_font.h"
#include "process.h"
#include "text.h"
#include "user32_internal.h"

/*
 * What an owner-drawn control or menu item asks its owner. Each structure
 * travels on the program's stack, lParam pointing at it, and what the owner
 * wrote into it is read back from there (ADR-152). Windows 95 leaves some
 * fields as they happened to be: a fixed box's WM_MEASUREITEM item and
 * value, an owner-drawn button's or static's item. Here they are 0.
 */

bool user32_measure_item(const GuiCall *call, uint32_t owner, uint32_t id, MEASUREITEMSTRUCT *item)
{
    uint32_t address = 0;

    if (owner == 0 ||
        !user32_send_with(call, owner, WM_MEASUREITEM, id, item, sizeof(*item), &address, NULL)) {
        return false;
    }

    return process_copy_in(item, (const void *) (uintptr_t) address, sizeof(*item));
}

void user32_draw_item(const GuiCall *call, uint32_t owner, const DRAWITEMSTRUCT *item)
{
    if (owner != 0) {
        (void) user32_send_with(call, owner, WM_DRAWITEM, item->CtlID, item, sizeof(*item), NULL,
                                NULL);
    }
}

int32_t user32_compare_items(const GuiCall *call, uint32_t owner, const COMPAREITEMSTRUCT *item)
{
    uint32_t answer = 0;

    if (owner != 0) {
        (void) user32_send_with(call, owner, WM_COMPAREITEM, item->CtlID, item, sizeof(*item), NULL,
                                &answer);
    }

    return (int32_t) answer;
}

void user32_delete_item(const GuiCall *call, uint32_t owner, const DELETEITEMSTRUCT *item)
{
    if (owner != 0) {
        (void) user32_send_with(call, owner, WM_DELETEITEM, item->CtlID, item, sizeof(*item), NULL,
                                NULL);
    }
}

/*
 * A menu's owner-drawn items asked their size, one structure shared by them
 * all: each is asked with the width the item before was given and the menu
 * font's height (Q39ODRAW mi: itemWidth 60 then 70, itemHeight 13 each
 * time). Without @p again only the items never asked are, as a menu bar's
 * are asked once (Q39ODRAW menu_bar: inside SetMenu's WM_NCCALCSIZE, not
 * DrawMenuBar's), and a popup's at its first open (Q82MDRW odraw2). A popup
 * item is named by the menu it opens (82D:110-125).
 */
void user32_menu_measure(const GuiCall *call, uint32_t owner, uint32_t handle, bool again)
{
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    MEASUREITEMSTRUCT item = {ODT_MENU, 0, 0, 0, 0, 0};

    for (uint32_t position = 0;; position++) {
        GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, handle);

        if (menu == NULL || position >= menu->count) {
            return;
        }

        GuiMenuItem *entry = &menu->items[position];

        if (!gui_menu_owner_drawn(entry) || (entry->measured && !again)) {
            continue;
        }
        item.itemID = entry->submenu != 0 ? entry->submenu : entry->id;
        item.itemHeight = (uint32_t) gfx_face_height(&face);
        item.itemData = entry->data;
        if (!user32_measure_item(call, owner, 0, &item)) {
            return;
        }

        menu = gui_menu_find(&user32_desktop()->menus, handle);
        if (menu == NULL || position >= menu->count) {
            return;
        }
        entry = &menu->items[position];
        entry->drawn_width = (uint16_t) (item.itemWidth < 0xFFFFU ? item.itemWidth : 0xFFFFU);
        entry->drawn_height = (uint16_t) (item.itemHeight < 0xFFFFU ? item.itemHeight : 0xFFFFU);
        entry->measured = true;
    }
}

/*
 * An owner-drawn menu item drawn by its owner, in a DC of the caller's on
 * @p hwnd whose (0, 0) is at @p origin on the screen and which draws only
 * within @p clip: the menu bar's window, from its top left (Q39ODRAW
 * menu_bar: rc=39,23,131,41), or a popup's window, from inside its frame
 * (menu_popup: rc=0,0,92,20). The item is named by its command and value,
 * and the menu by its handle where a control names its window.
 */
void user32_draw_menu_item(const GuiCall *call, const User32MenuDraw *draw)
{
    const GuiMenu *menu = gui_menu_find(&user32_desktop()->menus, draw->menu);

    if (menu == NULL || draw->position >= menu->count ||
        !gui_menu_owner_drawn(&menu->items[draw->position])) {
        return;
    }

    const GuiMenuItem *entry = &menu->items[draw->position];
    GuiDc *dc = gui_dc_create(&user32_desktop()->dcs, call->context.pid, call->context.tid,
                              draw->hwnd, draw->origin.x, draw->origin.y, draw->clip);

    if (dc == NULL) {
        return;
    }

    uint32_t hdc = dc->hdc;
    /* A grayed item is disabled too (Q82MDRW: ODS_GRAYED|ODS_DISABLED). */
    uint32_t state = (draw->selected ? ODS_SELECTED : 0U) |
                     ((entry->flags & GUI_MF_GRAYED) != 0 ? ODS_GRAYED | ODS_DISABLED : 0U) |
                     ((entry->flags & GUI_MF_DISABLED) != 0 ? ODS_DISABLED : 0U) |
                     ((entry->flags & GUI_MF_CHECKED) != 0 ? ODS_CHECKED : 0U);
    DRAWITEMSTRUCT item = {ODT_MENU,
                           0,
                           entry->submenu != 0 ? entry->submenu : entry->id,
                           draw->action,
                           state,
                           draw->menu,
                           hdc,
                           gui_rect_offset(draw->rect, -draw->origin.x, -draw->origin.y),
                           entry->data};

    user32_draw_item(call, draw->owner, &item);
    gui_dc_free(&user32_desktop()->dcs, hdc);
}
