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
#define VK_LEFT 0x25U
#define VK_UP 0x26U
#define VK_RIGHT 0x27U
#define VK_DOWN 0x28U

/* LB_INITSTORAGE's answers grow sixteen items at a time (Q38LBOX, initstorage: 12 + 10 is 32). */
#define LISTBOX_ROOM_STEP 16U

#define LISTBOX_MAX_ITEM_HEIGHT 255

static bool valid(const GuiListBox *list, int32_t index)
{
    return index >= 0 && (uint32_t) index < list->count;
}

static bool several(const GuiListBox *list)
{
    return list->selecting != GuiListSingle;
}

static int32_t smaller(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

static int32_t larger(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

/* The whole columns the client shows, at least one. */
static int32_t columns_shown(const GuiListBox *list)
{
    int32_t shown = list->column_width > 0 ? list->width / list->column_width : 1;

    return shown > 0 ? shown : 1;
}

/* The last item that can be the top, so that the last page is full where it can be. */
/* From Wine's LISTBOX_GetMaxTopIndex (user32/listbox.c), changed November 2026. */
static int32_t last_top(const GuiListBox *list)
{
    int32_t last;

    if (list->variable) {
        int32_t page = list->height;

        for (last = (int32_t) list->count - 1; last >= 0; last--) {
            page -= list->items[last].height;
            if (page < 0) {
                break;
            }
        }
        if (last < (int32_t) list->count - 1) {
            last++;
        }
    } else if (list->columns) {
        int32_t columns = ((int32_t) list->count + list->rows - 1) / list->rows;

        last = (columns - columns_shown(list)) * list->rows;
    } else {
        last = (int32_t) list->count - list->rows;
    }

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
    if (list->columns) {
        list->top -= list->top % list->rows;
    }
}

static void grow_room(GuiListBox *list, uint32_t needed)
{
    if (needed > list->room) {
        list->room = (needed + LISTBOX_ROOM_STEP - 1U) / LISTBOX_ROOM_STEP * LISTBOX_ROOM_STEP;
    }
}

void gui_listbox_give(GuiListBox *list, GuiListBoxItem *items, uint32_t items_held, char *text,
                      uint32_t text_held)
{
    if (list->count != 0) {
        memcpy(items, list->items, list->count * sizeof(items[0]));
    }
    if (list->text_used != 0) {
        memcpy(text, list->text, list->text_used);
    }
    list->items = items;
    list->items_held = items_held;
    list->text = text;
    list->text_held = text_held;
}

bool gui_listbox_holds(const GuiListBox *list, uint32_t length)
{
    return list->count < list->items_held && length <= list->text_held - list->text_used;
}

void gui_listbox_init(GuiListBox *list, int32_t item_height)
{
    memset(list, 0, sizeof(*list));
    list->selection = -1;
    list->caret = -1;
    list->anchor = -1;
    list->item_height = item_height > 0 ? item_height : 1;
    list->rows = 1;
    list->strings = true;
    list->column_width = 1;
}

void gui_listbox_set_style(GuiListBox *list, uint32_t style)
{
    bool owner_drawn = (style & (GUI_LBS_OWNERDRAWFIXED | GUI_LBS_OWNERDRAWVARIABLE)) != 0;

    if ((style & GUI_LBS_EXTENDEDSEL) != 0) {
        list->selecting = GuiListExtended;
    } else if ((style & GUI_LBS_MULTIPLESEL) != 0) {
        list->selecting = GuiListMultiple;
    } else {
        list->selecting = GuiListSingle;
    }
    list->strings = !owner_drawn || (style & GUI_LBS_HASSTRINGS) != 0;
    list->variable = (style & GUI_LBS_OWNERDRAWVARIABLE) != 0;
    list->columns = (style & GUI_LBS_MULTICOLUMN) != 0;
}

int32_t gui_listbox_rows_for(int32_t client_height, int32_t item_height)
{
    int32_t rows = item_height > 0 ? client_height / item_height : 1;

    return rows > 0 ? rows : 1;
}

int32_t gui_listbox_integral_height(int32_t client_height, int32_t item_height)
{
    return item_height > 0 ? client_height / item_height * item_height : 0;
}

void gui_listbox_set_view(GuiListBox *list, int32_t width, int32_t height)
{
    list->width = width > 0 ? width : 0;
    list->height = height > 0 ? height : 0;
    list->rows = gui_listbox_rows_for(list->height, list->item_height);
    keep_top(list);
}

void gui_listbox_set_rows(GuiListBox *list, int32_t rows)
{
    list->rows = rows > 0 ? rows : 1;
    keep_top(list);
}

/* Room for one more item at @p index, its fields cleared: everything after it moves up. */
static int32_t make_room(GuiListBox *list, int32_t index, uint32_t length)
{
    if (index == -1) {
        index = (int32_t) list->count;
    }
    if (index < 0 || (uint32_t) index > list->count) {
        return GUI_LB_ERR;
    }
    if (list->count >= GUI_LISTBOX_ITEMS_MOST || length > GUI_LISTBOX_ITEM_TEXT_MOST ||
        !gui_listbox_holds(list, length)) {
        return GUI_LB_ERRSPACE;
    }

    /* The text goes where the item's place in the order puts it. */
    uint32_t offset = (uint32_t) index < list->count ? list->items[index].offset : list->text_used;

    memmove(&list->text[offset + length], &list->text[offset], list->text_used - offset);
    list->text_used += length;

    for (uint32_t at = (uint32_t) index; at < list->count; at++) {
        list->items[at].offset += length;
    }
    memmove(&list->items[index + 1], &list->items[index],
            (list->count - (uint32_t) index) * sizeof(list->items[0]));
    memset(&list->items[index], 0, sizeof(list->items[index]));
    list->items[index].offset = offset;
    list->items[index].length = (uint16_t) length;
    list->items[index].height = (uint8_t) list->item_height;
    list->count++;
    grow_room(list, list->count);

    if (list->selection >= index) {
        list->selection++;
    }
    if (list->anchor >= index) {
        list->anchor++;
    }

    /*
     * The first item takes the caret, which stays where it is as more come,
     * whatever comes before it (Q39ODRAW: lf's focus drawn on item 0, and lv's
     * too after six items sorted in ahead of it).
     */
    if (list->count == 1) {
        list->caret = 0;
    }

    return index;
}

int32_t gui_listbox_insert(GuiListBox *list, int32_t index, const char *text, uint32_t length)
{
    int32_t at = make_room(list, index, length);

    if (at >= 0) {
        memcpy(&list->text[list->items[at].offset], text, length);
    }

    return at;
}

int32_t gui_listbox_insert_data(GuiListBox *list, int32_t index, uint32_t data)
{
    int32_t at = make_room(list, index, 0);

    if (at >= 0) {
        list->items[at].data = data;
    }

    return at;
}

int32_t gui_listbox_sorted_position(const GuiListBox *list, GuiListCompare compare, void *context)
{
    int32_t low = 0;
    int32_t high = (int32_t) list->count - 1;

    while (low <= high) {
        int32_t middle = (low + high) / 2;
        int32_t order = compare(context, list, middle);

        if (order == 0) {
            return middle;
        }
        if (order > 0) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }

    return low;
}

/* A string in hand, read for the word sort. */
typedef struct SortedText
{
    const char *bytes;
    uint32_t length;
} SortedText;

static bool read_text(void *context, uint32_t offset, uint8_t *out, uint32_t count)
{
    const SortedText *text = context;

    memcpy(out, text->bytes + offset, count);

    return true;
}

static int32_t compare_text(void *context, const GuiListBox *list, int32_t index)
{
    SortedText *added = context;
    SortText added_text = {read_text, added, added->length};
    uint32_t item_length = 0;
    SortedText item = {gui_listbox_text(list, index, &item_length), 0};
    SortText item_text = {read_text, &item, item_length};

    item.length = item_length;
    if (item.bytes == NULL) {
        return -1;
    }

    sort_result_t order = sort_compare(&item_text, &added_text, SORT_IGNORE_CASE);

    return order == SortGreater ? 1 : (order == SortEqual ? 0 : -1);
}

int32_t gui_listbox_sorted_index(const GuiListBox *list, const char *text, uint32_t length)
{
    SortedText added = {text, length};

    return gui_listbox_sorted_position(list, compare_text, &added);
}

/* A listed name's kind, in LB_DIR's order: a file, a folder in brackets, a drive. */
static uint32_t dir_rank(const char *text, uint32_t length)
{
    if (length == 0 || text[0] != '[') {
        return 0;
    }

    return length > 1 && text[1] == '-' ? 2U : 1U;
}

static int32_t compare_dir_text(void *context, const GuiListBox *list, int32_t index)
{
    SortedText *added = context;
    uint32_t item_length = 0;
    const char *item = gui_listbox_text(list, index, &item_length);

    if (item == NULL) {
        return -1;
    }

    uint32_t item_rank = dir_rank(item, item_length);
    uint32_t added_rank = dir_rank(added->bytes, added->length);

    if (item_rank != added_rank) {
        return item_rank > added_rank ? 1 : -1;
    }

    return compare_text(context, list, index);
}

int32_t gui_listbox_dir_index(const GuiListBox *list, const char *text, uint32_t length)
{
    SortedText added = {text, length};

    return gui_listbox_sorted_position(list, compare_dir_text, &added);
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
        list->items[at].offset -= gone.length;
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
    if (list->anchor == index) {
        list->anchor = -1;
    } else if (list->anchor > index) {
        list->anchor--;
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
    list->anchor = -1;
    list->top = 0;
    list->left = 0;
}

int32_t gui_listbox_init_storage(GuiListBox *list, uint32_t items)
{
    uint32_t needed = list->count + items;

    if (items > GUI_LISTBOX_ITEMS_MOST || needed > GUI_LISTBOX_ITEMS_MOST) {
        return GUI_LB_ERRSPACE;
    }
    grow_room(list, needed);

    return (int32_t) list->room;
}

int32_t gui_listbox_text_length(const GuiListBox *list, int32_t index)
{
    if (!valid(list, index)) {
        return GUI_LB_ERR;
    }

    return list->strings ? (int32_t) list->items[index].length : (int32_t) sizeof(uint32_t);
}

const char *gui_listbox_text(const GuiListBox *list, int32_t index, uint32_t *length_out)
{
    if (!valid(list, index) || !list->strings) {
        return NULL;
    }

    *length_out = list->items[index].length;

    return &list->text[list->items[index].offset];
}

int32_t gui_listbox_select(GuiListBox *list, int32_t index)
{
    if (several(list)) {
        return GUI_LB_ERR;
    }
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

int32_t gui_listbox_current(const GuiListBox *list)
{
    return several(list) ? list->caret : list->selection;
}

bool gui_listbox_is_selected(const GuiListBox *list, int32_t index)
{
    if (!valid(list, index)) {
        return false;
    }

    return several(list) ? list->items[index].selected : index == list->selection;
}

int32_t gui_listbox_get_sel(const GuiListBox *list, int32_t index)
{
    return valid(list, index) ? (gui_listbox_is_selected(list, index) ? 1 : 0) : GUI_LB_ERR;
}

int32_t gui_listbox_set_sel(GuiListBox *list, bool select, int32_t index)
{
    if (!several(list) || (index != -1 && !valid(list, index))) {
        return GUI_LB_ERR;
    }

    if (index == -1) {
        return gui_listbox_select_range(list, select, 0, (int32_t) list->count - 1);
    }
    if (select) {
        list->caret = index;
    }

    return gui_listbox_select_range(list, select, index, index);
}

int32_t gui_listbox_caret(const GuiListBox *list)
{
    return list->caret >= 0 ? list->caret : 0;
}

int32_t gui_listbox_select_range(GuiListBox *list, bool select, int32_t first, int32_t last)
{
    if (!several(list)) {
        return GUI_LB_ERR;
    }
    if (first < 0) {
        first = 0;
    }
    if (last >= (int32_t) list->count) {
        last = (int32_t) list->count - 1;
    }
    for (int32_t index = first; index <= last; index++) {
        list->items[index].selected = select;
    }

    return 0;
}

int32_t gui_listbox_selected_count(const GuiListBox *list)
{
    if (!several(list)) {
        return GUI_LB_ERR;
    }

    int32_t selected = 0;

    for (uint32_t index = 0; index < list->count; index++) {
        selected += list->items[index].selected ? 1 : 0;
    }

    return selected;
}

int32_t gui_listbox_selected_items(const GuiListBox *list, int32_t from, int32_t *out, int32_t most)
{
    if (!several(list)) {
        return GUI_LB_ERR;
    }

    int32_t written = 0;

    for (uint32_t index = (uint32_t) from; index < list->count && written < most; index++) {
        if (list->items[index].selected) {
            out[written++] = (int32_t) index;
        }
    }

    return written;
}

int32_t gui_listbox_set_caret(GuiListBox *list, int32_t index)
{
    if (!valid(list, index)) {
        return GUI_LB_ERR;
    }

    list->caret = index;
    gui_listbox_show_item(list, index);

    return 0;
}

int32_t gui_listbox_set_anchor(GuiListBox *list, int32_t index)
{
    if (!valid(list, index)) {
        return GUI_LB_ERR;
    }

    list->anchor = index;

    return 0;
}

/* Every item from @p first to @p last selected and every other one not, as LBS_EXTENDEDSEL's
 * range is. */
static void select_only(GuiListBox *list, int32_t first, int32_t last)
{
    for (int32_t index = 0; index < (int32_t) list->count; index++) {
        list->items[index].selected = index >= first && index <= last;
    }
}

/* The caret onto @p index, the selection following it as the mode says. */
/* From Wine's LISTBOX_MoveCaret (user32/listbox.c), changed November 2026. */
static void move_caret(GuiListBox *list, int32_t index)
{
    if (list->selecting == GuiListExtended) {
        if (list->anchor != -1) {
            select_only(list, smaller(index, list->anchor), larger(index, list->anchor));
        }
    } else if (list->selecting == GuiListSingle) {
        list->selection = index;
    }
    list->caret = index;
    gui_listbox_show_item(list, index);
}

static void toggle(GuiListBox *list, int32_t index)
{
    list->items[index].selected = !list->items[index].selected;
}

/* From Wine's LISTBOX_HandleLButtonDown (user32/listbox.c), changed November 2026. */
void gui_listbox_press(GuiListBox *list, int32_t index, bool shift, bool control)
{
    if (!valid(list, index)) {
        return;
    }
    if (!several(list)) {
        list->anchor = index;
        move_caret(list, index);
        return;
    }
    if (!shift) {
        list->anchor = index;
    }
    if (control) {
        list->caret = index;
        gui_listbox_show_item(list, index);
        /*
         * Ctrl with Shift adds the range from the anchor and keeps the rest
         * (PROVISIONAL: Q38LBOX's Ctrl presses missed the box; Windows'
         * documented keyboard interface).
         */
        if (shift && list->selecting == GuiListExtended && list->anchor != -1) {
            (void) gui_listbox_select_range(list, true, smaller(index, list->anchor),
                                            larger(index, list->anchor));
        } else {
            toggle(list, index);
        }
        return;
    }
    move_caret(list, index);
    if (list->selecting == GuiListMultiple) {
        toggle(list, index);
    }
}

void gui_listbox_drag(GuiListBox *list, int32_t index)
{
    if (valid(list, index)) {
        move_caret(list, index);
    }
}

void gui_listbox_key_move(GuiListBox *list, int32_t target, bool shift, bool control)
{
    if (!valid(list, target)) {
        return;
    }

    /*
     * In LBS_EXTENDEDSEL, Ctrl and add mode move only the caret (PROVISIONAL:
     * Q38LBOX's Ctrl keys reached another box; Windows' documented keyboard
     * interface).
     */
    if (list->selecting == GuiListExtended && !shift && (control || list->add_mode)) {
        list->caret = target;
        gui_listbox_show_item(list, target);
        return;
    }

    /*
     * The anchor goes with the caret, but for Shift in LBS_EXTENDEDSEL. That
     * LBS_MULTIPLESEL's moves it too is PROVISIONAL: Q38LBOX's a_keys only
     * show it on the item a key moved to and Space then took.
     */
    if (list->selecting != GuiListExtended || !shift) {
        list->anchor = target;
    }
    move_caret(list, target);
}

void gui_listbox_space(GuiListBox *list)
{
    if (!valid(list, list->caret)) {
        return;
    }
    if (list->selecting == GuiListMultiple ||
        (list->selecting == GuiListExtended && list->add_mode)) {
        toggle(list, list->caret);
        /*
         * The anchor goes to the item toggled (PROVISIONAL: in Q38LBOX's a_keys
         * the key that moved the caret there had put it there already).
         */
        list->anchor = list->caret;
    } else if (list->selecting == GuiListExtended) {
        list->anchor = list->caret;
        move_caret(list, list->caret);
    }
}

void gui_listbox_toggle_add_mode(GuiListBox *list)
{
    if (list->selecting == GuiListExtended) {
        list->add_mode = !list->add_mode;
    }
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
    if (!list->strings) {
        return GUI_LB_ERR;
    }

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

int32_t gui_listbox_find_data(const GuiListBox *list, int32_t after, uint32_t data)
{
    uint32_t start = valid(list, after) ? (uint32_t) after + 1U : 0U;

    for (uint32_t step = 0; step < list->count; step++) {
        uint32_t at = (start + step) % list->count;

        if (list->items[at].data == data) {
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

int32_t gui_listbox_set_item_height(GuiListBox *list, int32_t index, int32_t height)
{
    if (height < 1 || height > LISTBOX_MAX_ITEM_HEIGHT) {
        return GUI_LB_ERR;
    }
    if (list->variable) {
        if (!valid(list, index)) {
            return GUI_LB_ERR;
        }
        list->items[index].height = (uint8_t) height;
    } else {
        list->item_height = height;
        list->rows = gui_listbox_rows_for(list->height, height);
    }
    keep_top(list);

    return 0;
}

int32_t gui_listbox_item_height(const GuiListBox *list, int32_t index)
{
    if (list->variable && list->count > 0) {
        return valid(list, index) ? (int32_t) list->items[index].height : GUI_LB_ERR;
    }

    return list->item_height;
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

    int32_t top;

    if (index <= list->top) {
        top = index;
    } else if (list->columns) {
        int32_t shown = columns_shown(list);

        if (index < list->top + list->rows * shown) {
            return;
        }
        top = index - list->rows * (shown - 1);
    } else if (list->variable) {
        int32_t used = list->items[index].height;

        for (top = index; top > list->top; top--) {
            used += list->items[top - 1].height;
            if (used > list->height) {
                break;
            }
        }
    } else {
        if (index < list->top + list->rows) {
            return;
        }
        top = index - list->rows + 1;
    }
    list->top = top;
    keep_top(list);
}

/* From Wine's LISTBOX_GetCurrentPageSize (user32/listbox.c), changed November 2026. */
int32_t gui_listbox_page(const GuiListBox *list)
{
    if (!list->variable) {
        return list->rows;
    }

    int32_t used = 0;
    int32_t index = list->top;

    for (; index < (int32_t) list->count; index++) {
        used += list->items[index].height;
        if (used > list->height) {
            break;
        }
    }

    return index == list->top ? 1 : index - list->top;
}

/* From Wine's LISTBOX_GetItemRect (user32/listbox.c), changed November 2026. */
RECT gui_listbox_item_rect(const GuiListBox *list, int32_t index)
{
    RECT rect = {0, 0, list->width, list->height};

    if (list->columns) {
        int32_t column = index / list->rows - list->top / list->rows;

        rect.left = column * list->column_width;
        rect.right = rect.left + list->column_width;
        rect.top = (index % list->rows) * list->item_height;
        rect.bottom = rect.top + list->item_height;
    } else if (list->variable) {
        if (valid(list, index)) {
            if (index < list->top) {
                for (int32_t at = list->top - 1; at >= index; at--) {
                    rect.top -= list->items[at].height;
                }
            } else {
                for (int32_t at = list->top; at < index; at++) {
                    rect.top += list->items[at].height;
                }
            }
            rect.bottom = rect.top + list->items[index].height;
        }
    } else {
        rect.top = (index - list->top) * list->item_height;
        rect.bottom = rect.top + list->item_height;
    }

    return rect;
}

/* From Wine's LISTBOX_GetItemFromPoint (user32/listbox.c), changed November 2026. */
int32_t gui_listbox_item_from(const GuiListBox *list, int32_t x, int32_t y)
{
    int32_t index = list->top;

    if (list->count == 0) {
        return -1;
    }
    if (list->variable) {
        int32_t at = 0;

        if (y >= 0) {
            while (index < (int32_t) list->count) {
                at += list->items[index].height;
                if (at > y) {
                    break;
                }
                index++;
            }
        } else {
            while (index > 0) {
                index--;
                at -= list->items[index].height;
                if (at <= y) {
                    break;
                }
            }
        }
    } else if (list->columns) {
        if (y >= list->item_height * list->rows) {
            return -1;
        }
        if (y >= 0) {
            index += y / list->item_height;
        }
        if (x >= 0) {
            index += (x / list->column_width) * list->rows;
        } else {
            index -= ((x + 1) / list->column_width - 1) * list->rows;
        }
    } else {
        index += y / list->item_height;
    }
    if (index < 0) {
        return 0;
    }

    return index < (int32_t) list->count ? index : -1;
}

int32_t gui_listbox_item_at(const GuiListBox *list, int32_t y)
{
    return y < 0 ? -1 : gui_listbox_item_from(list, 0, y);
}

int32_t gui_listbox_item_top(const GuiListBox *list, int32_t index)
{
    return gui_listbox_item_rect(list, index).top;
}

/* From Wine's LB_ITEMFROMPOINT (user32/listbox.c), changed November 2026. */
uint32_t gui_listbox_item_from_point(const GuiListBox *list, int32_t x, int32_t y)
{
    bool inside = true;

    /* An empty box answers no item, outside (PROVISIONAL: Windows 9x's, as Wine notes). */
    if (list->count == 0) {
        return GUI_LB_OUTSIDE;
    }
    if (x < 0 || y < 0 || x >= list->width || y >= list->height) {
        x = larger(0, smaller(x, list->width - 1));
        y = larger(0, smaller(y, list->height - 1));
        inside = false;
    }

    int32_t index = gui_listbox_item_from(list, x, y);

    if (index == -1) {
        index = (int32_t) list->count - 1;
        inside = false;
    }

    return (uint32_t) index | (inside ? 0U : GUI_LB_OUTSIDE);
}

/* From Wine's LISTBOX_HandleKeyDown (user32/listbox.c), changed November 2026. */
int32_t gui_listbox_key_target(const GuiListBox *list, uint32_t vk)
{
    if (list->count == 0) {
        return -1;
    }

    int32_t from = list->caret;
    int32_t last = (int32_t) list->count - 1;
    int32_t page = gui_listbox_page(list) > 1 ? gui_listbox_page(list) - 1 : 1;
    int32_t to;

    if (list->columns) {
        page = columns_shown(list) * list->rows - 1;
    }
    switch (vk) {
    case VK_LEFT:
        if (list->columns) {
            if (from >= list->rows) {
                to = from - list->rows;
            } else if (from < 0) {
                to = 0;
            } else {
                return -1;
            }
            break;
        }
        to = from < 0 ? 0 : from - 1;
        break;
    case VK_UP:
        to = from < 0 ? 0 : from - 1;
        break;
    case VK_RIGHT:
        if (list->columns) {
            to = from < 0 ? 0 : smaller(from + list->rows, last);
            break;
        }
        to = from < 0 ? 0 : from + 1;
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
    *page_out = gui_listbox_page(list);
    *pos_out = list->top;

    return (int32_t) list->count > *page_out;
}

/* From Wine's LISTBOX_UpdateScroll (user32/listbox.c), changed November 2026. */
bool gui_listbox_column_bar(const GuiListBox *list, int32_t *max_out, int32_t *page_out,
                            int32_t *pos_out)
{
    int32_t columns = ((int32_t) list->count + list->rows - 1) / list->rows;

    *max_out = list->count > 0 ? ((int32_t) list->count - 1) / list->rows : 0;
    *page_out = columns_shown(list);
    *pos_out = list->top / list->rows;

    return columns > *page_out;
}

/* From Wine's LISTBOX_UpdateScroll (user32/listbox.c), changed November 2026. */
bool gui_listbox_extent_bar(const GuiListBox *list, int32_t *max_out, int32_t *page_out,
                            int32_t *pos_out)
{
    *max_out = list->extent > 0 ? list->extent - 1 : 0;
    *page_out = list->width;
    *pos_out = list->left;

    return list->extent > list->width;
}

/* From Wine's LISTBOX_SetHorizontalExtent (user32/listbox.c), changed November 2026. */
void gui_listbox_set_extent(GuiListBox *list, int32_t extent)
{
    if (list->columns) {
        return;
    }

    list->extent = extent > 0 ? extent : 0;
    if (list->left > list->extent - list->width) {
        list->left = larger(0, list->extent - list->width);
    }
}

void gui_listbox_set_column_width(GuiListBox *list, int32_t width)
{
    list->column_width = width > 0 ? width : 1;
    keep_top(list);
}

void gui_listbox_set_column(GuiListBox *list, int32_t column)
{
    if (list->columns) {
        list->top = column * list->rows;
        keep_top(list);
    }
}
