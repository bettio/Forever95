/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_combo.h"

static const RECT empty = {0, 0, 0, 0};

int32_t gui_combo_field_height(int32_t text_height)
{
    return text_height + 2;
}

int32_t gui_combo_closed_height(int32_t field_height)
{
    return field_height + GUI_COMBO_FIELD_FRAME;
}

/*
 * The field's sunken edge is two pixels; inside it the edit sits a pixel
 * further in, left of the button, which fills the edge's height on the
 * right (Q33COMBO, kid rc= and the cd_shut pixels).
 */
GuiComboLayout gui_combo_layout(uint32_t kind, int32_t width, int32_t field_height)
{
    GuiComboLayout layout;
    bool simple = kind == GUI_CBS_SIMPLE;
    int32_t closed = gui_combo_closed_height(field_height);
    int32_t text_right =
        simple ? width - GUI_COMBO_EDGE : width - GUI_COMBO_EDGE - GUI_COMBO_BUTTON;

    layout.field = (RECT) {0, 0, width, closed};
    layout.text = (RECT) {GUI_COMBO_EDGE, GUI_COMBO_EDGE, text_right, closed - GUI_COMBO_EDGE};
    layout.edit = (RECT) {GUI_COMBO_EDGE + 1, GUI_COMBO_EDGE + 1, text_right - 1,
                          GUI_COMBO_EDGE + 1 + field_height};
    layout.button = simple ? empty
                           : (RECT) {text_right, GUI_COMBO_EDGE, width - GUI_COMBO_EDGE,
                                     closed - GUI_COMBO_EDGE};

    return layout;
}

RECT gui_combo_drop_rect(RECT box, int32_t list_height, int32_t bottom, bool *above_out)
{
    RECT below = {box.left, box.bottom, box.right, box.bottom + list_height};

    *above_out = below.bottom > bottom && box.top - list_height >= 0;
    if (*above_out) {
        return (RECT) {box.left, box.top - list_height, box.right, box.top};
    }

    return below;
}

static bool moves_selection(uint32_t vk)
{
    return vk == VK_UP || vk == VK_DOWN || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_HOME ||
           vk == VK_END;
}

gui_combo_key_t gui_combo_list_key(uint32_t vk, bool dropped, bool extended_ui)
{
    if (vk == VK_F4 || (extended_ui && !dropped && vk == VK_DOWN)) {
        return GuiComboKeyFlip;
    }
    if (extended_ui && !dropped && vk == VK_UP) {
        return GuiComboKeyNone;
    }

    return moves_selection(vk) ? GuiComboKeyMove : GuiComboKeyPass;
}
