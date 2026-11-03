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

/*
 * A single-selection list box's items and view: strings in order, each with
 * the value LB_SETITEMDATA keeps, the selection, the top item, and the rows
 * that fit. Pure, so the host holds it to the answers Q28DLG read on Windows
 * 95: what LB_* messages return, bad indexes included, and how the
 * selection follows inserts and deletions.
 *
 * A sorted box (LBS_SORT) keeps its items in Windows' word sort. There is
 * no multiple selection and no owner drawing.
 */

/* LB_ERR and LB_ERRSPACE, as LRESULTs. */
#define GUI_LB_ERR (-1)
#define GUI_LB_ERRSPACE (-2)

#define GUI_LISTBOX_ITEMS 128U
#define GUI_LISTBOX_TEXT_SIZE 4096U

typedef struct GuiListBoxItem
{
    uint16_t offset;
    uint16_t length;
    uint32_t data;
} GuiListBoxItem;

typedef struct GuiListBox
{
    GuiListBoxItem items[GUI_LISTBOX_ITEMS];
    uint32_t count;
    /* Every item's text, end to end without terminators, in item order. */
    char text[GUI_LISTBOX_TEXT_SIZE];
    uint32_t text_used;
    /* The selected item, or -1. */
    int32_t selection;
    /* The item the focus rectangle is on, which the keys move from, or -1. */
    int32_t caret;
    /* The first item shown. */
    int32_t top;
    int32_t item_height;
    /* How many whole items the client shows; at least 1. */
    int32_t rows;
} GuiListBox;

void gui_listbox_init(GuiListBox *list, int32_t item_height);

/**
 * @brief The rows a client of @p client_height shows whole, at least one
 */
int32_t gui_listbox_rows_for(int32_t client_height, int32_t item_height);

/**
 * @brief The client height that keeps @p client_height's whole rows and no part of one
 *
 * What a box without LBS_NOINTEGRALHEIGHT shrinks to.
 */
int32_t gui_listbox_integral_height(int32_t client_height, int32_t item_height);

/**
 * @brief The view's rows, after a size or a font change; the top is kept in range
 */
void gui_listbox_set_rows(GuiListBox *list, int32_t rows);

/**
 * @brief LB_ADDSTRING (@p index -1) or LB_INSERTSTRING
 *
 * @return The new item's index, GUI_LB_ERR past the end, GUI_LB_ERRSPACE when full
 */
int32_t gui_listbox_insert(GuiListBox *list, int32_t index, const char *text, uint32_t length);

/**
 * @brief Where LB_ADDSTRING puts an item in a sorted box: after every item
 * that does not sort after it, by Windows' word sort with case ignored
 * (Q33COMBO, cb_sort)
 */
int32_t gui_listbox_sorted_index(const GuiListBox *list, const char *text, uint32_t length);

/**
 * @brief LB_DELETESTRING: the selection and the caret move down past it, and are dropped with it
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
 * @brief LB_GETTEXTLEN
 */
int32_t gui_listbox_text_length(const GuiListBox *list, int32_t index);

/**
 * @brief An item's text, without a terminator
 *
 * @return Where it starts, or NULL for a bad index
 */
const char *gui_listbox_text(const GuiListBox *list, int32_t index, uint32_t *length_out);

/**
 * @brief LB_SETCURSEL: -1 clears it, and a bad index leaves it as it was
 *
 * The item is scrolled into view, and the caret goes with it.
 *
 * @return The index, or GUI_LB_ERR for -1 and for a bad one
 */
int32_t gui_listbox_select(GuiListBox *list, int32_t index);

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
 * @brief LB_SETTOPINDEX, kept so that the last page is full where it can be
 *
 * @return 0, or GUI_LB_ERR for a bad index
 */
int32_t gui_listbox_set_top(GuiListBox *list, int32_t index);

/**
 * @brief Scroll so that an item is in view, by as little as that takes
 */
void gui_listbox_show_item(GuiListBox *list, int32_t index);

/**
 * @brief The item at a height in the client, or -1 below the last one
 */
int32_t gui_listbox_item_at(const GuiListBox *list, int32_t y);

/**
 * @brief Where an item is drawn, as its top in the client; it may be out of view
 */
int32_t gui_listbox_item_top(const GuiListBox *list, int32_t index);

/**
 * @brief The item a navigation key moves the selection to, or -1 for none
 *
 * @param vk VK_UP, VK_DOWN, VK_PRIOR, VK_NEXT, VK_HOME or VK_END
 */
int32_t gui_listbox_key_target(const GuiListBox *list, uint32_t vk);

/**
 * @brief The vertical bar: range 0 to count - 1, a page of the rows, at the top item
 *
 * @return Whether it is needed: more items than rows
 */
bool gui_listbox_bar(const GuiListBox *list, int32_t *max_out, int32_t *page_out, int32_t *pos_out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_LISTBOX_H_ */
