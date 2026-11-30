/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_TREE_H_
#define _GUI_TREE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * A tree's items and view (ADR-240): SHELL32's folder box's tree, the one
 * tree the window system makes itself, where Windows 95's box holds
 * COMCTL32's SysTreeView32. Pure, so the host holds it to what Q85RISK,
 * Q98BFF and SHOTSR7 read of Windows 95's tree through TVM_ messages: each
 * item's parent, children, state, texts and pictures, which item the caret
 * is on, and where a row's button, picture and label are.
 *
 * An item is named by a handle that never looks like an index: its slot
 * under GUI_TREE_HANDLE_MARK. The relations and states are COMCTL32's own
 * numbers, as programs send and read them.
 */

#define GUI_TREE_ITEMS 128U
#define GUI_TREE_TEXT_SIZE 4096U

#define GUI_TREE_HANDLE_MARK 0x00710000U

/* TVI_ROOT and the places TVM_INSERTITEM takes as hInsertAfter. */
#define GUI_TVI_ROOT 0xFFFF0000U
#define GUI_TVI_FIRST 0xFFFF0001U
#define GUI_TVI_LAST 0xFFFF0002U
#define GUI_TVI_SORT 0xFFFF0003U

/* TVIS_: the state bits the tree keeps. */
#define GUI_TVIS_SELECTED 0x0002U
#define GUI_TVIS_EXPANDED 0x0020U
#define GUI_TVIS_EXPANDEDONCE 0x0040U

/* TVGN_: what TVM_GETNEXTITEM asks for. */
#define GUI_TVGN_ROOT 0x0000U
#define GUI_TVGN_NEXT 0x0001U
#define GUI_TVGN_PREVIOUS 0x0002U
#define GUI_TVGN_PARENT 0x0003U
#define GUI_TVGN_CHILD 0x0004U
#define GUI_TVGN_FIRSTVISIBLE 0x0005U
#define GUI_TVGN_NEXTVISIBLE 0x0006U
#define GUI_TVGN_PREVIOUSVISIBLE 0x0007U
#define GUI_TVGN_DROPHILITE 0x0008U
#define GUI_TVGN_CARET 0x0009U

/* TVE_: what TVM_EXPAND does. */
#define GUI_TVE_COLLAPSE 0x0001U
#define GUI_TVE_EXPAND 0x0002U
#define GUI_TVE_TOGGLE 0x0003U
#define GUI_TVE_COLLAPSERESET 0x8000U

/* TVS_: the styles that change where things are. */
#define GUI_TVS_HASBUTTONS 0x0001U
#define GUI_TVS_HASLINES 0x0002U
#define GUI_TVS_LINESATROOT 0x0004U

/* TVHT_: what a point is on. */
#define GUI_TVHT_NOWHERE 0x0001U
#define GUI_TVHT_ONITEMICON 0x0002U
#define GUI_TVHT_ONITEMLABEL 0x0004U
#define GUI_TVHT_ONITEMINDENT 0x0008U
#define GUI_TVHT_ONITEMBUTTON 0x0010U
#define GUI_TVHT_ONITEMRIGHT 0x0020U
#define GUI_TVHT_ABOVE 0x0100U
#define GUI_TVHT_BELOW 0x0200U
#define GUI_TVHT_TORIGHT 0x0400U
#define GUI_TVHT_TOLEFT 0x0800U

typedef struct GuiTreeItem
{
    bool used;
    /* Slots + 1: the parent, the first child and the next sibling; 0 for none. */
    uint8_t parent;
    uint8_t first_child;
    uint8_t next;
    uint16_t text_offset;
    uint16_t text_length;
    uint32_t state;
    int32_t image;
    int32_t selected_image;
    /* cChildren as given: whether it shows a button before it has children. */
    int32_t children;
    uint32_t param;
} GuiTreeItem;

typedef struct GuiTree
{
    GuiTreeItem items[GUI_TREE_ITEMS];
    /* The first root item's slot + 1, and the caret's; 0 for none. */
    uint8_t first;
    uint8_t caret;
    /* How many visible rows are scrolled off the top. */
    uint32_t top;
    char text[GUI_TREE_TEXT_SIZE];
    uint32_t text_used;
} GuiTree;

/* An item as TVM_INSERTITEM gives it. */
typedef struct GuiTreeNew
{
    const char *text;
    uint32_t text_length;
    uint32_t state;
    int32_t image;
    int32_t selected_image;
    int32_t children;
    uint32_t param;
} GuiTreeNew;

/*
 * Where things are, in pixels: rows of one height, each level indented by
 * the same width, and a picture of the image list's width before the label.
 */
typedef struct GuiTreeMetrics
{
    int32_t row_height;
    int32_t indent;
    int32_t image_width;
} GuiTreeMetrics;

/* A visible row: its item and how deep it is, 0 for a root. */
typedef struct GuiTreeRow
{
    uint32_t item;
    uint32_t depth;
} GuiTreeRow;

void gui_tree_init(GuiTree *tree);

/**
 * @brief Insert an item under @p parent (GUI_TVI_ROOT or 0 for a root) after
 *        @p after (a sibling, GUI_TVI_FIRST, GUI_TVI_LAST or GUI_TVI_SORT)
 * @return Its handle, or 0 when the tree or its text is full, or the parent
 *         or the sibling names nothing
 */
uint32_t gui_tree_insert(GuiTree *tree, uint32_t parent, uint32_t after, const GuiTreeNew *item);

/**
 * @brief Delete an item and everything under it; GUI_TVI_ROOT or 0 deletes
 *        every item. The caret on a deleted item goes to none.
 */
bool gui_tree_delete(GuiTree *tree, uint32_t handle);

/* The item a handle names, or NULL. */
const GuiTreeItem *gui_tree_item(const GuiTree *tree, uint32_t handle);

/* An item's text, not terminated, and its length; NULL for none. */
const char *gui_tree_text(const GuiTree *tree, uint32_t handle, uint32_t *length_out);

/* Set an item's text; false when it names nothing or the text does not fit. */
bool gui_tree_set_text(GuiTree *tree, uint32_t handle, const char *text, uint32_t length);

/* Set the state bits @p mask names to @p state's, the caret's bit excepted. */
bool gui_tree_set_state(GuiTree *tree, uint32_t handle, uint32_t state, uint32_t mask);

/* Set an item's pictures, its children count and its value; NULL fields are left. */
bool gui_tree_set_fields(GuiTree *tree, uint32_t handle, const int32_t *image,
                         const int32_t *selected_image, const int32_t *children,
                         const uint32_t *param);

/* TVM_GETNEXTITEM: the item @p relation names from @p handle, or 0. */
uint32_t gui_tree_next(const GuiTree *tree, uint32_t handle, uint32_t relation);

/* How deep an item is, 0 for a root; -1 when it names nothing. */
int32_t gui_tree_depth(const GuiTree *tree, uint32_t handle);

/* Whether an item shows a button: it has children, or says it has. */
bool gui_tree_has_button(const GuiTree *tree, uint32_t handle);

/*
 * TVM_EXPAND's change of state: EXPANDED set, cleared or toggled, and
 * EXPANDEDONCE set at the first expansion; COLLAPSERESET also deletes the
 * children and clears EXPANDEDONCE. The caret under an item collapsed goes
 * to that item. Answers whether EXPANDED changed.
 */
bool gui_tree_expand(GuiTree *tree, uint32_t handle, uint32_t action);

/* The caret moved to @p handle (0 for none), the selected bit with it. */
bool gui_tree_select(GuiTree *tree, uint32_t handle);

/*
 * The visible rows, from the first root down through every expanded item,
 * up to @p capacity of them from the top of the tree; answers how many
 * there are in all.
 */
uint32_t gui_tree_rows(const GuiTree *tree, GuiTreeRow *rows, uint32_t capacity);

/* Which visible row an item is, or -1 when it is under a collapsed item. */
int32_t gui_tree_row_of(const GuiTree *tree, uint32_t handle);

/*
 * Make an item visible: every item it is under expanded (EXPANDEDONCE too),
 * and the view scrolled so its row is among the @p visible_rows shown.
 * Answers whether anything changed.
 */
bool gui_tree_ensure_visible(GuiTree *tree, uint32_t handle, uint32_t visible_rows);

/*
 * Where an item's label is in the client, given the tree's style: its row,
 * from the left of its button's column, past the lines at the root when the
 * style has them, and the picture; @p text_width is the label's text.
 * False when the item is not on a visible row.
 */
bool gui_tree_label_rect(const GuiTree *tree, const GuiTreeMetrics *metrics, uint32_t style,
                         uint32_t handle, int32_t text_width, RECT *rect_out);

/*
 * TVM_HITTEST: the item under a client point and what of it (GUI_TVHT_),
 * given each visible row's label width in @p widths (row order, from the
 * top of the view); 0 for no item.
 */
uint32_t gui_tree_hit(const GuiTree *tree, const GuiTreeMetrics *metrics, uint32_t style,
                      const int32_t *widths, uint32_t width_count, int32_t x, int32_t y,
                      RECT client, uint32_t *flags_out);

/*
 * A key in the tree: where the caret goes (Up, Down, Home, End, Prior, Next
 * over @p visible_rows, Left to the parent or collapsing, Right into the
 * first child or expanding), and for Add, Subtract and Multiply what is
 * expanded or collapsed. @p expand_out says what to expand (TVE_ action in
 * the low word), 0 for nothing; answers the item the caret should go to,
 * 0 for none.
 */
uint32_t gui_tree_key(const GuiTree *tree, uint32_t vk, uint32_t visible_rows,
                      uint32_t *expand_item_out, uint32_t *expand_action_out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_TREE_H_ */
