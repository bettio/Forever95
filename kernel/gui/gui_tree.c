/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_tree.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "libk.h"

/* The keys the tree answers, as WM_KEYDOWN gives them. */
#define VK_BACK 0x08U
#define VK_PRIOR 0x21U
#define VK_NEXT 0x22U
#define VK_END 0x23U
#define VK_HOME 0x24U
#define VK_LEFT 0x25U
#define VK_UP 0x26U
#define VK_RIGHT 0x27U
#define VK_DOWN 0x28U
#define VK_MULTIPLY 0x6AU
#define VK_ADD 0x6BU
#define VK_SUBTRACT 0x6DU

/* The space between an item's picture and its label, and the label's own margins. */
#define LABEL_GAP 3
#define LABEL_MARGINS 6

static int32_t slot_of(const GuiTree *tree, uint32_t handle)
{
    uint32_t low = handle & 0xFFFFU;

    if ((handle & 0xFFFF0000U) != GUI_TREE_HANDLE_MARK || low == 0 || low > GUI_TREE_ITEMS ||
        !tree->items[low - 1].used) {
        return -1;
    }

    return (int32_t) low - 1;
}

static uint32_t handle_of(uint32_t link)
{
    return link != 0 ? GUI_TREE_HANDLE_MARK | link : 0;
}

void gui_tree_init(GuiTree *tree)
{
    memset(tree, 0, sizeof(*tree));
}

const GuiTreeItem *gui_tree_item(const GuiTree *tree, uint32_t handle)
{
    int32_t slot = slot_of(tree, handle);

    return slot >= 0 ? &tree->items[slot] : NULL;
}

const char *gui_tree_text(const GuiTree *tree, uint32_t handle, uint32_t *length_out)
{
    const GuiTreeItem *item = gui_tree_item(tree, handle);

    if (item == NULL) {
        return NULL;
    }
    *length_out = item->text_length;

    return &tree->text[item->text_offset];
}

/* Case folded as COMCTL32's TVI_SORT compares, ASCII letters only (PROVISIONAL). */
static int32_t compare_text(const char *a, uint32_t a_length, const char *b, uint32_t b_length)
{
    for (uint32_t index = 0; index < a_length && index < b_length; index++) {
        int32_t left = (unsigned char) a[index];
        int32_t right = (unsigned char) b[index];

        left = left >= 'a' && left <= 'z' ? left - ('a' - 'A') : left;
        right = right >= 'a' && right <= 'z' ? right - ('a' - 'A') : right;
        if (left != right) {
            return left - right;
        }
    }

    return (int32_t) a_length - (int32_t) b_length;
}

/* The link to an item's first child, or to the first root for none. */
static uint8_t *children_of(GuiTree *tree, uint8_t parent)
{
    return parent != 0 ? &tree->items[parent - 1].first_child : &tree->first;
}

static bool text_fits(const GuiTree *tree, uint32_t length)
{
    return length <= GUI_TREE_TEXT_SIZE - tree->text_used;
}

uint32_t gui_tree_insert(GuiTree *tree, uint32_t parent, uint32_t after, const GuiTreeNew *item)
{
    uint8_t parent_link = 0;
    int32_t slot = -1;

    if (parent != 0 && parent != GUI_TVI_ROOT) {
        int32_t parent_slot = slot_of(tree, parent);

        if (parent_slot < 0) {
            return 0;
        }
        parent_link = (uint8_t) (parent_slot + 1);
    }
    for (uint32_t index = 0; index < GUI_TREE_ITEMS && slot < 0; index++) {
        if (!tree->items[index].used) {
            slot = (int32_t) index;
        }
    }
    if (slot < 0 || !text_fits(tree, item->text_length)) {
        return 0;
    }

    GuiTreeItem *made = &tree->items[slot];
    uint8_t link = (uint8_t) (slot + 1);

    memset(made, 0, sizeof(*made));
    made->used = true;
    made->parent = parent_link;
    made->text_offset = (uint16_t) tree->text_used;
    made->text_length = (uint16_t) item->text_length;
    made->state = item->state & ~GUI_TVIS_SELECTED;
    made->image = item->image;
    made->selected_image = item->selected_image;
    made->children = item->children;
    made->param = item->param;
    if (item->text_length != 0) {
        memcpy(&tree->text[tree->text_used], item->text, item->text_length);
    }
    tree->text_used += item->text_length;

    uint8_t *place = children_of(tree, parent_link);
    int32_t sibling = after != GUI_TVI_FIRST && after != GUI_TVI_LAST && after != GUI_TVI_SORT
                          ? slot_of(tree, after)
                          : -1;

    if (after == GUI_TVI_FIRST) {
        made->next = *place;
        *place = link;
    } else if (after == GUI_TVI_SORT) {
        while (*place != 0) {
            const GuiTreeItem *at = &tree->items[*place - 1];

            if (compare_text(&tree->text[at->text_offset], at->text_length, item->text,
                             item->text_length) > 0) {
                break;
            }
            place = &tree->items[*place - 1].next;
        }
        made->next = *place;
        *place = link;
    } else if (sibling >= 0 && tree->items[sibling].parent == parent_link) {
        made->next = tree->items[sibling].next;
        tree->items[sibling].next = link;
    } else {
        while (*place != 0) {
            place = &tree->items[*place - 1].next;
        }
        *place = link;
    }

    return handle_of(link);
}

/* The text pool closed up over one item's text. */
static void drop_text(GuiTree *tree, const GuiTreeItem *item)
{
    uint32_t end = (uint32_t) item->text_offset + item->text_length;

    memmove(&tree->text[item->text_offset], &tree->text[end], tree->text_used - end);
    tree->text_used -= item->text_length;
    for (uint32_t index = 0; index < GUI_TREE_ITEMS; index++) {
        GuiTreeItem *other = &tree->items[index];

        if (other->used && other->text_offset > item->text_offset) {
            other->text_offset = (uint16_t) (other->text_offset - item->text_length);
        }
    }
}

/* An item and everything under it freed, already unlinked from its siblings. */
static void free_subtree(GuiTree *tree, uint8_t link)
{
    GuiTreeItem *item = &tree->items[link - 1];

    while (item->first_child != 0) {
        uint8_t child = item->first_child;

        item->first_child = tree->items[child - 1].next;
        free_subtree(tree, child);
    }
    if (tree->caret == link) {
        tree->caret = 0;
    }
    drop_text(tree, item);
    memset(item, 0, sizeof(*item));
}

bool gui_tree_delete(GuiTree *tree, uint32_t handle)
{
    if (handle == 0 || handle == GUI_TVI_ROOT) {
        gui_tree_init(tree);
        return true;
    }

    int32_t slot = slot_of(tree, handle);

    if (slot < 0) {
        return false;
    }

    uint8_t link = (uint8_t) (slot + 1);
    uint8_t *place = children_of(tree, tree->items[slot].parent);

    while (*place != link) {
        place = &tree->items[*place - 1].next;
    }
    *place = tree->items[slot].next;
    free_subtree(tree, link);

    return true;
}

bool gui_tree_set_text(GuiTree *tree, uint32_t handle, const char *text, uint32_t length)
{
    int32_t slot = slot_of(tree, handle);

    if (slot < 0 ||
        length > GUI_TREE_TEXT_SIZE - (tree->text_used - tree->items[slot].text_length)) {
        return false;
    }

    GuiTreeItem *item = &tree->items[slot];

    drop_text(tree, item);
    item->text_offset = (uint16_t) tree->text_used;
    item->text_length = (uint16_t) length;
    if (length != 0) {
        memcpy(&tree->text[tree->text_used], text, length);
    }
    tree->text_used += length;

    return true;
}

bool gui_tree_set_state(GuiTree *tree, uint32_t handle, uint32_t state, uint32_t mask)
{
    int32_t slot = slot_of(tree, handle);

    if (slot < 0) {
        return false;
    }
    mask &= ~GUI_TVIS_SELECTED;
    tree->items[slot].state = (tree->items[slot].state & ~mask) | (state & mask);

    return true;
}

bool gui_tree_set_fields(GuiTree *tree, uint32_t handle, const int32_t *image,
                         const int32_t *selected_image, const int32_t *children,
                         const uint32_t *param)
{
    int32_t slot = slot_of(tree, handle);

    if (slot < 0) {
        return false;
    }

    GuiTreeItem *item = &tree->items[slot];

    if (image != NULL) {
        item->image = *image;
    }
    if (selected_image != NULL) {
        item->selected_image = *selected_image;
    }
    if (children != NULL) {
        item->children = *children;
    }
    if (param != NULL) {
        item->param = *param;
    }

    return true;
}

int32_t gui_tree_depth(const GuiTree *tree, uint32_t handle)
{
    int32_t slot = slot_of(tree, handle);
    int32_t depth = 0;

    if (slot < 0) {
        return -1;
    }
    for (uint8_t up = tree->items[slot].parent; up != 0; up = tree->items[up - 1].parent) {
        depth++;
    }

    return depth;
}

bool gui_tree_has_button(const GuiTree *tree, uint32_t handle)
{
    const GuiTreeItem *item = gui_tree_item(tree, handle);

    return item != NULL && (item->first_child != 0 || item->children != 0);
}

/* The visible rows in order, from the first root: an expanded item's children follow it. */
typedef struct RowWalk
{
    GuiTreeRow *rows;
    uint32_t capacity;
    uint32_t count;
} RowWalk;

static void walk_rows(const GuiTree *tree, uint8_t link, uint32_t depth, RowWalk *walk)
{
    for (; link != 0; link = tree->items[link - 1].next) {
        const GuiTreeItem *item = &tree->items[link - 1];

        if (walk->count < walk->capacity) {
            walk->rows[walk->count].item = handle_of(link);
            walk->rows[walk->count].depth = depth;
        }
        walk->count++;
        if ((item->state & GUI_TVIS_EXPANDED) != 0) {
            walk_rows(tree, item->first_child, depth + 1, walk);
        }
    }
}

uint32_t gui_tree_rows(const GuiTree *tree, GuiTreeRow *rows, uint32_t capacity)
{
    RowWalk walk = {.rows = rows, .capacity = capacity, .count = 0};

    walk_rows(tree, tree->first, 0, &walk);

    return walk.count;
}

/* A walk of the visible rows that stops at a row's number or at an item. */
typedef struct RowFind
{
    int32_t row;
    uint8_t item;
    uint32_t count;
    uint8_t found;
} RowFind;

static void find_row(const GuiTree *tree, uint8_t link, RowFind *find)
{
    for (; link != 0 && find->found == 0; link = tree->items[link - 1].next) {
        if ((find->row >= 0 && (int32_t) find->count == find->row) || link == find->item) {
            find->found = link;
            return;
        }
        find->count++;
        if ((tree->items[link - 1].state & GUI_TVIS_EXPANDED) != 0) {
            find_row(tree, tree->items[link - 1].first_child, find);
        }
    }
}

int32_t gui_tree_row_of(const GuiTree *tree, uint32_t handle)
{
    int32_t slot = slot_of(tree, handle);
    RowFind find = {.row = -1, .item = (uint8_t) (slot + 1), .count = 0, .found = 0};

    if (slot < 0) {
        return -1;
    }
    find_row(tree, tree->first, &find);

    return find.found != 0 ? (int32_t) find.count : -1;
}

/* The item on visible row @p row, or 0. */
static uint32_t item_at_row(const GuiTree *tree, int32_t row)
{
    RowFind find = {.row = row, .item = 0, .count = 0, .found = 0};

    if (row < 0) {
        return 0;
    }
    find_row(tree, tree->first, &find);

    return handle_of(find.found);
}

uint32_t gui_tree_next(const GuiTree *tree, uint32_t handle, uint32_t relation)
{
    int32_t slot = slot_of(tree, handle);

    switch (relation) {
    case GUI_TVGN_ROOT:
        return handle_of(tree->first);
    case GUI_TVGN_CARET:
        return handle_of(tree->caret);
    case GUI_TVGN_FIRSTVISIBLE:
        return item_at_row(tree, (int32_t) tree->top);
    case GUI_TVGN_DROPHILITE:
        return 0;
    case GUI_TVGN_CHILD:
        if (handle == 0 || handle == GUI_TVI_ROOT) {
            return handle_of(tree->first);
        }
        return slot >= 0 ? handle_of(tree->items[slot].first_child) : 0;
    default:
        break;
    }
    if (slot < 0) {
        return 0;
    }
    switch (relation) {
    case GUI_TVGN_NEXT:
        return handle_of(tree->items[slot].next);
    case GUI_TVGN_PARENT:
        return handle_of(tree->items[slot].parent);
    case GUI_TVGN_PREVIOUS: {
        uint8_t parent = tree->items[slot].parent;
        uint8_t link = parent != 0 ? tree->items[parent - 1].first_child : tree->first;
        uint8_t previous = 0;

        while (link != 0 && link != (uint8_t) (slot + 1)) {
            previous = link;
            link = tree->items[link - 1].next;
        }
        return handle_of(previous);
    }
    case GUI_TVGN_NEXTVISIBLE: {
        int32_t row = gui_tree_row_of(tree, handle);

        return row >= 0 ? item_at_row(tree, row + 1) : 0;
    }
    case GUI_TVGN_PREVIOUSVISIBLE: {
        int32_t row = gui_tree_row_of(tree, handle);

        return row > 0 ? item_at_row(tree, row - 1) : 0;
    }
    default:
        return 0;
    }
}

/* Whether @p link sits somewhere under @p ancestor. */
static bool is_under(const GuiTree *tree, uint8_t link, uint8_t ancestor)
{
    for (uint8_t up = link != 0 ? tree->items[link - 1].parent : 0; up != 0;
         up = tree->items[up - 1].parent) {
        if (up == ancestor) {
            return true;
        }
    }

    return false;
}

bool gui_tree_select(GuiTree *tree, uint32_t handle)
{
    int32_t slot = handle != 0 ? slot_of(tree, handle) : -1;
    uint8_t link = slot >= 0 ? (uint8_t) (slot + 1) : 0;

    if (handle != 0 && slot < 0) {
        return false;
    }
    if (tree->caret == link) {
        return false;
    }
    if (tree->caret != 0) {
        tree->items[tree->caret - 1].state &= ~GUI_TVIS_SELECTED;
    }
    tree->caret = link;
    if (link != 0) {
        tree->items[link - 1].state |= GUI_TVIS_SELECTED;
    }

    return true;
}

/* The view kept within the rows there are. */
static void clamp_top(GuiTree *tree)
{
    uint32_t count = gui_tree_rows(tree, NULL, 0);

    if (tree->top >= count) {
        tree->top = count != 0 ? count - 1 : 0;
    }
}

bool gui_tree_expand(GuiTree *tree, uint32_t handle, uint32_t action)
{
    int32_t slot = slot_of(tree, handle);

    if (slot < 0) {
        return false;
    }

    GuiTreeItem *item = &tree->items[slot];
    uint8_t link = (uint8_t) (slot + 1);
    bool was = (item->state & GUI_TVIS_EXPANDED) != 0;
    bool now = was;

    switch (action & 0x0003U) {
    case GUI_TVE_COLLAPSE:
        now = false;
        break;
    case GUI_TVE_EXPAND:
        now = true;
        break;
    case GUI_TVE_TOGGLE:
        now = !was;
        break;
    default:
        return false;
    }

    /* Expanded once even with nothing under it; shown expanded only with children (R47: 0x42). */
    if (now) {
        item->state |= GUI_TVIS_EXPANDEDONCE;
        now = item->first_child != 0;
    }
    if (!now && tree->caret != 0 && is_under(tree, tree->caret, link)) {
        (void) gui_tree_select(tree, handle);
    }
    if (now) {
        item->state |= GUI_TVIS_EXPANDED;
    } else {
        item->state &= ~GUI_TVIS_EXPANDED;
    }
    if (!now && (action & GUI_TVE_COLLAPSERESET) != 0) {
        while (item->first_child != 0) {
            uint8_t child = item->first_child;

            item->first_child = tree->items[child - 1].next;
            free_subtree(tree, child);
        }
        item = &tree->items[slot];
        item->state &= ~GUI_TVIS_EXPANDEDONCE;
    }
    clamp_top(tree);

    return now != was;
}

bool gui_tree_ensure_visible(GuiTree *tree, uint32_t handle, uint32_t visible_rows)
{
    int32_t slot = slot_of(tree, handle);
    bool changed = false;

    if (slot < 0) {
        return false;
    }
    for (uint8_t up = tree->items[slot].parent; up != 0; up = tree->items[up - 1].parent) {
        GuiTreeItem *ancestor = &tree->items[up - 1];

        if ((ancestor->state & GUI_TVIS_EXPANDED) == 0) {
            ancestor->state |= GUI_TVIS_EXPANDED | GUI_TVIS_EXPANDEDONCE;
            changed = true;
        }
    }

    int32_t row = gui_tree_row_of(tree, handle);
    uint32_t shown = visible_rows != 0 ? visible_rows : 1U;

    if (row >= 0 && (uint32_t) row < tree->top) {
        tree->top = (uint32_t) row;
        changed = true;
    } else if (row >= 0 && (uint32_t) row >= tree->top + shown) {
        tree->top = (uint32_t) row - shown + 1U;
        changed = true;
    }

    return changed;
}

/* Where an item's level starts: a button's column more when the root has lines and buttons. */
static int32_t level_left(const GuiTreeMetrics *metrics, uint32_t style, int32_t depth)
{
    bool root_column = (style & GUI_TVS_LINESATROOT) != 0 &&
                       (style & (GUI_TVS_HASLINES | GUI_TVS_HASBUTTONS)) != 0;

    return (depth + (root_column ? 1 : 0)) * metrics->indent;
}

bool gui_tree_label_rect(const GuiTree *tree, const GuiTreeMetrics *metrics, uint32_t style,
                         uint32_t handle, int32_t text_width, RECT *rect_out)
{
    int32_t row = gui_tree_row_of(tree, handle);
    int32_t depth = gui_tree_depth(tree, handle);

    if (row < 0 || depth < 0) {
        return false;
    }

    int32_t left = level_left(metrics, style, depth) + metrics->image_width +
                   (metrics->image_width != 0 ? LABEL_GAP : 0);
    int32_t top = (row - (int32_t) tree->top) * metrics->row_height;

    rect_out->left = left;
    rect_out->top = top;
    rect_out->right = left + text_width + LABEL_MARGINS;
    rect_out->bottom = top + metrics->row_height;

    return true;
}

uint32_t gui_tree_hit(const GuiTree *tree, const GuiTreeMetrics *metrics, uint32_t style,
                      const int32_t *widths, uint32_t width_count, int32_t x, int32_t y,
                      RECT client, uint32_t *flags_out)
{
    uint32_t flags = 0;

    if (y < client.top) {
        flags |= GUI_TVHT_ABOVE;
    } else if (y >= client.bottom) {
        flags |= GUI_TVHT_BELOW;
    }
    if (x < client.left) {
        flags |= GUI_TVHT_TOLEFT;
    } else if (x >= client.right) {
        flags |= GUI_TVHT_TORIGHT;
    }
    if (flags != 0) {
        *flags_out = flags;
        return 0;
    }

    int32_t view_row = (y - client.top) / metrics->row_height;
    uint32_t item = item_at_row(tree, view_row + (int32_t) tree->top);

    if (item == 0) {
        *flags_out = GUI_TVHT_NOWHERE;
        return 0;
    }

    int32_t depth = gui_tree_depth(tree, item);
    int32_t level = level_left(metrics, style, depth);
    int32_t picture = level + metrics->image_width;
    int32_t label = picture + (metrics->image_width != 0 ? LABEL_GAP : 0);
    int32_t width = view_row >= 0 && (uint32_t) view_row < width_count ? widths[view_row] : 0;

    x -= client.left;
    if (x >= level - metrics->indent && x < level && gui_tree_has_button(tree, item) &&
        (style & GUI_TVS_HASBUTTONS) != 0 && (depth > 0 || (style & GUI_TVS_LINESATROOT) != 0)) {
        *flags_out = GUI_TVHT_ONITEMBUTTON;
    } else if (x < level) {
        *flags_out = GUI_TVHT_ONITEMINDENT;
    } else if (x < picture) {
        *flags_out = GUI_TVHT_ONITEMICON;
    } else if (x < label + width + LABEL_MARGINS) {
        *flags_out = GUI_TVHT_ONITEMLABEL;
    } else {
        *flags_out = GUI_TVHT_ONITEMRIGHT;
    }

    return item;
}

uint32_t gui_tree_key(const GuiTree *tree, uint32_t vk, uint32_t visible_rows,
                      uint32_t *expand_item_out, uint32_t *expand_action_out)
{
    uint32_t caret = handle_of(tree->caret);
    int32_t row = caret != 0 ? gui_tree_row_of(tree, caret) : -1;
    uint32_t count = gui_tree_rows(tree, NULL, 0);
    int32_t page = visible_rows > 1 ? (int32_t) visible_rows - 1 : 1;
    const GuiTreeItem *item = gui_tree_item(tree, caret);
    bool expanded = item != NULL && (item->state & GUI_TVIS_EXPANDED) != 0;

    *expand_item_out = 0;
    *expand_action_out = 0;
    if (count == 0) {
        return 0;
    }
    if (caret == 0) {
        return item_at_row(tree, 0);
    }
    switch (vk) {
    case VK_UP:
        return row > 0 ? item_at_row(tree, row - 1) : caret;
    case VK_DOWN:
        return (uint32_t) row + 1 < count ? item_at_row(tree, row + 1) : caret;
    case VK_HOME:
        return item_at_row(tree, 0);
    case VK_END:
        return item_at_row(tree, (int32_t) count - 1);
    case VK_PRIOR:
        return item_at_row(tree, row > page ? row - page : 0);
    case VK_NEXT:
        return item_at_row(tree, row + page < (int32_t) count ? row + page : (int32_t) count - 1);
    case VK_LEFT:
        if (expanded) {
            *expand_item_out = caret;
            *expand_action_out = GUI_TVE_COLLAPSE;
            return caret;
        }
        return item->parent != 0 ? handle_of(item->parent) : caret;
    case VK_BACK:
        return item->parent != 0 ? handle_of(item->parent) : caret;
    case VK_RIGHT:
        if (!expanded && gui_tree_has_button(tree, caret)) {
            *expand_item_out = caret;
            *expand_action_out = GUI_TVE_EXPAND;
            return caret;
        }
        return expanded && item->first_child != 0 ? handle_of(item->first_child) : caret;
    case VK_ADD:
    case VK_MULTIPLY:
        *expand_item_out = caret;
        *expand_action_out = GUI_TVE_EXPAND;
        return caret;
    case VK_SUBTRACT:
        *expand_item_out = caret;
        *expand_action_out = GUI_TVE_COLLAPSE;
        return caret;
    default:
        return caret;
    }
}
