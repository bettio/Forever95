/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_MENU_H_
#define _GUI_MENU_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "object_pool.h"

/*
 * Menus as objects (ADR-103): a menu is a list of items, and a popup item
 * owns the menu it opens. They are built from a MENU resource and changed
 * by CheckMenuItem and EnableMenuItem, whose answers are the item's state
 * before, as Windows 95 gives them (Q18RES). Nothing draws or opens a menu
 * yet.
 *
 * Every menu, a popup's too, has a handle of its own:
 *
 *   bits 31..16  the slot's generation
 *   bits 15..0   0x2000 + 4 * slot + 1
 *
 * Windows 95's are others (0x20C, 0x224, 0x22C in Q18RES) and were not copied.
 */
#define GUI_MENU_CAPACITY 32U
#define GUI_MENU_ITEMS 32U
#define GUI_MENU_TEXT_SIZE 32U
/* How deep popups may nest in a template before it is refused. */
#define GUI_MENU_DEPTH 8U

#define GUI_OBJECT_MENU 8U

/* MF_ flags, as the template and the calls spell them. */
#define GUI_MF_GRAYED 0x0001U
#define GUI_MF_DISABLED 0x0002U
#define GUI_MF_CHECKED 0x0008U
#define GUI_MF_POPUP 0x0010U
#define GUI_MF_END 0x0080U
#define GUI_MF_BYPOSITION 0x0400U
#define GUI_MF_SEPARATOR 0x0800U

/* What EnableMenuItem answers and changes. */
#define GUI_MF_ENABLE_MASK (GUI_MF_GRAYED | GUI_MF_DISABLED)

/* CheckMenuItem's and EnableMenuItem's answer for an item that is not there. */
#define GUI_MENU_NO_ITEM 0xFFFFFFFFU

typedef struct GuiMenuItem
{
    uint32_t flags;
    uint16_t id;
    /* The menu a popup item opens, or 0. */
    uint32_t submenu;
    char text[GUI_MENU_TEXT_SIZE];
} GuiMenuItem;

typedef struct GuiMenu
{
    uint32_t handle;
    uint32_t count;
    GuiMenuItem items[GUI_MENU_ITEMS];
} GuiMenu;

typedef struct GuiMenus
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_MENU_CAPACITY];
    GuiMenu storage[GUI_MENU_CAPACITY];
} GuiMenus;

/* Where an item is: its menu and its position there. */
typedef struct GuiMenuPlace
{
    GuiMenu *menu;
    uint32_t position;
} GuiMenuPlace;

void gui_menus_init(GuiMenus *menus);

/**
 * @brief Build a menu, and every popup under it, from a MENU resource
 *
 * Only the plain template is read; an extended one (version 1) is refused,
 * as are one that runs past its bytes, nests deeper than GUI_MENU_DEPTH, or
 * holds more items than a menu can. Nothing is left behind on refusal.
 * An item's text is turned into code page 1252 and cut to fit.
 *
 * @return The top menu's handle, or 0
 */
uint32_t gui_menu_load(GuiMenus *menus, uint32_t owner_pid, const uint8_t *bytes, uint32_t size);

/**
 * @brief The menu a handle names, or NULL
 */
GuiMenu *gui_menu_find(GuiMenus *menus, uint32_t handle);

/**
 * @brief DestroyMenu: the menu and every popup under it
 *
 * @return false when the handle named no menu, such as one already destroyed
 * with the menu above it
 */
bool gui_menu_destroy(GuiMenus *menus, uint32_t handle);

/**
 * @brief The menu the item at @p position opens, or 0 for anything else
 */
uint32_t gui_menu_submenu(GuiMenus *menus, uint32_t handle, uint32_t position);

/**
 * @brief Find an item by position in the menu itself, or by command in it
 *        and every popup under it, depth first
 */
bool gui_menu_locate(GuiMenus *menus, uint32_t handle, uint32_t item, bool by_position,
                     GuiMenuPlace *place_out);

/**
 * @brief CheckMenuItem: the item's MF_CHECKED bit before, or GUI_MENU_NO_ITEM
 */
uint32_t gui_menu_check(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags);

/**
 * @brief EnableMenuItem: the item's MF_GRAYED and MF_DISABLED bits before, or
 *        GUI_MENU_NO_ITEM
 *
 * MF_ENABLED clears both; MF_GRAYED and MF_DISABLED are added to what the
 * item already has, so disabling a grayed item leaves it both (Q18RES).
 */
uint32_t gui_menu_enable(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags);

/**
 * @brief The popup of @p handle a command is in, and that popup's position
 *
 * @param[out] popup_out The popup's handle, or 0 when the command is an item
 * of @p handle itself
 * @param[out] item_flags_out The item's flags
 * @return false when the command is not in the menu
 */
bool gui_menu_command_popup(GuiMenus *menus, uint32_t handle, uint32_t command, uint32_t *popup_out,
                            uint32_t *position_out, uint32_t *item_flags_out);

uint32_t gui_menu_release_owner(GuiMenus *menus, uint32_t owner_pid);

uint32_t gui_menu_live(const GuiMenus *menus);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_MENU_H_ */
