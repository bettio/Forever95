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

#include "gui_template.h"
#include "object_pool.h"
#include "text.h"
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
#define GUI_MENU_CAPACITY 512U
/*
 * The most items one menu holds: Q82MDRW's long popup has 40, and Windows 95
 * set no lower bound any program reached.
 */
#define GUI_MENU_ITEMS 256U
/*
 * An item's text and its terminator. Windows 95 keeps any length; 127
 * characters is our cut, which no measured menu reached (REGEDIT's longest
 * is 31, Q82MEX:397; PROVISIONAL).
 */
#define GUI_MENU_TEXT_SIZE 128U
/*
 * Every menu's items come from one pool shared by the machine, in runs of
 * GUI_MENU_BLOCK: a menu's items stay side by side, and a menu that grows
 * past its run moves to a longer one.
 */
#define GUI_MENU_BLOCK 8U
#define GUI_MENU_ITEM_POOL 4096U
#define GUI_MENU_BLOCKS (GUI_MENU_ITEM_POOL / GUI_MENU_BLOCK)
/* How deep popups may nest in a template before it is refused. */
#define GUI_MENU_DEPTH 8U

#define GUI_OBJECT_MENU 8U

/* MF_ flags, as the template and the calls spell them. */
#define GUI_MF_GRAYED 0x0001U
#define GUI_MF_DISABLED 0x0002U
#define GUI_MF_BITMAP 0x0004U
#define GUI_MF_CHECKED 0x0008U
#define GUI_MF_POPUP 0x0010U
#define GUI_MF_MENUBARBREAK 0x0020U
#define GUI_MF_MENUBREAK 0x0040U
#define GUI_MF_END 0x0080U
#define GUI_MF_RADIOCHECK 0x0200U
#define GUI_MF_BYPOSITION 0x0400U
#define GUI_MF_SEPARATOR 0x0800U
#define GUI_MF_RIGHTORDER 0x2000U
#define GUI_MF_RIGHTJUSTIFY 0x4000U
/* An item selected in an open menu; a template's MF_END has the same value and is never kept. */
#define GUI_MF_HILITE 0x0080U
#define GUI_MF_OWNERDRAW 0x0100U
#define GUI_MF_DEFAULT 0x1000U
#define GUI_MF_SYSMENU 0x2000U
#define GUI_MF_MOUSESELECT 0x8000U

/* What EnableMenuItem answers and changes. */
#define GUI_MF_ENABLE_MASK (GUI_MF_GRAYED | GUI_MF_DISABLED)

/*
 * An item's flags hold both of MENUITEMINFO's halves, whose bits never
 * meet: its type (fType, MFT_) and its state (fState, MFS_).
 */
#define GUI_MENU_TYPE_FLAGS                                                                        \
    (GUI_MF_BITMAP | GUI_MF_MENUBARBREAK | GUI_MF_MENUBREAK | GUI_MF_OWNERDRAW |                   \
     GUI_MF_RADIOCHECK | GUI_MF_SEPARATOR | GUI_MF_RIGHTORDER | GUI_MF_RIGHTJUSTIFY)
#define GUI_MENU_STATE_FLAGS (GUI_MF_ENABLE_MASK | GUI_MF_CHECKED | GUI_MF_HILITE | GUI_MF_DEFAULT)

/*
 * A separator reads grayed and disabled, whatever made it: a template of
 * either kind, AppendMenuA or the system menu (Q82MEX x.0, v0.0).
 */
#define GUI_MENU_SEPARATOR (GUI_MF_SEPARATOR | GUI_MF_ENABLE_MASK)

/*
 * The pictures a frame's menu bar has for its maximized MDI child: the child's
 * icon and the buttons, which are drawn, not bitmaps. Each stands in an item's
 * bitmap, by the number later SDKs give it (HBMMENU_SYSTEM and the others).
 */
#define GUI_MENU_PICTURE_SYSTEM 1U
#define GUI_MENU_PICTURE_RESTORE 2U
#define GUI_MENU_PICTURE_MINIMIZE 3U
#define GUI_MENU_PICTURE_CLOSE 5U
#define GUI_MENU_PICTURE_CLOSE_GRAYED 6U
#define GUI_MENU_PICTURE_MINIMIZE_GRAYED 7U

/* How wide the items are that show them (Q41MDIB max: 14 to 34, then 18 each). */
#define GUI_MENU_PICTURE_ICON_WIDTH 20
#define GUI_MENU_PICTURE_BUTTON_WIDTH 18

/* CheckMenuItem's and EnableMenuItem's answer for an item that is not there. */
#define GUI_MENU_NO_ITEM 0xFFFFFFFFU

typedef struct GuiMenuItem
{
    uint32_t flags;
    /* Kept to 16 bits, as Windows 95 reads every id back (Q82MEX: 0xFFFFFFFF reads 0xFFFF). */
    uint16_t id;
    /*
     * Whether a popup item has an id of its own, as an extended template's
     * and InsertMenuItemA's do; any other popup item's id is the menu it
     * opens, and no command finds it.
     */
    bool own_id;
    /* The menu a popup item opens, or 0. */
    uint32_t submenu;
    /* An MF_BITMAP item's picture, and the pictures drawn for checked and unchecked. */
    uint32_t bitmap;
    uint32_t checked_bitmap;
    uint32_t unchecked_bitmap;
    /*
     * An owner-drawn item's value, which its owner draws it by, and the size
     * the owner gave it; a bar's item is asked once, a popup's each time it
     * opens.
     */
    uint32_t data;
    uint16_t drawn_width;
    uint16_t drawn_height;
    bool measured;
    char text[GUI_MENU_TEXT_SIZE];
} GuiMenuItem;

typedef struct GuiMenu
{
    uint32_t handle;
    uint32_t count;
    /* SetMenuContextHelpId's value, or an extended template's. */
    uint32_t help_id;
    /* The run of the item pool the items are in: room for capacity items from block first. */
    uint32_t capacity;
    uint32_t first;
    GuiMenuItem *items;
} GuiMenu;

/*
 * The memory the menus live in, made once: in the kernel from frames taken
 * at boot, which keep the kernel's image small, in host tests from arrays.
 */
typedef struct GuiMenuStore
{
    ObjectPoolSlot *slots;
    GuiMenu *storage;
    GuiMenuItem *items;
} GuiMenuStore;

#define GUI_MENU_STORE_SLOTS_SIZE (GUI_MENU_CAPACITY * sizeof(ObjectPoolSlot))
#define GUI_MENU_STORE_STORAGE_SIZE (GUI_MENU_CAPACITY * sizeof(GuiMenu))
#define GUI_MENU_STORE_ITEMS_SIZE (GUI_MENU_ITEM_POOL * sizeof(GuiMenuItem))

typedef struct GuiMenus
{
    ObjectPool pool;
    GuiMenuItem *items;
    /* One bit a block of the item pool, set while a menu's run holds it. */
    uint32_t taken[(GUI_MENU_BLOCKS + 31U) / 32U];
} GuiMenus;

/* Where an item is: its menu and its position there. */
typedef struct GuiMenuPlace
{
    GuiMenu *menu;
    uint32_t position;
} GuiMenuPlace;

/**
 * @brief Make @p menus empty, over the memory @p store gives
 */
void gui_menus_init(GuiMenus *menus, GuiMenuStore store);

/**
 * @brief Build a menu, and every popup under it, from a menu's template
 *
 * The plain template (version 0) and the extended one (version 1, MENUEX) are
 * read, as Windows 95 reads them (Q82MEX): an extended template's help ids go
 * to the bar and to each popup's menu, and its popup items keep their own ids.
 * An item with no text is a separator, an extended popup item too, which keeps
 * its menu (REGEDIT's menus have such items). Any other version is refused, as
 * are a template that runs past its end, nests deeper than GUI_MENU_DEPTH, or
 * holds more items than a menu can. Nothing is left behind on refusal. An
 * item's text is turned into code page 1252 and cut to fit.
 *
 * @return The top menu's handle, or 0
 */
uint32_t gui_menu_load(GuiMenus *menus, uint32_t owner_pid, const GuiTemplate *source);

/**
 * @brief An empty menu, a program's own (CreateMenu, CreatePopupMenu) or one
 *        the window system makes for @p owner_pid (a text box's, a system menu)
 * @return Its handle, or 0 when every menu is in use
 */
uint32_t gui_menu_new(GuiMenus *menus, uint32_t owner_pid);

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
 * template's popup items do. The text is cut to fit; an owner-drawn item
 * (GUI_MF_OWNERDRAW) keeps @p data instead, and a picture (GUI_MF_BITMAP)
 * keeps it as its bitmap.
 * @return false when either handle names no menu or the menu is full
 */
bool gui_menu_insert(GuiMenus *menus, uint32_t handle, uint32_t position, uint32_t flags,
                     uint16_t id, uint32_t submenu, const char *text, uint32_t data);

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
                     uint32_t submenu, const char *text, uint32_t data);

/**
 * @brief Put a whole item at @p position, or at the end when that is past it
 *
 * InsertMenuItemA's way: the item comes made, its popup (GUI_MF_POPUP with
 * a submenu) already a menu, which the item then owns.
 * @return false when either handle names no menu or the menu is full
 */
bool gui_menu_put(GuiMenus *menus, uint32_t handle, uint32_t position, const GuiMenuItem *item);

/**
 * @brief Make the item at @p place the only GUI_MF_DEFAULT one of its menu
 */
void gui_menu_set_default(GuiMenuPlace place);

/**
 * @brief Leave @p menu with no default item (SetMenuDefaultItem's -1)
 */
void gui_menu_clear_default(GuiMenu *menu);

/* GetMenuDefaultItem's flags. */
#define GUI_GMDI_USEDISABLED 0x0001U
#define GUI_GMDI_GOINTOPOPUPS 0x0002U

/**
 * @brief GetMenuDefaultItem: the default item's position, or its command,
 *        or GUI_MENU_NO_ITEM
 *
 * A grayed or disabled default answers GUI_MENU_NO_ITEM unless
 * GUI_GMDI_USEDISABLED; with GUI_GMDI_GOINTOPOPUPS a popup default answers
 * its menu's default instead, as deep as defaults go. By command, a popup
 * item answers its id, which is the menu it opens unless it has one of its
 * own (Q82MEX default). A popup default whose menu has none answers itself
 * (PROVISIONAL).
 */
uint32_t gui_menu_default(GuiMenus *menus, uint32_t handle, bool by_position, uint32_t flags);

/**
 * @brief CheckMenuRadioItem: check @p check and give it the bullet,
 *        uncheck every other item from @p first to @p last
 *
 * The others keep their type. The range is cut at the menu's end; a check
 * outside it, or a range that runs backwards, changes nothing (Q82MEX
 * radio). By command the three must be items of one menu (PROVISIONAL).
 * @return false when nothing was changed
 */
bool gui_menu_radio(GuiMenus *menus, uint32_t handle, uint32_t first, uint32_t last, uint32_t check,
                    bool by_position);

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
 * @brief The id a popup item answers for: its own, or the menu it opens
 */
uint32_t gui_menu_item_answer_id(const GuiMenuItem *item);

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
    bool minimized;
    /* Opened from a taskbar's button (0x0313), which makes another item the default. */
    bool from_task;
} GuiMenuSystemState;

/**
 * @brief A system menu: a menu of one popup item whose popup holds Restore,
 *        Move, Size, Minimize, Maximize, a separator and Close
 *
 * The outer menu is what WM_MENUSELECT names while the system menu is
 * selected, and the popup is what GetSystemMenu answers (Q27KMENU). Every
 * item starts enabled; gui_menu_system_ready sets them.
 *
 * @param mdi_child An MDI client's child's: closed by Ctrl+F4, and with Next
 *        below Close, which Ctrl+F6 does
 * @return the outer menu, or 0 when the pool is full
 */
uint32_t gui_menu_system_create(GuiMenus *menus, uint32_t owner_pid, bool mdi_child);

/**
 * @brief Set a system menu popup's states for a window about to open it
 *
 * Restore is enabled only for a maximized or minimized window, Move and
 * Size not for a maximized one, Size and the two boxes' commands only for a
 * window that has them, and Close becomes the default item. A program's own
 * change to Close stays (Q27KMENU, gray_open). Opened from a taskbar's
 * button, Maximize is the default instead (run 9's A05), and Restore for a
 * window that is minimized or maximized (PROVISIONAL). The minimized and
 * frameless cases' states were not measured (PROVISIONAL).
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
 * Where a menu's items are on the screen (Q20MENU), measured in the menu
 * font. A menu bar's items start at the client's left, each as wide as its
 * label and 6 pixels either side, and 18 of the bar's 19 rows high. A popup
 * is a raised frame and a pixel of face, 3 pixels in all on each side; its
 * items are 17 pixels high and its separators 9. An item's label starts 21
 * pixels in, past the check mark, and a pixel down; the accelerators start
 * together, 8 pixels past the widest label, and the popup is 21 pixels
 * wider than its widest label, or 19 than its widest accelerator (every
 * popup of run 3's shots, CALC's, Notepad's and the system menu among
 * them). A menu's default item is drawn bold but measured as the others
 * are (the system menu's Close: PROVISIONAL, its label is not the widest).
 * In a window whose class has CS_BYTEALIGNCLIENT each bar item is as wide
 * as that rounded up to whole bytes, 8 pixels (Notepad's 32, 32, 48 and 40;
 * PROVISIONAL: the class style is the one difference found from CALC's,
 * Task Manager's and the probes' bars, which are not rounded).
 */
#define GUI_MENU_BAR_ITEM_HEIGHT 18
#define GUI_MENU_BAR_PADDING 6
#define GUI_MENU_BAR_BYTE 8
#define GUI_MENU_POPUP_BORDER 3
#define GUI_MENU_POPUP_ITEM_HEIGHT 17
#define GUI_MENU_POPUP_SEPARATOR_HEIGHT 9
#define GUI_MENU_POPUP_TEXT_LEFT 21
#define GUI_MENU_POPUP_TEXT_TOP 1
#define GUI_MENU_POPUP_ACCEL_GAP 8
#define GUI_MENU_POPUP_TEXT_RIGHT 21
#define GUI_MENU_POPUP_ACCEL_RIGHT 19

/**
 * @brief Whether an item is drawn by its owner (GUI_MF_OWNERDRAW)
 *
 * Such an item is as wide as its owner said and twice the menu font's
 * average character more, and in a popup as high as its owner said; in a
 * bar it is as high as any (Q39ODRAW: 80 asked, 92 drawn, the bar's 18 high
 * whatever was asked).
 */
bool gui_menu_owner_drawn(const GuiMenuItem *item);

/**
 * @brief Whether an item shows one of the window system's own pictures, a
 *        maximized MDI child's icon or a button of its (GUI_MENU_PICTURE_SYSTEM
 *        and its kin): as wide as the picture, whatever the font
 */
bool gui_menu_picture(const GuiMenuItem *item);

/* What gui_menu_bar_hit and gui_menu_popup_hit answer for a point on no item. */
#define GUI_MENU_NO_POSITION 0xFFFFFFFFU

/**
 * @brief The accelerator's text, after the label's tab, or NULL for none
 */
const char *gui_menu_accelerator(const char *text);

/**
 * @brief The mnemonic's character, as typed, or 0 for none
 */
char gui_menu_mnemonic(const char *text);

typedef enum
{
    /* No item answers to the letter. */
    GuiMenuLetterNone,
    /* Those that do are grayed. */
    GuiMenuLetterGrayed,
    /* One alone does: the letter chooses it. */
    GuiMenuLetterOne,
    /* Others do too: the letter selects one of them after the other. */
    GuiMenuLetterMany
} gui_menu_letter_t;

/**
 * @brief The item a typed character works, with @p selected the one selected
 *        or GUI_MENU_NO_POSITION
 *
 * An item answers to the character its text marks with '&', in either case,
 * and one whose text marks none to the character it begins with, but only
 * where no item marks it. The search begins after the selected item and goes
 * round the menu, passing over grayed items; a separator, a bitmap and an
 * owner-drawn item answer to nothing. That a letter chooses the only item it
 * marks and goes round several was measured (Q27KMENU, alt_letter), and so
 * was one whose item is grayed (gray_open); the rest is PROVISIONAL.
 *
 * @param[out] position_out The item, set for GuiMenuLetterOne and
 *             GuiMenuLetterMany alone
 */
gui_menu_letter_t gui_menu_letter(const GuiMenu *menu, uint32_t selected, uint32_t character,
                                  uint32_t *position_out);

/**
 * @brief How wide an item's label is drawn in @p face: the text before any
 *        tab, without the '&' that marks the mnemonic ("&&" shows one)
 */
int32_t gui_menu_label_width(const char *text, const GfxFace *face);

/**
 * @brief How wide an item's accelerator is drawn in @p face, 0 for none
 */
int32_t gui_menu_accelerator_width(const char *text, const GfxFace *face);

/**
 * @brief Where a popup's accelerators start, from an item's left
 */
int32_t gui_menu_accelerator_left(const GuiMenu *menu, const GfxFace *face);

/**
 * @brief A menu bar item's rectangle, @p bar being the whole bar
 *
 * @param byte_aligned Whether the window's class has CS_BYTEALIGNCLIENT
 */
RECT gui_menu_bar_item(const GuiMenu *menu, RECT bar, uint32_t position, const GfxFace *face,
                       bool byte_aligned);

/**
 * @brief How many rows a bar's items take: each row is an item's height,
 *        18, and the bar a pixel more (Q82MEX bar_e: 83, 101; the client at 120)
 */
uint32_t gui_menu_bar_rows(const GuiMenu *menu, RECT bar, const GfxFace *face, bool byte_aligned);

/**
 * @brief The bar item under a point, or GUI_MENU_NO_POSITION
 */
uint32_t gui_menu_bar_hit(const GuiMenu *menu, RECT bar, int32_t x, int32_t y, const GfxFace *face,
                          bool byte_aligned);

/**
 * @brief A popup's size for its items, in pixels
 */
void gui_menu_popup_size(const GuiMenu *menu, const GfxFace *face, int32_t *width_out,
                         int32_t *height_out);

/*
 * MF_MENUBREAK and MF_MENUBARBREAK start a new column of a popup, 4 pixels
 * after the one before, each as wide as its widest item (82D:429-468).
 */
#define GUI_MENU_COLUMN_GAP 4

/** @brief Whether a popup's items stand in more than one column */
bool gui_menu_has_columns(const GuiMenu *menu);

/** @brief The column an item stands in, inside a popup at @p popup */
RECT gui_menu_popup_column(const GuiMenu *menu, RECT popup, uint32_t position);

/** @brief The first item of the column an item stands in */
uint32_t gui_menu_column_first(const GuiMenu *menu, uint32_t position);

/** @brief Where the accelerators of an item's column start, from the item's left */
int32_t gui_menu_accelerator_left_at(const GuiMenu *menu, uint32_t position, const GfxFace *face);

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
