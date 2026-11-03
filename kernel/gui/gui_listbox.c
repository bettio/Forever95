/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "gui_listbox.h"

#include "codepage.h"
#include "libk.h"
#include "sort.h"

#define VK_PRIOR 0x21U
#define VK_NEXT 0x22U
#define VK_END 0x23U
#define VK_HOME 0x24U
#define VK_UP 0x26U
#define VK_DOWN 0x28U

static bool valid(const GuiListBox *list, int32_t index)
{
    return index >= 0 && (uint32_t) index < list->count;
}

/* From Wine's LISTBOX_GetMaxTopIndex (user32/listbox.c), changed November 2026. */
static int32_t last_top(const GuiListBox *list)
{
    int32_t last = (int32_t) list->count - list->rows;

    return last > 0 ? last : 0;
}

/* From Wine's LISTBOX_SetTopItem (user32/listbox.c), changed November 2026. */
static void keep_top(GuiListBox *list)
{
    if (list->top > last_top(list)) {
        list->top = last_top(list);
    }
    if (list->top < 0) {
        list->top = 0;
    }
}

void gui_listbox_init(GuiListBox *list, int32_t item_height)
{
    memset(list, 0, sizeof(*list));
    list->selection = -1;
    list->caret = -1;
    list->item_height = item_height > 0 ? item_height : 1;
    list->rows = 1;
}

int32_t gui_listbox_rows_for(int32_t client_height, int32_t item_height)
{
    int32_t rows = item_height > 0 ? client_height / item_height : 1;

    return rows > 0 ? rows : 1;
}

int32_t gui_listbox_integral_height(int32_t client_height, int32_t item_height)
{
    return gui_listbox_rows_for(client_height, item_height) * item_height;
}

void gui_listbox_set_rows(GuiListBox *list, int32_t rows)
{
    list->rows = rows > 0 ? rows : 1;
    keep_top(list);
}

int32_t gui_listbox_insert(GuiListBox *list, int32_t index, const char *text, uint32_t length)
{
    if (index == -1) {
        index = (int32_t) list->count;
    }
    if (index < 0 || (uint32_t) index > list->count) {
        return GUI_LB_ERR;
    }
    if (list->count == GUI_LISTBOX_ITEMS || length > GUI_LISTBOX_TEXT_SIZE - list->text_used) {
        return GUI_LB_ERRSPACE;
    }

    /* The text goes where the item's place in the order puts it. */
    uint32_t offset = (uint32_t) index < list->count ? list->items[index].offset : list->text_used;

    memmove(&list->text[offset + length], &list->text[offset], list->text_used - offset);
    memcpy(&list->text[offset], text, length);
    list->text_used += length;

    for (uint32_t at = (uint32_t) index; at < list->count; at++) {
        list->items[at].offset = (uint16_t) (list->items[at].offset + length);
    }
    memmove(&list->items[index + 1], &list->items[index],
            (list->count - (uint32_t) index) * sizeof(list->items[0]));
    list->items[index].offset = (uint16_t) offset;
    list->items[index].length = (uint16_t) length;
    list->items[index].data = 0;
    list->count++;

    if (list->selection >= index) {
        list->selection++;
    }
    if (list->caret >= index) {
        list->caret++;
    }

    return index;
}

int32_t gui_listbox_delete(GuiListBox *list, int32_t index, uint32_t *data_out)
{
    if (!valid(list, index)) {
        return GUI_LB_ERR;
    }

    GuiListBoxItem gone = list->items[index];

    if (data_out != NULL) {
        *data_out = gone.data;
    }

    memmove(&list->text[gone.offset], &list->text[gone.offset + gone.length],
            list->text_used - gone.offset - gone.length);
    list->text_used -= gone.length;
    memmove(&list->items[index], &list->items[index + 1],
            (list->count - (uint32_t) index - 1U) * sizeof(list->items[0]));
    list->count--;
    for (uint32_t at = (uint32_t) index; at < list->count; at++) {
        list->items[at].offset = (uint16_t) (list->items[at].offset - gone.length);
    }

    if (list->selection == index) {
        list->selection = -1;
    } else if (list->selection > index) {
        list->selection--;
    }
    if (list->caret == index) {
        list->caret = -1;
    } else if (list->caret > index) {
        list->caret--;
    }
    keep_top(list);

    return (int32_t) list->count;
}

void gui_listbox_reset(GuiListBox *list)
{
    list->count = 0;
    list->text_used = 0;
    list->selection = -1;
    list->caret = -1;
    list->top = 0;
}

int32_t gui_listbox_text_length(const GuiListBox *list, int32_t index)
{
    return valid(list, index) ? (int32_t) list->items[index].length : GUI_LB_ERR;
}

const char *gui_listbox_text(const GuiListBox *list, int32_t index, uint32_t *length_out)
{
    if (!valid(list, index)) {
        return NULL;
    }

    *length_out = list->items[index].length;

    return &list->text[list->items[index].offset];
}

int32_t gui_listbox_select(GuiListBox *list, int32_t index)
{
    if (index == -1) {
        list->selection = -1;
        return GUI_LB_ERR;
    }
    if (!valid(list, index)) {
        return GUI_LB_ERR;
    }

    list->selection = index;
    list->caret = index;
    gui_listbox_show_item(list, index);

    return index;
}

static bool same_prefix(const char *item, uint32_t item_length, const char *text, uint32_t length,
                        bool exact)
{
    if (item_length < length || (exact && item_length != length)) {
        return false;
    }
    for (uint32_t at = 0; at < length; at++) {
        if (codepage_upper_1252((uint8_t) item[at]) != codepage_upper_1252((uint8_t) text[at])) {
            return false;
        }
    }

    return true;
}

int32_t gui_listbox_find(const GuiListBox *list, int32_t after, const char *text, uint32_t length,
                         bool exact)
{
    uint32_t start = valid(list, after) ? (uint32_t) after + 1U : 0U;

    for (uint32_t step = 0; step < list->count; step++) {
        uint32_t at = (start + step) % list->count;

        if (same_prefix(&list->text[list->items[at].offset], list->items[at].length, text, length,
                        exact)) {
            return (int32_t) at;
        }
    }

    return GUI_LB_ERR;
}

int32_t gui_listbox_set_data(GuiListBox *list, int32_t index, uint32_t data)
{
    if (!valid(list, index)) {
        return GUI_LB_ERR;
    }

    list->items[index].data = data;

    return 1;
}

int32_t gui_listbox_data(const GuiListBox *list, int32_t index)
{
    return valid(list, index) ? (int32_t) list->items[index].data : GUI_LB_ERR;
}

int32_t gui_listbox_set_top(GuiListBox *list, int32_t index)
{
    if (!valid(list, index)) {
        return GUI_LB_ERR;
    }

    list->top = index;
    keep_top(list);

    return 0;
}

/* From Wine's LISTBOX_MakeItemVisible (user32/listbox.c), changed November 2026. */
void gui_listbox_show_item(GuiListBox *list, int32_t index)
{
    if (!valid(list, index)) {
        return;
    }
    if (index < list->top) {
        list->top = index;
    } else if (index >= list->top + list->rows) {
        list->top = index - list->rows + 1;
    }
    keep_top(list);
}

int32_t gui_listbox_item_at(const GuiListBox *list, int32_t y)
{
    if (y < 0) {
        return -1;
    }

    int32_t index = list->top + y / list->item_height;

    return valid(list, index) ? index : -1;
}

int32_t gui_listbox_item_top(const GuiListBox *list, int32_t index)
{
    return (index - list->top) * list->item_height;
}

/* From Wine's LISTBOX_HandleKeyDown (user32/listbox.c), changed November 2026. */
int32_t gui_listbox_key_target(const GuiListBox *list, uint32_t vk)
{
    if (list->count == 0) {
        return -1;
    }

    int32_t from = list->caret;
    int32_t last = (int32_t) list->count - 1;
    int32_t page = list->rows > 1 ? list->rows - 1 : 1;
    int32_t to;

    switch (vk) {
    case VK_UP:
        to = from < 0 ? 0 : from - 1;
        break;
    case VK_DOWN:
        to = from < 0 ? 0 : from + 1;
        break;
    case VK_PRIOR:
        to = from < 0 ? 0 : from - page;
        break;
    case VK_NEXT:
        to = from < 0 ? 0 : from + page;
        break;
    case VK_HOME:
        to = 0;
        break;
    case VK_END:
        to = last;
        break;
    default:
        return -1;
    }

    if (to < 0) {
        to = 0;
    }
    if (to > last) {
        to = last;
    }

    return to;
}

/* From Wine's LISTBOX_UpdateScroll (user32/listbox.c), changed November 2026. */
bool gui_listbox_bar(const GuiListBox *list, int32_t *max_out, int32_t *page_out, int32_t *pos_out)
{
    *max_out = list->count > 0 ? (int32_t) list->count - 1 : 0;
    *page_out = list->rows;
    *pos_out = list->top;

    return (int32_t) list->count > list->rows;
}

/* A string in hand, read for the word sort. */
typedef struct SortedText
{
    const char *bytes;
} SortedText;

static bool read_text(void *context, uint32_t offset, uint8_t *out, uint32_t count)
{
    const SortedText *text = context;

    memcpy(out, text->bytes + offset, count);

    return true;
}

int32_t gui_listbox_sorted_index(const GuiListBox *list, const char *text, uint32_t length)
{
    SortedText added = {text};
    SortText added_text = {read_text, &added, length};
    uint32_t index = 0;

    while (index < list->count) {
        uint32_t item_length = 0;
        SortedText item = {gui_listbox_text(list, (int32_t) index, &item_length)};
        SortText item_text = {read_text, &item, item_length};

        if (sort_compare(&item_text, &added_text, SORT_IGNORE_CASE) == SortGreater) {
            break;
        }
        index++;
    }

    return (int32_t) index;
}
