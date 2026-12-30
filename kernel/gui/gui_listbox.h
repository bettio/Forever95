/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_LISTBOX_H_
#define _GUI_LISTBOX_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * A list box's items and view, in every mode Windows 95 has: one selected
 * item or several (LBS_MULTIPLESEL, LBS_EXTENDEDSEL), rows of one height or
 * of each item's own (LBS_OWNERDRAWVARIABLE), one column or several
 * (LBS_MULTICOLUMN), text items or the values an owner draws (no
 * LBS_HASSTRINGS). Pure, so the host holds it to what Q28DLG and Q38LBOX
 * read on Windows 95: what LB_* messages return, bad indexes included, where
 * a press or a key leaves the selection, the caret and the anchor, and where
 * each item is drawn (ADR-128, ADR-151).
 *
 * What the user does and what a program asks are separate calls: a press,
 * a drag or a key moves the caret and changes the selection as the mode
 * says; LB_SETSEL and its kin change only what they name.
 */

/* LB_ERR and LB_ERRSPACE, as LRESULTs. */
#define GUI_LB_ERR (-1)
#define GUI_LB_ERRSPACE (-2)

/* The most items a box takes, and the longest text of one: Windows 95's items are counted in 16
 * bits, with a sign. */
#define GUI_LISTBOX_ITEMS_MOST 32767U
#define GUI_LISTBOX_ITEM_TEXT_MOST 0xFFFFU

/* The LBS_ styles the model reads. */
#define GUI_LBS_MULTIPLESEL 0x0008U
#define GUI_LBS_OWNERDRAWFIXED 0x0010U
#define GUI_LBS_OWNERDRAWVARIABLE 0x0020U
#define GUI_LBS_HASSTRINGS 0x0040U
#define GUI_LBS_MULTICOLUMN 0x0200U
#define GUI_LBS_EXTENDEDSEL 0x0800U

/* LB_ITEMFROMPOINT's high word: the point was outside the item it names. */
#define GUI_LB_OUTSIDE 0x00010000U

typedef enum
{
    GuiListSingle,
    GuiListMultiple,
    GuiListExtended
} gui_list_selecting_t;

typedef struct GuiListBoxItem
{
    uint32_t offset;
    uint32_t data;
    uint16_t length;
    /* Its row's height, which an LBS_OWNERDRAWVARIABLE box keeps per item. */
    uint8_t height;
    /* Selected, in a box where several may be. */
    bool selected;
    /* The same before the press, the drag or the key whose changes are being shown. */
    bool was_selected;
} GuiListBoxItem;

typedef struct GuiListBox
{
    /* The items and how many there is memory for, which the box's owner gives. */
    GuiListBoxItem *items;
    uint32_t items_held;
    uint32_t count;
    /* Every item's text, end to end without terminators, in item order; and its memory. */
    char *text;
    uint32_t text_held;
    uint32_t text_used;
    /* A single-selection box's selected item, or -1. */
    int32_t selection;
    /* The item the focus rectangle is on, which the keys move from, or -1. */
    int32_t caret;
    /* Where Shift extends a selection from; -1 until a press or a key sets it (Q38LBOX, s). */
    int32_t anchor;
    /* The first item shown; in several columns, the first of the first column shown. */
    int32_t top;
    int32_t item_height;
    /* How many whole rows the client shows, in each column; at least 1. */
    int32_t rows;
    /* The client's size. */
    int32_t width;
    int32_t height;
    gui_list_selecting_t selecting;
    /* False when the items are values the owner draws, not text (no LBS_HASSTRINGS). */
    bool strings;
    /* LBS_OWNERDRAWVARIABLE: every row as high as its own item says. */
    bool variable;
    /* LBS_MULTICOLUMN: items run down a column, then on in the next. */
    bool columns;
    /* LBS_EXTENDEDSEL's add mode (Shift+F8): Space then adds or drops the caret's item. */
    bool add_mode;
    int32_t column_width;
    /* LB_SETHORIZONTALEXTENT's width, and how far the view is scrolled across it. */
    int32_t extent;
    int32_t left;
    /* The items it has room for, which LB_INITSTORAGE reports: grown sixteen at a time. */
    uint32_t room;
} GuiListBox;

/**
 * @brief Memory for the box's items and their text, which take what it holds with them
 *
 * A box begins with none, and an item it has no memory for is LB_ERRSPACE.
 */
void gui_listbox_give(GuiListBox *list, GuiListBoxItem *items, uint32_t items_held, char *text,
                      uint32_t text_held);

/**
 * @brief Whether there is memory for one more item of @p length bytes of text
 */
bool gui_listbox_holds(const GuiListBox *list, uint32_t length);

/**
 * @brief An empty single-selection box of text items, rows @p item_height high
 */
void gui_listbox_init(GuiListBox *list, int32_t item_height);

/**
 * @brief The mode the box's LBS_ styles give it; made before any item is added
 */
void gui_listbox_set_style(GuiListBox *list, uint32_t style);

/**
 * @brief The rows a client of @p client_height shows whole, at least one
 */
int32_t gui_listbox_rows_for(int32_t client_height, int32_t item_height);

/**
 * @brief The client height that keeps @p client_height's whole rows and no part of one
 *
 * What a box without LBS_NOINTEGRALHEIGHT shrinks to: to nothing where not
 * even one row fits (Q119LST).
 */
int32_t gui_listbox_integral_height(int32_t client_height, int32_t item_height);

/**
 * @brief The client's size, after a size or a font change; the top is kept in range
 */
void gui_listbox_set_view(GuiListBox *list, int32_t width, int32_t height);

/**
 * @brief The view's rows alone, after a size or a font change; the top is kept in range
 */
void gui_listbox_set_rows(GuiListBox *list, int32_t rows);

/**
 * @brief LB_ADDSTRING (@p index -1) or LB_INSERTSTRING
 *
 * @return The new item's index, GUI_LB_ERR past the end, GUI_LB_ERRSPACE when full
 */
int32_t gui_listbox_insert(GuiListBox *list, int32_t index, const char *text, uint32_t length);

/**
 * @brief The same, for a box whose items are values: @p data is the item
 */
int32_t gui_listbox_insert_data(GuiListBox *list, int32_t index, uint32_t data);

/**
 * @brief How item @p index compares with the item being added: below 0 when
 * it sorts first, 0 when they are equal, above 0 when it sorts after
 */
typedef int32_t (*GuiListCompare)(void *context, const GuiListBox *list, int32_t index);

/**
 * @brief Where LB_ADDSTRING puts an item in a sorted box
 *
 * A binary search over the items, probing the middle of what is left, as
 * Windows 95 asks WM_COMPAREITEM (Q39ODRAW, ci: of four, the second, then the
 * third); an item equal to the new one gives its own index, so the new one
 * goes before it ("alpha" before "Alpha", Q38LBOX).
 */
int32_t gui_listbox_sorted_position(const GuiListBox *list, GuiListCompare compare, void *context);

/**
 * @brief The same for text, by Windows' word sort with case ignored
 */
int32_t gui_listbox_sorted_index(const GuiListBox *list, const char *text, uint32_t length);

/**
 * @brief Where LB_DIR puts a name in a sorted box: the files in word order,
 *        then the folders ("[name]") in word order, then the drives ("[-c-]")
 *
 * The word sort alone would put the brackets first; Windows 95 lists every
 * file before the folders (Q93WRAR dirs: a.txt ... ro.txt, [..], [longfo~1],
 * [sub]). The drives themselves are added at the end, not placed.
 */
int32_t gui_listbox_dir_index(const GuiListBox *list, const char *text, uint32_t length);

/**
 * @brief LB_DELETESTRING: the selection, the caret and the anchor move down past it,
 * and are dropped with it
 *
 * @param data_out The item's LB_SETITEMDATA value, or NULL
 * @return The new count, or GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_delete(GuiListBox *list, int32_t index, uint32_t *data_out);

/**
 * @brief LB_RESETCONTENT
 */
void gui_listbox_reset(GuiListBox *list);

/**
 * @brief LB_INITSTORAGE: room for @p items more
 *
 * @return The items there is room for, or GUI_LB_ERRSPACE past what a box holds
 */
int32_t gui_listbox_init_storage(GuiListBox *list, uint32_t items);

/**
 * @brief LB_GETTEXTLEN: a value's length is its own size
 */
int32_t gui_listbox_text_length(const GuiListBox *list, int32_t index);

/**
 * @brief An item's text, without a terminator
 *
 * @return Where it starts, or NULL for a bad index or a box of values
 */
const char *gui_listbox_text(const GuiListBox *list, int32_t index, uint32_t *length_out);

/**
 * @brief LB_SETCURSEL: -1 clears it, and a bad index leaves it as it was
 *
 * The item is scrolled into view, and the caret goes with it. A box of
 * several selected items takes no LB_SETCURSEL (Q38LBOX, setcursel).
 *
 * @return The index, or GUI_LB_ERR for -1, for a bad one and for such a box
 */
int32_t gui_listbox_select(GuiListBox *list, int32_t index);

/**
 * @brief LB_GETCURSEL: the selected item, or in a box of several the caret's
 */
int32_t gui_listbox_current(const GuiListBox *list);

/**
 * @brief Whether an item is drawn selected
 */
bool gui_listbox_is_selected(const GuiListBox *list, int32_t index);

/**
 * @brief LB_GETSEL
 *
 * @return 1 for a selected item, 0 for another, GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_get_sel(const GuiListBox *list, int32_t index);

/**
 * @brief LB_SETSEL: @p index -1 is every item, and the caret and the anchor
 * stay (Q38LBOX, setsel_all); one item selected has the caret then, which
 * one dropped leaves where it is
 *
 * @return 0, or GUI_LB_ERR for a bad index or a single-selection box
 */
int32_t gui_listbox_set_sel(GuiListBox *list, bool select, int32_t index);

/* LB_GETCARETINDEX: the item with the caret, and 0 for a box with none. */
int32_t gui_listbox_caret(const GuiListBox *list);

/**
 * @brief LB_SELITEMRANGE and LB_SELITEMRANGEEX: @p first to @p last, both
 * included and kept inside the items
 *
 * @return 0, or GUI_LB_ERR for a single-selection box
 */
int32_t gui_listbox_select_range(GuiListBox *list, bool select, int32_t first, int32_t last);

/**
 * @brief LB_GETSELCOUNT
 *
 * @return GUI_LB_ERR for a single-selection box (Q38LBOX, c and s)
 */
int32_t gui_listbox_selected_count(const GuiListBox *list);

/**
 * @brief LB_GETSELITEMS: the selected items in order from item @p from on, at most @p most
 *
 * @return How many were written, or GUI_LB_ERR for a single-selection box
 */
int32_t gui_listbox_selected_items(const GuiListBox *list, int32_t from, int32_t *out,
                                   int32_t most);

/**
 * @brief LB_SETCARETINDEX in a box of several selected items: scrolled into view
 *
 * @return 0, or GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_set_caret(GuiListBox *list, int32_t index);

/**
 * @brief LB_SETANCHORINDEX
 *
 * @return 0, or GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_set_anchor(GuiListBox *list, int32_t index);

/**
 * @brief A press on an item, with Shift or Ctrl held, as the mode takes it
 *
 * One selected item: it is selected. Several: Ctrl adds or drops the item;
 * otherwise LBS_MULTIPLESEL adds or drops it, and LBS_EXTENDEDSEL selects
 * from the anchor to it, the anchor moving to it unless Shift is held.
 */
void gui_listbox_press(GuiListBox *list, int32_t index, bool shift, bool control);

/**
 * @brief The pointer dragged onto an item with the button held: the caret
 * follows, and LBS_EXTENDEDSEL selects from the anchor to it (Q38LBOX,
 * e_drag)
 */
void gui_listbox_drag(GuiListBox *list, int32_t index);

/**
 * @brief A navigation key's move of the caret to @p target, with Shift or Ctrl held
 *
 * The selection follows the caret in a single-selection box; LBS_EXTENDEDSEL
 * selects from the anchor to it, the anchor moving with it unless Shift is
 * held; LBS_MULTIPLESEL moves only the caret.
 */
void gui_listbox_key_move(GuiListBox *list, int32_t target, bool shift, bool control);

/**
 * @brief Space: LBS_MULTIPLESEL, and LBS_EXTENDEDSEL in add mode, add or drop
 * the caret's item; LBS_EXTENDEDSEL otherwise selects it alone
 */
void gui_listbox_space(GuiListBox *list);

/**
 * @brief Shift+F8 in an LBS_EXTENDEDSEL box
 */
void gui_listbox_toggle_add_mode(GuiListBox *list);

/**
 * @brief LB_FINDSTRING (a prefix) or LB_FINDSTRINGEXACT, ignoring case
 *
 * The search starts after @p after (-1 for the first item) and goes round.
 *
 * @return The index found, or GUI_LB_ERR
 */
int32_t gui_listbox_find(const GuiListBox *list, int32_t after, const char *text, uint32_t length,
                         bool exact);

/**
 * @brief The same in a box of values: the item that is @p data
 */
int32_t gui_listbox_find_data(const GuiListBox *list, int32_t after, uint32_t data);

/**
 * @brief LB_SETITEMDATA
 *
 * @return TRUE, as Windows 95 answers (Q28DLG), or GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_set_data(GuiListBox *list, int32_t index, uint32_t data);

/**
 * @brief LB_GETITEMDATA
 *
 * @return The value, or GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_data(const GuiListBox *list, int32_t index);

/**
 * @brief LB_SETITEMHEIGHT: the item's own row in an LBS_OWNERDRAWVARIABLE box, every row else
 *
 * @return 0, or GUI_LB_ERR for a height outside 1 to 255
 */
int32_t gui_listbox_set_item_height(GuiListBox *list, int32_t index, int32_t height);

/**
 * @brief LB_GETITEMHEIGHT
 */
int32_t gui_listbox_item_height(const GuiListBox *list, int32_t index);

/**
 * @brief LB_SETTOPINDEX, kept so that the last page is full where it can be
 *
 * @return 0, or GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_set_top(GuiListBox *list, int32_t index);

/**
 * @brief Scroll so that an item is wholly in view, by as little as that takes
 */
void gui_listbox_show_item(GuiListBox *list, int32_t index);

/**
 * @brief The items a page shows from the top: whole rows, or in an
 * LBS_OWNERDRAWVARIABLE box the items whose heights fit, at least one
 */
int32_t gui_listbox_page(const GuiListBox *list);

/**
 * @brief Where an item is drawn, in the client; it may be out of view
 *
 * A row is as wide as the client, whatever the horizontal extent (Q38LBOX,
 * nrect); in several columns it is a column wide.
 */
RECT gui_listbox_item_rect(const GuiListBox *list, int32_t index);

/**
 * @brief The item at a point of the client, or -1 past the last one
 */
int32_t gui_listbox_item_from(const GuiListBox *list, int32_t x, int32_t y);

/**
 * @brief The item at a height in a single column's client, or -1 below the last one
 */
int32_t gui_listbox_item_at(const GuiListBox *list, int32_t y);

/**
 * @brief Where an item is drawn, as its top in the client; it may be out of view
 */
int32_t gui_listbox_item_top(const GuiListBox *list, int32_t index);

/**
 * @brief LB_ITEMFROMPOINT: the item at a point, the point kept inside the
 * client first; GUI_LB_OUTSIDE in the high word when the point was outside
 * the item (Q38LBOX, ifp_low: 0x10004)
 */
uint32_t gui_listbox_item_from_point(const GuiListBox *list, int32_t x, int32_t y);

/**
 * @brief The item a navigation key moves the caret to, or -1 for none
 *
 * @param vk VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_PRIOR, VK_NEXT, VK_HOME or VK_END
 */
int32_t gui_listbox_key_target(const GuiListBox *list, uint32_t vk);

/**
 * @brief The vertical bar: range 0 to count - 1, a page of the rows, at the top item
 *
 * @return Whether it is needed: more items than the page
 */
bool gui_listbox_bar(const GuiListBox *list, int32_t *max_out, int32_t *page_out, int32_t *pos_out);

/**
 * @brief An LBS_MULTICOLUMN box's horizontal bar: a column a step, a page of
 * the whole columns shown (Q38LBOX, colbar: 0 to 3 for twenty items in rows
 * of five)
 *
 * @return Whether it is needed: more columns than the client shows
 */
bool gui_listbox_column_bar(const GuiListBox *list, int32_t *max_out, int32_t *page_out,
                            int32_t *pos_out);

/**
 * @brief The horizontal bar LB_SETHORIZONTALEXTENT asks for: range 0 to the
 * extent - 1 (Q38LBOX, ngeom: 399), a page of the client's width
 *
 * @return Whether it is needed: an extent wider than the client
 */
bool gui_listbox_extent_bar(const GuiListBox *list, int32_t *max_out, int32_t *page_out,
                            int32_t *pos_out);

/**
 * @brief LB_SETHORIZONTALEXTENT; nothing in an LBS_MULTICOLUMN box
 */
void gui_listbox_set_extent(GuiListBox *list, int32_t extent);

/**
 * @brief LB_SETCOLUMNWIDTH
 */
void gui_listbox_set_column_width(GuiListBox *list, int32_t width);

/**
 * @brief Scroll an LBS_MULTICOLUMN box so that column @p column is the first shown
 */
void gui_listbox_set_column(GuiListBox *list, int32_t column);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_LISTBOX_H_ */
