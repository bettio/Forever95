/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_COMBO_H_
#define _GUI_COMBO_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * A combo box's geometry and its keys, as Windows 95 lays them out and
 * answers them (ADR-137). Pure, so the host holds it to Q33COMBO's numbers.
 */

/* The kinds, a combo box's style's low two bits. */
#define GUI_CBS_SIMPLE 1U
#define GUI_CBS_DROPDOWN 2U
#define GUI_CBS_DROPDOWNLIST 3U
#define GUI_CBS_KIND_MASK 3U

/* The field's sunken edge, and the drop-down button's width inside it (SM_CXVSCROLL). */
#define GUI_COMBO_EDGE 2
#define GUI_COMBO_BUTTON 16
/* How far the field's edge and the edit inside it take from the selection field's height. */
#define GUI_COMBO_FIELD_FRAME 6

/* Where a combo box's parts are, in its client. */
typedef struct GuiComboLayout
{
    /* The field with its edge, at the box's top: the selection field and 3 pixels round it. */
    RECT field;
    /* Inside the edge, left of the button: what the field's brush fills. */
    RECT text;
    /* The edit, or where CBS_DROPDOWNLIST draws its item: 3 in, the selection field high. */
    RECT edit;
    /* The drop-down button, inside the edge; empty for CBS_SIMPLE. */
    RECT button;
} GuiComboLayout;

/* What a combo box's list does with a key handed to it as WM_KEYDOWN. */
typedef enum
{
    /* Not a key that works the list. */
    GuiComboKeyPass,
    /* The list drops, or goes up chosen. */
    GuiComboKeyFlip,
    /* The list's selection moves. */
    GuiComboKeyMove,
    /* Nothing at all: Up on a box with the extended interface, its list not down (99K2:57). */
    GuiComboKeyNone
} gui_combo_key_t;

/**
 * @brief The selection field's height, which CB_GETITEMHEIGHT(-1) answers,
 * for a font @p text_height pixels high: two more (Q33COMBO, ht: 18 for the
 * system font, 15 for a dialog's MS Sans Serif 8)
 */
int32_t gui_combo_field_height(int32_t text_height);

/**
 * @brief How tall a drop-down box is with its list up: its selection field,
 * @p field_height, and the field's frame (Q33COMBO, ht: 24 and 21)
 */
int32_t gui_combo_closed_height(int32_t field_height);

/**
 * @brief The parts of a combo box @p width pixels wide whose selection field
 * is @p field_height high
 *
 * @param kind GUI_CBS_SIMPLE, GUI_CBS_DROPDOWN or GUI_CBS_DROPDOWNLIST
 */
GuiComboLayout gui_combo_layout(uint32_t kind, int32_t width, int32_t field_height);

/**
 * @brief Where a drop-down list goes, on the screen: under the box, as wide as
 * it, or above it when below would pass @p bottom
 *
 * @param box The box's window, on the screen
 * @param[out] above_out Whether it went above
 */
RECT gui_combo_drop_rect(RECT box, int32_t list_height, int32_t bottom, bool *above_out);

/**
 * @brief What a combo box's list does with a key it is handed: F4 flips
 * the list, as Down does with CB_SETEXTENDEDUI while the list is up, and
 * the arrows, pages, Home and End move the selection (Q33COMBO, f4_d1,
 * ext_ui, keys_l). Which keys reach the list is its box's and its edit's
 * business: Enter and Escape never do while the list is down, and Alt with
 * an arrow arrives as F4.
 *
 * @param dropped Whether the list is down
 * @param extended_ui CB_SETEXTENDEDUI
 */
gui_combo_key_t gui_combo_list_key(uint32_t vk, bool dropped, bool extended_ui);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_COMBO_H_ */
