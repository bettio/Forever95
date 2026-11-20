/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Menus a program builds and changes at run time, rather than loads from a
 * template: made empty, filled item by item, set on a window and taken off
 * it, as Q29BASE measured. A menu or window that is not there is answered
 * with FALSE and leaves the last error alone.
 */

#include "user32.h"

#include "abi.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

#define MF_BITMAP 0x0004U
#define MF_OWNERDRAW 0x0100U

#define MIIM_STATE 0x0001U
#define MIIM_ID 0x0002U
#define MIIM_SUBMENU 0x0004U
#define MIIM_CHECKMARKS 0x0008U
#define MIIM_TYPE 0x0010U
#define MIIM_DATA 0x0020U
/* Every mask Windows 95 knows; MIIM_STRING and the others came later and are refused (Q82MEX). */
#define MIIM_KNOWN 0x003FU
/* The fields that come back cut to 16 bits when not asked for. */
#define LOW_WORD 0xFFFFU

static uint32_t make(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMenu);

    uint32_t handle = gui_menu_new(&user32_desktop()->menus, call.context.pid);

    gui_gateway_leave(&call);

    return handle;
}

DWORD WINAPI u32_CreateMenu(void)
{
    return make();
}

DWORD WINAPI u32_CreatePopupMenu(void)
{
    return make();
}

BOOL WINAPI u32_IsMenu(DWORD hMenu)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    BOOL menu = gui_menu_find(&user32_desktop()->menus, hMenu) != NULL ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return menu;
}

/*
 * An item's new text: a string, or nothing for a separator, a bitmap or owner
 * draw, whose lpNewItem is the item's value instead.
 */
static bool item_text(uint32_t flags, const char *lpNewItem, char *text, uint32_t text_size)
{
    text[0] = '\0';
    if ((flags & (GUI_MF_SEPARATOR | MF_BITMAP | MF_OWNERDRAW)) != 0 || lpNewItem == NULL) {
        return true;
    }

    return process_user_string(text, text_size, lpNewItem) == UserAccessOk;
}

/*
 * Where a new item goes: by position in the menu itself, past the end
 * meaning the end; by command, before that command's item in whichever
 * menu under it holds it, or at the menu's own end when no item has it
 * (Q29BASE ins_missing).
 */
static void insert_place(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags,
                         uint32_t *menu_out, uint32_t *position_out)
{
    GuiMenuPlace place;

    *menu_out = handle;
    *position_out = (flags & GUI_MF_BYPOSITION) != 0 ? item : GUI_MENU_ITEMS;
    if ((flags & GUI_MF_BYPOSITION) == 0 && gui_menu_locate(menus, handle, item, false, &place)) {
        *menu_out = place.menu->handle;
        *position_out = place.position;
    }
}

/* A separator is made grayed and disabled, whatever the call said (Q29BASE file). */
static uint32_t item_flags(uint32_t flags)
{
    flags &= ~GUI_MF_BYPOSITION;

    return (flags & GUI_MF_SEPARATOR) != 0 ? flags | GUI_MF_ENABLE_MASK : flags;
}

static BOOL insert(DWORD hMenu, DWORD uPosition, DWORD uFlags, DWORD uIDNewItem,
                   const char *lpNewItem)
{
    GuiCall call;
    char text[GUI_MENU_TEXT_SIZE];
    BOOL inserted = FALSE;

    if (!item_text(uFlags, lpNewItem, text, sizeof(text))) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpMenu);

    GuiMenus *menus = &user32_desktop()->menus;
    uint32_t menu = 0;
    uint32_t position = 0;
    bool popup = (uFlags & GUI_MF_POPUP) != 0;

    if (gui_menu_find(menus, hMenu) != NULL) {
        insert_place(menus, hMenu, uPosition, uFlags, &menu, &position);
        inserted = gui_menu_insert(menus, menu, position, item_flags(uFlags),
                                   popup ? 0 : (uint16_t) uIDNewItem, popup ? uIDNewItem : 0, text,
                                   (uint32_t) (uintptr_t) lpNewItem)
                       ? TRUE
                       : FALSE;
    }

    gui_gateway_leave(&call);

    return inserted;
}

BOOL WINAPI u32_AppendMenuA(DWORD hMenu, DWORD uFlags, DWORD uIDNewItem, const char *lpNewItem)
{
    return insert(hMenu, GUI_MENU_ITEMS, uFlags | GUI_MF_BYPOSITION, uIDNewItem, lpNewItem);
}

BOOL WINAPI u32_InsertMenuA(DWORD hMenu, DWORD uPosition, DWORD uFlags, DWORD uIDNewItem,
                            const char *lpNewItem)
{
    return insert(hMenu, uPosition, uFlags, uIDNewItem, lpNewItem);
}

BOOL WINAPI u32_ModifyMenuA(DWORD hMnu, DWORD uPosition, DWORD uFlags, DWORD uIDNewItem,
                            const char *lpNewItem)
{
    GuiCall call;
    char text[GUI_MENU_TEXT_SIZE];
    BOOL modified = FALSE;

    if (!item_text(uFlags, lpNewItem, text, sizeof(text))) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpMenu);

    GuiMenus *menus = &user32_desktop()->menus;
    GuiMenuPlace place;
    bool popup = (uFlags & GUI_MF_POPUP) != 0;

    if (gui_menu_locate(menus, hMnu, uPosition, (uFlags & GUI_MF_BYPOSITION) != 0, &place) &&
        gui_menu_modify(menus, place, item_flags(uFlags), popup ? 0 : (uint16_t) uIDNewItem,
                        popup ? uIDNewItem : 0, text, (uint32_t) (uintptr_t) lpNewItem)) {
        modified = TRUE;
    }

    gui_gateway_leave(&call);

    return modified;
}

static BOOL take_out(DWORD hMenu, DWORD uPosition, DWORD uFlags, bool destroy)
{
    GuiCall call;
    BOOL taken = FALSE;

    gui_gateway_enter(&call, GuiOpMenu);

    GuiMenus *menus = &user32_desktop()->menus;
    GuiMenuPlace place;

    if (gui_menu_locate(menus, hMenu, uPosition, (uFlags & GUI_MF_BYPOSITION) != 0, &place)) {
        gui_menu_take_out(menus, place, destroy);
        taken = TRUE;
    }

    gui_gateway_leave(&call);

    return taken;
}

/* The popup the item opens is destroyed with it. */
BOOL WINAPI u32_DeleteMenu(DWORD hMenu, DWORD uPosition, DWORD uFlags)
{
    return take_out(hMenu, uPosition, uFlags, true);
}

/* The popup the item opens outlives it, for the program to use again or destroy. */
BOOL WINAPI u32_RemoveMenu(DWORD hMenu, DWORD uPosition, DWORD uFlags)
{
    return take_out(hMenu, uPosition, uFlags, false);
}

BOOL WINAPI u32_SetMenuDefaultItem(DWORD hMenu, DWORD uItem, DWORD fByPos)
{
    GuiCall call;
    BOOL set = FALSE;

    gui_gateway_enter(&call, GuiOpMenu);

    GuiMenus *menus = &user32_desktop()->menus;
    GuiMenuPlace place;

    if (gui_menu_locate(menus, hMenu, uItem, fByPos != 0, &place) && place.menu->handle == hMenu) {
        gui_menu_set_default(place);
        set = TRUE;
    }

    gui_gateway_leave(&call);

    return set;
}

/*
 * The window's menu bar is replaced, and its frame made again in place so
 * the client gives the bar its room or takes it back. The menu that was
 * there is not destroyed. Only a top-level window of the caller's has one.
 */
BOOL WINAPI u32_SetMenu(DWORD hWnd, DWORD hMenu)
{
    GuiCall call;
    BOOL set = FALSE;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_tid == call.context.tid && window->parent == 0 &&
        (hMenu == 0 || gui_menu_find(&user32_desktop()->menus, hMenu) != NULL)) {
        window->menu = hMenu;
        user32_reframe(&call, hWnd);
        set = TRUE;
    }

    gui_gateway_leave(&call);

    return set;
}

/*
 * The window's frame is made again where it is, as a SWP_FRAMECHANGED
 * SetWindowPos would, which draws the bar with it (Q29BASE drawbar).
 */
BOOL WINAPI u32_DrawMenuBar(DWORD hWnd)
{
    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_tid == call.context.tid) {
        user32_reframe(&call, hWnd);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/*
 * Copy the item's text into the program's buffer, as much as fits, and tell
 * its length. A line, a picture and an owner-drawn item have none: a
 * picture's dwTypeData is its bitmap, the others' 0 (Q82MEX scr; an
 * AppendMenuA owner-drawn item's is PROVISIONAL).
 */
static void copy_text(const GuiMenuItem *item, MENUITEMINFOA *info)
{
    uint32_t length = (uint32_t) strlen(item->text);

    if ((item->flags & (GUI_MF_SEPARATOR | GUI_MF_BITMAP | GUI_MF_OWNERDRAW)) != 0) {
        info->dwTypeData = (item->flags & GUI_MF_BITMAP) != 0 ? item->bitmap : 0;
        info->cch = 0;
        return;
    }

    if (info->dwTypeData == 0 || info->cch == 0) {
        info->cch = length;
        return;
    }

    uint32_t copied = length < info->cch - 1 ? length : info->cch - 1;
    char text[GUI_MENU_TEXT_SIZE];

    memcpy(text, item->text, copied);
    text[copied] = '\0';
    if (process_copy_out((void *) (uintptr_t) info->dwTypeData, text, copied + 1)) {
        info->cch = copied;
    }
}

/*
 * fType is cleared whatever is asked for, even when the call fails, and is
 * written back then too (Q29BASE mii); a size other than the structure's is
 * refused, and so is a mask past Windows 95's six. Some fields come back cut
 * to their low words when not asked for, whatever the answer; dwItemData,
 * dwTypeData and cch are left alone (Q82MEX xm). By command it looks into
 * every popup, and finds an extended popup item by its own id.
 */
BOOL WINAPI u32_GetMenuItemInfoA(DWORD hMenu, DWORD uItem, BOOL fByPosition, MENUITEMINFOA *lpmii)
{
    GuiCall call;
    MENUITEMINFOA info;
    BOOL found = FALSE;

    if (!process_copy_in(&info, lpmii, sizeof(info))) {
        return FALSE;
    }
    info.fType = 0;
    info.fState &= LOW_WORD;
    info.wID &= LOW_WORD;
    info.hSubMenu &= LOW_WORD;
    info.hbmpChecked &= LOW_WORD;
    info.hbmpUnchecked &= LOW_WORD;

    gui_gateway_enter(&call, GuiOpQuery);

    GuiMenuPlace place;

    if (info.cbSize == sizeof(info) && (info.fMask & ~MIIM_KNOWN) == 0 &&
        gui_menu_locate(&user32_desktop()->menus, hMenu, uItem, fByPosition != FALSE, &place)) {
        const GuiMenuItem *item = &place.menu->items[place.position];

        if ((info.fMask & MIIM_TYPE) != 0) {
            info.fType = item->flags & GUI_MENU_TYPE_FLAGS;
            copy_text(item, &info);
        }
        if ((info.fMask & MIIM_STATE) != 0) {
            info.fState = item->flags & GUI_MENU_STATE_FLAGS;
        }
        if ((info.fMask & MIIM_ID) != 0) {
            info.wID = item->submenu != 0 && !item->own_id ? item->submenu : item->id;
        }
        if ((info.fMask & MIIM_SUBMENU) != 0) {
            info.hSubMenu = item->submenu;
        }
        if ((info.fMask & MIIM_CHECKMARKS) != 0) {
            info.hbmpChecked = item->checked_bitmap;
            info.hbmpUnchecked = item->unchecked_bitmap;
        }
        if ((info.fMask & MIIM_DATA) != 0) {
            info.dwItemData = item->data;
        }
        found = TRUE;
    }

    gui_gateway_leave(&call);

    if (!process_copy_out(lpmii, &info, sizeof(info))) {
        found = FALSE;
    }

    return found;
}
