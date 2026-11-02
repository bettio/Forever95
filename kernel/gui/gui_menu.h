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
#include "user32_abi.h"

/*
 * Menus as objects (ADR-103): a menu is a list of items, and a popup item
 * owns the menu it opens. They are built from a MENU resource and changed
 * by CheckMenuItem and EnableMenuItem, whose answers are the item's state
 * before, as Windows 95 gives them (Q18RES). The window system builds a
 * few of its own too, item by item, such as a text box's context menu.
 *
 * Every menu, a popup's too, has a handle of its own:
 *
 *   bits 31..16  the slot's generation
 *   bits 15..0   0x2000 + 4 * slot + 1
 *
 * Windows 95's are others (0x20C, 0x224, 0x22C in Q18RES) and were not copied.
 */
#define GUI_MENU_CAPACITY 64U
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
/* An item selected in an open menu; a template's MF_END has the same value and is never kept. */
#define GUI_MF_HILITE 0x0080U
#define GUI_MF_DEFAULT 0x1000U
#define GUI_MF_SYSMENU 0x2000U
#define GUI_MF_MOUSESELECT 0x8000U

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
    /*
     * Built by the window system rather than from a template: its grayed
     * items are drawn flat, a text box's are on Windows 95 (Q26RBTN) where a
     * template's are embossed (Q20MENU); what decides it there was not found
     * (PROVISIONAL).
     */
    bool built;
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
 * @brief An empty menu a program makes itself (CreateMenu, CreatePopupMenu)
 * @return Its handle, or 0 when every menu is in use
 */
uint32_t gui_menu_new(GuiMenus *menus, uint32_t owner_pid);

/**
 * @brief An empty popup menu of the window system's own, for @p owner_pid
 *
 * @return Its handle, or 0 when every menu is in use
 */
uint32_t gui_menu_create(GuiMenus *menus, uint32_t owner_pid);

/**
 * @brief Add an item at the end: a command, or with GUI_MF_SEPARATOR a line
 *
 * The text is cut to fit and the flags kept but for MF_POPUP and MF_END,
 * which a built menu has no use for.
 *
 * @return false when the handle named no menu or the menu is full
 */
bool gui_menu_append(GuiMenus *menus, uint32_t handle, uint32_t flags, uint16_t id,
                     const char *text);

/**
 * @brief Put an item at @p position, or at the end when that is past it
 *
 * A command, a separator (GUI_MF_SEPARATOR), or with GUI_MF_POPUP an item
 * that opens the existing menu @p submenu, which it then owns as a
 * template's popup items do. The text is cut to fit.
 * @return false when either handle names no menu or the menu is full
 */
bool gui_menu_insert(GuiMenus *menus, uint32_t handle, uint32_t position, uint32_t flags,
                     uint16_t id, uint32_t submenu, const char *text);

/**
 * @brief Take the item at @p place out of its menu
 *
 * With @p destroy the menu a popup item opens is destroyed as well
 * (DeleteMenu); without, it outlives the item (RemoveMenu).
 */
void gui_menu_take_out(GuiMenus *menus, GuiMenuPlace place, bool destroy);

/**
 * @brief Give the item at @p place new flags, id, popup and text
 *
 * The menu the item opened before is left alone, as ModifyMenu leaves it.
 * @return false when GUI_MF_POPUP names no menu
 */
bool gui_menu_modify(GuiMenus *menus, GuiMenuPlace place, uint32_t flags, uint16_t id,
                     uint32_t submenu, const char *text);

/**
 * @brief Make the item at @p place the only GUI_MF_DEFAULT one of its menu
 */
void gui_menu_set_default(GuiMenuPlace place);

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
 * @brief GetMenuItemCount: how many items @p handle has, or GUI_MENU_NO_ITEM
 */
uint32_t gui_menu_item_count(GuiMenus *menus, uint32_t handle);

/**
 * @brief GetMenuItemID: the command at @p position, GUI_MENU_NO_ITEM for a
 *        popup item or a position that is not there
 *
 * A separator answers its id, 0 (Q27KMENU's system menu).
 */
uint32_t gui_menu_item_id(GuiMenus *menus, uint32_t handle, uint32_t position);

/**
 * @brief GetMenuState: the item's flags, or GUI_MENU_NO_ITEM
 *
 * A popup item answers its own flags in the low byte and its menu's item
 * count in the high byte, as documented; Q27KMENU read no popup item's state
 * (PROVISIONAL).
 */
uint32_t gui_menu_state(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags);

/**
 * @brief GetMenuStringA: the item's text, at most @p out_size - 1 characters
 *        and a terminator, into @p out
 *
 * @param[out] length_out The characters written before the terminator
 * @return false for an item that is not there or no room, leaving @p out
 * alone
 */
bool gui_menu_string(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags, char *out,
                     uint32_t out_size, uint32_t *length_out);

/* What decides the system menu's items' states as it opens. */
typedef struct GuiMenuSystemState
{
    bool maximized;
    bool sizable;
    bool minimize_box;
    bool maximize_box;
} GuiMenuSystemState;

/**
 * @brief A system menu: a menu of one popup item whose popup holds Restore,
 *        Move, Size, Minimize, Maximize, a separator and Close
 *
 * The outer menu is what WM_MENUSELECT names while the system menu is
 * selected, and the popup is what GetSystemMenu answers (Q27KMENU). Every
 * item starts enabled; gui_menu_system_ready sets them.
 *
 * @return the outer menu, or 0 when the pool is full
 */
uint32_t gui_menu_system_create(GuiMenus *menus, uint32_t owner_pid);

/**
 * @brief Set a system menu popup's states for a window about to open it
 *
 * Restore is enabled only for a maximized window, Move and Size not for
 * one, Size and the two boxes' commands only for a window that has them,
 * and Close becomes the default item. A program's own change to Close
 * stays (Q27KMENU, gray_open). Minimize's and the frameless cases' states
 * were not measured (PROVISIONAL).
 */
void gui_menu_system_ready(GuiMenus *menus, uint32_t popup, GuiMenuSystemState state);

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

/*
 * Where a menu's items are on the screen (Q20MENU). A menu bar's items start
 * at the client's left, each as wide as its text and 6 pixels either side,
 * and 18 of the bar's 19 rows high. A popup is a raised frame and a pixel of
 * face, 3 pixels in all on each side; its items are 17 pixels high and its
 * separators 9, and an item's text starts 21 pixels in, past the check mark.
 * Widths follow the font, which is not Windows 95's, so how wide a popup is
 * and where its accelerators go are this kernel's (PROVISIONAL).
 */
#define GUI_MENU_BAR_ITEM_HEIGHT 18
#define GUI_MENU_BAR_PADDING 6
#define GUI_MENU_POPUP_BORDER 3
#define GUI_MENU_POPUP_ITEM_HEIGHT 17
#define GUI_MENU_POPUP_SEPARATOR_HEIGHT 9
#define GUI_MENU_POPUP_TEXT_LEFT 21
#define GUI_MENU_POPUP_ACCEL_GAP 12
#define GUI_MENU_POPUP_TEXT_RIGHT 20

/* What gui_menu_bar_hit and gui_menu_popup_hit answer for a point on no item. */
#define GUI_MENU_NO_POSITION 0xFFFFFFFFU

/**
 * @brief How many characters an item's label shows: the text before any tab,
 *        without the '&' that marks the mnemonic ("&&" shows one)
 */
uint32_t gui_menu_label_length(const char *text);

/**
 * @brief The accelerator's text, after the label's tab, or NULL for none
 */
const char *gui_menu_accelerator(const char *text);

/**
 * @brief How many characters follow the tab, the accelerator's text; 0 for none
 */
uint32_t gui_menu_accelerator_length(const char *text);

/**
 * @brief The mnemonic's character, as typed, or 0 for none
 */
char gui_menu_mnemonic(const char *text);

/**
 * @brief A menu bar item's rectangle, @p bar being the whole bar
 */
RECT gui_menu_bar_item(const GuiMenu *menu, RECT bar, uint32_t position, int32_t char_width);

/**
 * @brief The bar item under a point, or GUI_MENU_NO_POSITION
 */
uint32_t gui_menu_bar_hit(const GuiMenu *menu, RECT bar, int32_t x, int32_t y, int32_t char_width);

/**
 * @brief A popup's size for its items, in pixels
 */
void gui_menu_popup_size(const GuiMenu *menu, int32_t char_width, int32_t *width_out,
                         int32_t *height_out);

/**
 * @brief An item's rectangle in a popup at @p popup, as it is highlighted
 */
RECT gui_menu_popup_item(const GuiMenu *menu, RECT popup, uint32_t position);

/**
 * @brief The popup item under a point, separators included, or GUI_MENU_NO_POSITION
 */
uint32_t gui_menu_popup_hit(const GuiMenu *menu, RECT popup, int32_t x, int32_t y);

uint32_t gui_menu_release_owner(GuiMenus *menus, uint32_t owner_pid);

uint32_t gui_menu_live(const GuiMenus *menus);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_MENU_H_ */
