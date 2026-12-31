/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_window.h"

#include <stddef.h>

#include "libk.h"

#define HWND_BASE 0x0280U
#define HWND_TAG 2U
#define HWND_INDEX_SHIFT 2U
#define HWND_GENERATION_SHIFT 16U
#define HWND_LOW_MASK 0xFFFFU

_Static_assert(HWND_BASE + 4U * (GUI_WINDOW_CAPACITY + GUI_WINDOW_BAND_GAP) + HWND_TAG <=
                   HWND_LOW_MASK,
               "every slot fits the low half of an HWND");
_Static_assert(HWND_BASE % 4U == 0, "the base keeps the tag in the low two bits");
_Static_assert(OBJECT_POOL_GENERATION_MAX <= 0xFFFFU, "a generation fits the high half");
_Static_assert(GUI_WINDOW_MENU_SLOT < GUI_WINDOW_SECOND_BAND, "the menu window's HWND stays");

/* Where a slot's HWND sits in the low half: its place, stepping over the gap. */
static uint32_t place_of(uint32_t slot)
{
    return slot < GUI_WINDOW_SECOND_BAND ? slot : slot + GUI_WINDOW_BAND_GAP;
}

static uint32_t handle_of(ObjectPoolRef ref)
{
    return (ref.generation << HWND_GENERATION_SHIFT) |
           (HWND_BASE + (place_of(ref.index) << HWND_INDEX_SHIFT) + HWND_TAG);
}

static bool ref_of(uint32_t hwnd, ObjectPoolRef *ref)
{
    uint32_t low = hwnd & HWND_LOW_MASK;

    if (low < HWND_BASE || (low & ((1U << HWND_INDEX_SHIFT) - 1)) != HWND_TAG) {
        return false;
    }

    uint32_t place = (low - HWND_BASE) >> HWND_INDEX_SHIFT;

    if (place >= GUI_WINDOW_SECOND_BAND && place < GUI_WINDOW_SECOND_BAND + GUI_WINDOW_BAND_GAP) {
        return false;
    }

    ref->index = place < GUI_WINDOW_SECOND_BAND ? place : place - GUI_WINDOW_BAND_GAP;
    ref->generation = hwnd >> HWND_GENERATION_SHIFT;

    return ref->index < GUI_WINDOW_CAPACITY;
}

void gui_windows_init(GuiWindows *windows)
{
    object_pool_init(&windows->pool, windows->slots, windows->storage, sizeof(GuiWindow),
                     GUI_WINDOW_CAPACITY);
    windows->order_len = 0;
    windows->children_len = 0;
    windows->default_placed = 0;
    windows->next_made = 1;
    gui_text_store_init(&windows->texts, NULL, 0);
}

void gui_window_texts_give(GuiWindows *windows, char *bytes, uint32_t size)
{
    gui_text_store_init(&windows->texts, bytes, size);
}

const char *gui_window_text(const GuiWindows *windows, const GuiWindow *window)
{
    const char *kept = gui_text_store_at(&windows->texts, window->text_run);

    return kept != NULL ? kept : window->title;
}

void gui_window_text_clear(GuiWindows *windows, GuiWindow *window)
{
    gui_text_store_release(&windows->texts, &window->text_run);
    window->title[0] = '\0';
}

char *gui_window_text_room(GuiWindows *windows, GuiWindow *window, uint32_t length)
{
    if (length < GUI_WINDOW_TITLE_SIZE) {
        gui_text_store_release(&windows->texts, &window->text_run);
        return window->title;
    }
    if (length > GUI_WINDOW_TEXT_MOST ||
        !gui_text_store_reserve(&windows->texts, &window->text_run, length + 1U)) {
        gui_window_text_clear(windows, window);
        return NULL;
    }
    window->title[0] = '\0';

    return gui_text_store_at(&windows->texts, window->text_run);
}

bool gui_window_text_set(GuiWindows *windows, GuiWindow *window, const char *text)
{
    uint32_t length = (uint32_t) strlen(text);
    char *room = gui_window_text_room(windows, window, length);

    if (room == NULL) {
        return false;
    }
    memmove(room, text, length);
    room[length] = '\0';

    return true;
}

char *gui_window_text_resize(GuiWindows *windows, GuiWindow *window, uint32_t length)
{
    const char *now = gui_window_text(windows, window);
    uint32_t keep = (uint32_t) strlen(now);

    if (keep > length) {
        keep = length;
    }
    if (length > GUI_WINDOW_TEXT_MOST) {
        return NULL;
    }
    if (length < GUI_WINDOW_TITLE_SIZE) {
        if (window->text_run.blocks != 0) {
            memmove(window->title, now, keep);
            window->title[keep] = '\0';
            gui_text_store_release(&windows->texts, &window->text_run);
        }
        return window->title;
    }
    if (window->text_run.blocks == 0) {
        GuiTextRun run = {0, 0};

        if (!gui_text_store_reserve(&windows->texts, &run, length + 1U)) {
            return NULL;
        }

        char *moved = gui_text_store_at(&windows->texts, run);

        memcpy(moved, window->title, keep);
        moved[keep] = '\0';
        window->title[0] = '\0';
        window->text_run = run;
        return moved;
    }
    if (!gui_text_store_reserve(&windows->texts, &window->text_run, length + 1U)) {
        return NULL;
    }

    char *kept = gui_text_store_at(&windows->texts, window->text_run);

    kept[keep] = '\0';

    return kept;
}

const char *gui_window_run_text(const GuiWindows *windows, GuiTextRun run)
{
    const char *kept = gui_text_store_at(&windows->texts, run);

    return kept != NULL ? kept : "";
}

char *gui_window_run_room(GuiWindows *windows, GuiTextRun *run, uint32_t length)
{
    if (!gui_text_store_reserve(&windows->texts, run, length + 1U)) {
        gui_text_store_release(&windows->texts, run);
        return NULL;
    }

    return gui_text_store_at(&windows->texts, *run);
}

bool gui_window_run_set(GuiWindows *windows, GuiTextRun *run, const char *text, uint32_t length)
{
    char *room = gui_window_run_room(windows, run, length);

    if (room == NULL) {
        return false;
    }
    memmove(room, text, length);
    room[length] = '\0';

    return true;
}

void gui_window_run_release(GuiWindows *windows, GuiTextRun *run)
{
    gui_text_store_release(&windows->texts, run);
}

uint32_t gui_window_text_blocks(const GuiWindows *windows)
{
    return gui_text_store_used(&windows->texts);
}

static uint32_t slot_of(const GuiWindows *windows, const GuiWindow *window)
{
    return (uint32_t) (window - windows->storage);
}

static uint32_t drop(uint8_t *list, uint32_t length, uint32_t slot)
{
    uint32_t kept = 0;

    for (uint32_t depth = 0; depth < length; depth++) {
        if (list[depth] != slot) {
            list[kept++] = list[depth];
        }
    }

    return kept;
}

static void unlink(GuiWindows *windows, uint32_t slot)
{
    windows->order_len = drop(windows->order, windows->order_len, slot);
    windows->children_len = drop(windows->children, windows->children_len, slot);
}

bool gui_window_topmost(const GuiWindow *window)
{
    return window->parent == 0 && (window->ex_style & WS_EX_TOPMOST) != 0;
}

/*
 * The top of a window's band: topmost windows stay above every other
 * top-level window, and a window that is not topmost goes on top of those
 * that are not.
 */
static void link_on_top(GuiWindows *windows, uint32_t slot)
{
    uint32_t at = 0;

    if (!gui_window_topmost(&windows->storage[slot])) {
        for (uint32_t depth = 0; depth < windows->order_len; depth++) {
            if (gui_window_topmost(&windows->storage[windows->order[depth]])) {
                at = depth + 1;
            }
        }
    }

    memmove(&windows->order[at + 1], &windows->order[at], windows->order_len - at);
    windows->order[at] = (uint8_t) slot;
    windows->order_len++;
}

static void link_child_on_top(GuiWindows *windows, uint32_t slot)
{
    memmove(&windows->children[1], &windows->children[0], windows->children_len);
    windows->children[0] = (uint8_t) slot;
    windows->children_len++;
}

/*
 * A window's own bars range over 0..100 until a program says otherwise; the
 * bar of a scroll bar control has an empty range (Q32SBAR, initial: 0..0).
 */
static void init_bars(GuiWindow *window)
{
    gui_scrollbar_init(&window->scroll[GUI_SB_HORZ]);
    gui_scrollbar_init(&window->scroll[GUI_SB_VERT]);
    gui_scrollbar_init(&window->scroll[GUI_SB_CTL]);
    window->scroll[GUI_SB_CTL].max = 0;
}

GuiWindow *gui_window_create(GuiWindows *windows, uint32_t owner_pid, uint32_t owner_tid)
{
    ObjectPoolRef ref;
    GuiWindow *window = object_pool_alloc(&windows->pool, GUI_OBJECT_WINDOW, owner_pid, &ref);

    if (window == NULL) {
        return NULL;
    }

    window->hwnd = handle_of(ref);
    window->owner_pid = owner_pid;
    window->owner_tid = owner_tid;
    window->made = windows->next_made++;
    init_bars(window);
    link_on_top(windows, ref.index);

    return window;
}

/* A window of the system's own, at a slot set aside for it. */
static GuiWindow *create_reserved(GuiWindows *windows, uint32_t slot)
{
    ObjectPoolRef ref = {slot, 0};
    GuiWindow *window =
        object_pool_alloc_at(&windows->pool, ref, GUI_OBJECT_WINDOW, GUI_WINDOW_SYSTEM_OWNER);

    if (window == NULL) {
        return NULL;
    }

    window->hwnd = handle_of(ref);
    window->made = windows->next_made++;
    init_bars(window);

    return window;
}

GuiWindow *gui_window_create_system(GuiWindows *windows)
{
    GuiWindow *window =
        windows->system_window == 0 ? create_reserved(windows, GUI_WINDOW_MENU_SLOT) : NULL;

    if (window != NULL) {
        windows->system_window = window->hwnd;
    }

    return window;
}

GuiWindow *gui_window_create_switch(GuiWindows *windows)
{
    GuiWindow *window =
        windows->switch_window == 0 ? create_reserved(windows, GUI_WINDOW_SWITCH_SLOT) : NULL;

    if (window != NULL) {
        windows->switch_window = window->hwnd;
    }

    return window;
}

bool gui_window_stacked(const GuiWindows *windows, const GuiWindow *window)
{
    return gui_window_depth(windows, window) < windows->order_len;
}

void gui_window_stack(GuiWindows *windows, GuiWindow *window, bool stacked)
{
    uint32_t slot = slot_of(windows, window);

    if (stacked && !gui_window_stacked(windows, window)) {
        link_on_top(windows, slot);
    } else if (!stacked) {
        unlink(windows, slot);
        /* SetParent may have put it in a family since, which it leaves too. */
        window->parent = 0;
    }
}

GuiWindow *gui_window_create_child(GuiWindows *windows, uint32_t owner_pid, uint32_t owner_tid,
                                   const GuiWindow *parent)
{
    ObjectPoolRef ref;
    uint32_t parent_hwnd = parent->hwnd;
    GuiWindow *window = object_pool_alloc(&windows->pool, GUI_OBJECT_WINDOW, owner_pid, &ref);

    if (window == NULL) {
        return NULL;
    }

    window->hwnd = handle_of(ref);
    window->owner_pid = owner_pid;
    window->owner_tid = owner_tid;
    init_bars(window);
    window->parent = parent_hwnd;
    windows->children[windows->children_len++] = (uint8_t) ref.index;

    return window;
}

bool gui_window_set_parent(GuiWindows *windows, GuiWindow *window, const GuiWindow *parent)
{
    for (const GuiWindow *above = parent; above != NULL;
         above = gui_window_parent(windows, above)) {
        if (above == window) {
            return false;
        }
    }

    uint32_t slot = slot_of(windows, window);

    unlink(windows, slot);
    if (parent != NULL) {
        window->parent = parent->hwnd;
        link_child_on_top(windows, slot);
    } else {
        window->parent = 0;
        link_on_top(windows, slot);
    }

    return true;
}

bool gui_window_scroll_rect(const GuiWindow *window, uint32_t bar, RECT *rect_out)
{
    RECT client = window->client;

    if ((window->style & WS_MINIMIZE) != 0) {
        return false;
    }

    if (bar == GUI_SB_VERT && (window->style & WS_VSCROLL) != 0) {
        *rect_out =
            (RECT) {client.right, client.top, client.right + GUI_SCROLL_SIZE, client.bottom};
        return true;
    }
    if (bar == GUI_SB_HORZ && (window->style & WS_HSCROLL) != 0) {
        *rect_out =
            (RECT) {client.left, client.bottom, client.right, client.bottom + GUI_SCROLL_SIZE};
        return true;
    }

    return false;
}

bool gui_window_size_box(const GuiWindow *window, RECT *rect_out)
{
    if ((window->style & (WS_VSCROLL | WS_HSCROLL)) != (WS_VSCROLL | WS_HSCROLL) ||
        (window->style & WS_MINIMIZE) != 0) {
        return false;
    }

    *rect_out =
        (RECT) {window->client.right, window->client.bottom, window->client.right + GUI_SCROLL_SIZE,
                window->client.bottom + GUI_SCROLL_SIZE};

    return true;
}

const GuiWindow *gui_window_box_sizes(GuiWindows *windows, const GuiWindow *window)
{
    RECT box;

    if (!gui_window_size_box(window, &box)) {
        return NULL;
    }

    return gui_window_corner_sizes(windows, window);
}

/* A box this many pixels off the frame's corner, either way, is still at it on Windows 95. */
#define CORNER_SLACK 2

static const GuiWindow *innermost_sizable_window(GuiWindows *windows, const GuiWindow *window)
{
    const GuiWindow *current = window;

    while (current != NULL && (current->style & WS_THICKFRAME) == 0U) {
        /* The user sees a titled window as one of its own, so its corner must not size another. */
        if ((current->style & WS_CAPTION) == WS_CAPTION) {
            return NULL;
        }
        current = gui_window_parent(windows, current);
    }

    return current;
}

static bool reaches_inner_corner(const RECT *area, const RECT *inside)
{
    return area->right >= inside->right - CORNER_SLACK &&
           area->bottom >= inside->bottom - CORNER_SLACK;
}

const GuiWindow *gui_window_corner_sizes(GuiWindows *windows, const GuiWindow *window)
{
    const GuiWindow *candidate = innermost_sizable_window(windows, window);

    if (candidate == NULL || (candidate->style & WS_MAXIMIZE) != 0U) {
        return NULL;
    }
    if (!reaches_inner_corner(&window->window, &candidate->client)) {
        return NULL;
    }

    return candidate;
}

GuiWindow *gui_window_parent(GuiWindows *windows, const GuiWindow *window)
{
    return window->parent != 0 ? gui_window_find(windows, window->parent) : NULL;
}

GuiWindow *gui_window_root(GuiWindows *windows, const GuiWindow *window)
{
    GuiWindow *root = (GuiWindow *) window;

    for (GuiWindow *parent = gui_window_parent(windows, root); parent != NULL;
         parent = gui_window_parent(windows, root)) {
        root = parent;
    }

    return root;
}

GuiWindow *gui_window_child_at(GuiWindows *windows, const GuiWindow *parent, uint32_t depth)
{
    for (uint32_t index = 0; index < windows->children_len; index++) {
        GuiWindow *child = &windows->storage[windows->children[index]];

        if (child->parent == parent->hwnd && depth-- == 0) {
            return child;
        }
    }

    return NULL;
}

/* A child whose parent is gone is never seen: nothing would clip or paint it. */
bool gui_window_shown(GuiWindows *windows, const GuiWindow *window)
{
    while (window != NULL && window->visible) {
        if (window->parent == 0) {
            return true;
        }
        window = gui_window_parent(windows, window);
    }

    return false;
}

bool gui_window_drawn(GuiWindows *windows, const GuiWindow *window)
{
    if (!gui_window_shown(windows, window)) {
        return false;
    }
    for (const GuiWindow *up = gui_window_parent(windows, window); up != NULL;
         up = gui_window_parent(windows, up)) {
        if ((up->style & WS_MINIMIZE) != 0) {
            return false;
        }
    }

    return true;
}

/* The next sibling below @p window in its family, or NULL. */
static GuiWindow *sibling_below(GuiWindows *windows, const GuiWindow *window)
{
    bool found = false;

    if (window->parent == 0) {
        uint32_t depth = gui_window_depth(windows, window);

        return gui_window_at_depth(windows, depth + 1);
    }

    for (uint32_t index = 0; index < windows->children_len; index++) {
        GuiWindow *child = &windows->storage[windows->children[index]];

        if (child->parent != window->parent) {
            continue;
        }
        if (found) {
            return child;
        }
        found = child == window;
    }

    return NULL;
}

GuiWindow *gui_window_next_in_paint_order(GuiWindows *windows, const GuiWindow *window)
{
    if (window == NULL) {
        return gui_window_at_depth(windows, 0);
    }

    GuiWindow *first_child = gui_window_child_at(windows, window, 0);

    if (first_child != NULL) {
        return first_child;
    }

    for (const GuiWindow *node = window; node != NULL; node = gui_window_parent(windows, node)) {
        GuiWindow *below = sibling_below(windows, node);

        if (below != NULL) {
            return below;
        }
        if (node->parent == 0) {
            return NULL;
        }
    }

    return NULL;
}

GuiWindow *gui_window_find(GuiWindows *windows, uint32_t hwnd)
{
    ObjectPoolRef ref;

    if (!ref_of(hwnd, &ref)) {
        return NULL;
    }

    return object_pool_find(&windows->pool, ref, GUI_OBJECT_WINDOW, OBJECT_POOL_ANY);
}

/* Every run a window holds: its text's, and an edit's undo and kept text. */
static void release_runs(GuiWindows *windows, GuiWindow *window)
{
    gui_text_store_release(&windows->texts, &window->text_run);
    gui_text_store_release(&windows->texts, &window->edit_undo_run);
    gui_text_store_release(&windows->texts, &window->edit_kept_run);
    gui_text_store_release(&windows->texts, &window->mdi.title);
}

bool gui_window_free(GuiWindows *windows, uint32_t hwnd)
{
    ObjectPoolRef ref;

    if (gui_window_find(windows, hwnd) == NULL || !ref_of(hwnd, &ref)) {
        return false;
    }

    unlink(windows, ref.index);
    release_runs(windows, &windows->storage[ref.index]);

    return object_pool_free(&windows->pool, ref);
}

static void unlink_released(void *object, void *context)
{
    GuiWindows *windows = context;
    GuiWindow *window = object;

    unlink(windows, slot_of(windows, object));
    release_runs(windows, window);
}

uint32_t gui_window_release_owner(GuiWindows *windows, uint32_t owner_pid)
{
    return object_pool_release_owner(&windows->pool, owner_pid, unlink_released, windows);
}

GuiWindow *gui_window_next(GuiWindows *windows, uint32_t *cursor)
{
    while (*cursor < GUI_WINDOW_CAPACITY) {
        uint32_t index = (*cursor)++;

        if (windows->slots[index].used) {
            return &windows->storage[index];
        }
    }

    return NULL;
}

uint32_t gui_window_live(const GuiWindows *windows)
{
    return object_pool_live(&windows->pool) - (windows->system_window != 0 ? 1U : 0U) -
           (windows->switch_window != 0 ? 1U : 0U);
}

void gui_window_list_start(const GuiWindows *windows, GuiWindowList *list)
{
    list->made_before = windows->next_made;
    list->count = 0;
}

void gui_window_list_add(const GuiWindows *windows, GuiWindowList *list, const GuiWindow *window)
{
    if (list->count < GUI_WINDOW_CAPACITY) {
        list->slots[list->count++] = (uint8_t) slot_of(windows, window);
    }
}

GuiWindow *gui_window_list_at(GuiWindows *windows, const GuiWindowList *list, uint32_t index)
{
    if (index >= list->count) {
        return NULL;
    }

    uint32_t slot = list->slots[index];
    GuiWindow *window = &windows->storage[slot];

    if (!windows->slots[slot].used || window->made >= list->made_before) {
        return NULL;
    }

    return window;
}

uint32_t gui_window_list_hwnd(GuiWindows *windows, const GuiWindowList *list, uint32_t index)
{
    const GuiWindow *window = gui_window_list_at(windows, list, index);

    return window != NULL ? window->hwnd : 0;
}

uint32_t gui_window_default_place(GuiWindows *windows)
{
    if (gui_window_live(windows) <= 1) {
        windows->default_placed = 0;
    }

    return windows->default_placed++;
}

/*
 * The last window of @p window's chain of owners that is in the stacking order,
 * itself when none is. One that is not is passed over, for nothing can go up in
 * an order it is not in: a SetParent has made it a child since, or it is the
 * menu's window and the menu has closed (PROVISIONAL: neither was measured).
 */
static const GuiWindow *root_owner(GuiWindows *windows, const GuiWindow *window)
{
    const GuiWindow *root = window;

    for (uint32_t step = 0; step < GUI_WINDOW_CAPACITY && window->owner_hwnd != 0; step++) {
        window = gui_window_find(windows, window->owner_hwnd);
        if (window == NULL) {
            break;
        }
        if (gui_window_stacked(windows, window)) {
            root = window;
        }
    }

    return root;
}

#define NO_SLOT 0xFFFFU

/* The slot of the nearest owner of @p window that is in the stacking order, or NO_SLOT. */
static uint32_t stacked_owner(GuiWindows *windows, const GuiWindow *window)
{
    for (uint32_t step = 0; step < GUI_WINDOW_CAPACITY && window->owner_hwnd != 0; step++) {
        window = gui_window_find(windows, window->owner_hwnd);
        if (window == NULL) {
            break;
        }
        if (gui_window_stacked(windows, window)) {
            return slot_of(windows, window);
        }
    }

    return NO_SLOT;
}

/* One slot of a list taken to right behind another, or to its start for NO_SLOT; its new length. */
static uint32_t move_behind(uint8_t *list, uint32_t length, uint32_t slot, uint32_t after)
{
    uint32_t at = 0;

    length = drop(list, length, slot);
    if (after != NO_SLOT) {
        while (at < length && list[at] != after) {
            at++;
        }
        at = at < length ? at + 1U : at;
    }
    memmove(&list[at + 1U], &list[at], length - at);
    list[at] = (uint8_t) slot;

    return length + 1U;
}

static bool owns_any(const GuiWindows *windows, uint32_t slot)
{
    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        if (windows->family_owner[windows->order[depth]] == slot) {
            return true;
        }
    }

    return false;
}

/*
 * The family in @p order from the top down: over each window those it owns, as
 * they lie there. It comes to an end, for no window is among its own owners
 * (gui_window_set_owner); the list is not relied on that for its room.
 */
static void list_family(const GuiWindows *windows, const uint8_t *order, uint32_t length,
                        uint32_t root, GuiWindowList *family)
{
    uint8_t *slots = family->slots;

    slots[0] = (uint8_t) root;
    family->count = 1;
    for (uint32_t at = 1; at-- > 0;) {
        uint32_t owner = slots[at];
        uint32_t owned = 0;

        for (uint32_t depth = length; depth-- > 0;) {
            if (windows->family_owner[order[depth]] == owner &&
                family->count < GUI_WINDOW_CAPACITY) {
                memmove(&slots[at + 1U], &slots[at], family->count - at);
                slots[at] = order[depth];
                family->count++;
                owned++;
            }
        }
        /* The lowest of them is next: those over it are looked at after what goes between. */
        at += owned;
    }
}

/* Notes who owns what, of the windows in the order and of @p window. */
static void note_owners(GuiWindows *windows, const GuiWindow *window)
{
    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        uint32_t slot = windows->order[depth];

        windows->family_owner[slot] = (uint16_t) stacked_owner(windows, &windows->storage[slot]);
    }
    windows->family_owner[slot_of(windows, window)] = (uint16_t) stacked_owner(windows, window);
}

/* The family as it lies once the window has gone behind @p after and its owners have followed. */
static void gather_family(GuiWindows *windows, const GuiWindow *window, const GuiWindow *after,
                          GuiWindowList *family)
{
    uint8_t *order = windows->family_order;
    uint32_t slot = slot_of(windows, window);
    uint32_t length = windows->order_len;

    note_owners(windows, window);
    memcpy(order, windows->order, length);
    length = move_behind(order, length, slot, after != NULL ? slot_of(windows, after) : NO_SLOT);
    for (uint32_t step = 0; step < GUI_WINDOW_CAPACITY; step++) {
        uint32_t owner = windows->family_owner[slot];

        if (owner == NO_SLOT) {
            break;
        }
        length = move_behind(order, length, owner, slot);
        slot = owner;
    }
    list_family(windows, order, length, slot, family);
}

const GuiWindow *gui_window_band_above(const GuiWindows *windows, const GuiWindow *window)
{
    const GuiWindow *lowest = NULL;

    if (window->parent != 0 || gui_window_topmost(window)) {
        return NULL;
    }
    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *other = &windows->storage[windows->order[depth]];

        if (gui_window_topmost(other)) {
            lowest = other;
        }
    }

    return lowest;
}

/* The lowest window that is not of @p window's family, or NULL. */
static const GuiWindow *lowest_other(GuiWindows *windows, const GuiWindow *window)
{
    for (uint32_t depth = windows->order_len; depth-- > 0;) {
        const GuiWindow *other = &windows->storage[windows->order[depth]];

        if (!gui_window_grouped(windows, window, other)) {
            return other;
        }
    }

    return NULL;
}

/* The window over the highest of @p window's family, or NULL. */
static const GuiWindow *over_family(GuiWindows *windows, const GuiWindow *window)
{
    const GuiWindow *over = NULL;

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *other = &windows->storage[windows->order[depth]];

        if (gui_window_grouped(windows, window, other)) {
            break;
        }
        over = other;
    }

    return over;
}

/*
 * Whether a window put behind another of its family leaves the rest where it
 * is: it owns nothing, and goes right behind its owner or stays over it.
 */
static bool goes_alone(GuiWindows *windows, const GuiWindow *window, const GuiWindow *after)
{
    uint32_t slot = stacked_owner(windows, window);
    const GuiWindow *owner = slot != NO_SLOT ? &windows->storage[slot] : NULL;

    note_owners(windows, window);

    return owner != NULL && !owns_any(windows, slot_of(windows, window)) &&
           (after == owner || gui_window_depth(windows, after) < gui_window_depth(windows, owner));
}

/* The lowest window but this one. */
static const GuiWindow *lowest_but(const GuiWindows *windows, const GuiWindow *window)
{
    for (uint32_t depth = windows->order_len; depth-- > 0;) {
        const GuiWindow *other = &windows->storage[windows->order[depth]];

        if (other != window) {
            return other;
        }
    }

    return NULL;
}

/* What a window goes behind at a place, once its mark of the topmost band is the place's. */
static const GuiWindow *behind_at(GuiWindows *windows, const GuiWindow *window, gui_place_t place,
                                  const GuiWindow *after, bool was_topmost)
{
    if (place == GuiPlaceBehind) {
        return after;
    }
    if (place == GuiPlaceBottom) {
        return lowest_but(windows, window);
    }
    if (place == GuiPlaceNotTopmost && !was_topmost) {
        /* It stays where it is. */
        uint32_t depth = gui_window_depth(windows, window);

        return depth != 0 ? gui_window_at_depth(windows, depth - 1U) : NULL;
    }

    return gui_window_band_above(windows, window);
}

uint32_t gui_window_place(GuiWindows *windows, GuiWindow *window, gui_place_t place,
                          const GuiWindow *after, GuiWindowList *family)
{
    bool was_topmost = gui_window_topmost(window);
    const GuiWindow *behind;

    if (place == GuiPlaceTopmost || (place == GuiPlaceBehind && gui_window_topmost(after))) {
        gui_window_set_topmost(windows, window, true);
    } else if (place != GuiPlaceTop && was_topmost) {
        gui_window_set_topmost(windows, window, false);
    }

    after = behind_at(windows, window, place, after, was_topmost);
    gui_window_list_start(windows, family);
    behind = after;
    if (place == GuiPlaceBottom) {
        behind = lowest_other(windows, window);
    } else if (after != NULL && gui_window_grouped(windows, window, after)) {
        if (goes_alone(windows, window, after)) {
            gui_window_list_add(windows, family, window);
            return after->hwnd;
        }
        behind = over_family(windows, window);
    }
    gather_family(windows, window, after, family);

    return behind != NULL ? behind->hwnd : 0;
}

uint32_t gui_window_place_alone(GuiWindows *windows, GuiWindow *window, gui_place_t place,
                                const GuiWindow *after)
{
    bool was_topmost = gui_window_topmost(window);

    if (place == GuiPlaceTopmost || (place == GuiPlaceBehind && gui_window_topmost(after))) {
        window->ex_style |= WS_EX_TOPMOST;
    } else if (place != GuiPlaceTop) {
        window->ex_style &= ~WS_EX_TOPMOST;
    }
    after = behind_at(windows, window, place, after, was_topmost);

    return after != NULL ? after->hwnd : 0;
}

/* The sibling over a child, 0 when it is the first of them. */
static uint32_t sibling_above(const GuiWindows *windows, const GuiWindow *window)
{
    uint32_t above = 0;

    for (uint32_t depth = 0; depth < windows->children_len; depth++) {
        const GuiWindow *other = &windows->storage[windows->children[depth]];

        if (other == window) {
            break;
        }
        if (other->parent == window->parent) {
            above = other->hwnd;
        }
    }

    return above;
}

bool gui_window_put_behind(GuiWindows *windows, const GuiWindow *window, uint32_t after)
{
    const GuiWindow *other = after != 0 ? gui_window_find(windows, after) : NULL;
    uint32_t slot = slot_of(windows, window);

    if (window->parent != 0) {
        uint32_t above = sibling_above(windows, window);

        windows->children_len = move_behind(windows->children, windows->children_len, slot,
                                            other != NULL ? slot_of(windows, other) : NO_SLOT);
        return above != after;
    }

    uint32_t before = gui_window_depth(windows, window);
    uint32_t edge = 0;

    windows->order_len = drop(windows->order, windows->order_len, slot);
    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        if (gui_window_topmost(&windows->storage[windows->order[depth]])) {
            edge = depth + 1U;
        }
    }

    bool behind = other != NULL && gui_window_stacked(windows, other);
    uint32_t at = behind ? gui_window_depth(windows, other) + 1U : 0;

    /* A topmost one lies no lower than the last of the others, and any other no higher. */
    if (gui_window_topmost(window) ? at > edge : at < edge) {
        at = edge;
    }
    memmove(&windows->order[at + 1U], &windows->order[at], windows->order_len - at);
    windows->order[at] = (uint8_t) slot;
    windows->order_len++;

    return at != before;
}

void gui_window_raise(GuiWindows *windows, const GuiWindow *window)
{
    GuiWindowList family;

    if (window->parent != 0) {
        uint32_t slot = slot_of(windows, window);

        unlink(windows, slot);
        link_child_on_top(windows, slot);
        return;
    }

    gui_window_list_start(windows, &family);
    gather_family(windows, window, gui_window_band_above(windows, window), &family);
    for (uint32_t index = family.count; index-- > 0;) {
        unlink(windows, family.slots[index]);
        link_on_top(windows, family.slots[index]);
    }
}

/*
 * A topmost window put at the bottom stops being topmost: Explorer's taskbar
 * under Paint's View Bitmap had lost WS_EX_TOPMOST (SHOTSPA8, PA39).
 */
void gui_window_lower(GuiWindows *windows, GuiWindow *window)
{
    uint32_t slot = slot_of(windows, window);

    unlink(windows, slot);
    if (window->parent != 0) {
        windows->children[windows->children_len++] = (uint8_t) slot;
    } else {
        window->ex_style &= ~WS_EX_TOPMOST;
        windows->order[windows->order_len++] = (uint8_t) slot;
    }
}

/* The mark on a window and on every window it owns, to GUI_WINDOW_OWNED_LEVELS deep. */
static void mark_topmost(GuiWindows *windows, GuiWindow *window, bool topmost, uint32_t levels)
{
    if (topmost) {
        window->ex_style |= WS_EX_TOPMOST;
    } else {
        window->ex_style &= ~WS_EX_TOPMOST;
    }
    if (levels == 0) {
        return;
    }

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        GuiWindow *owned = &windows->storage[windows->order[depth]];

        if (owned != window && owned->owner_hwnd == window->hwnd) {
            mark_topmost(windows, owned, topmost, levels - 1);
        }
    }
}

/*
 * A window made topmost takes those it owns with it, and one that is no longer
 * its whole family (Q121ORD). Where it goes is its placement's to say.
 */
void gui_window_set_topmost(GuiWindows *windows, GuiWindow *window, bool topmost)
{
    if (window->parent != 0) {
        return;
    }
    if (!topmost && window->owner_hwnd != 0) {
        window = &windows->storage[slot_of(windows, root_owner(windows, window))];
    }
    mark_topmost(windows, window, topmost, GUI_WINDOW_OWNED_LEVELS);
}

static bool icon_place_taken(GuiWindows *windows, const GuiWindow *window, POINT place)
{
    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *other = &windows->storage[windows->order[depth]];

        if (other != window && (other->style & WS_MINIMIZE) != 0 &&
            other->minimized_at.x == place.x && other->minimized_at.y == place.y) {
            return true;
        }
    }

    return false;
}

/*
 * The places are SM_CXMINSPACING by SM_CYMINSPACING, 160 by 24 with no gap
 * (Q41MDIB, minmet), filled from the bottom left as ARW_BOTTOMLEFT says:
 * the first went to 0,456 on the bare screen, the second beside it
 * (Q41MDIB, mintop; Q63WIN, runs 5 and 6), PROVISIONAL past those. When
 * every place is taken the first is shared.
 */
POINT gui_window_icon_place(GuiWindows *windows, RECT work_area, const GuiWindow *window)
{
    int32_t columns = (work_area.right - work_area.left) / GUI_MINIMIZED_WIDTH;
    int32_t rows = (work_area.bottom - work_area.top) / GUI_MINIMIZED_HEIGHT;
    POINT first = {work_area.left, work_area.bottom - GUI_MINIMIZED_HEIGHT};

    for (int32_t row = 0; row < rows; row++) {
        for (int32_t column = 0; column < columns; column++) {
            POINT place = {work_area.left + column * GUI_MINIMIZED_WIDTH,
                           work_area.bottom - (row + 1) * GUI_MINIMIZED_HEIGHT};

            if (!icon_place_taken(windows, window, place)) {
                return place;
            }
        }
    }

    return first;
}

static bool child_icon_place_taken(GuiWindows *windows, const GuiWindow *parent,
                                   const GuiWindow *window, POINT place)
{
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *sibling = gui_window_child_at(windows, parent, depth);

        if (sibling == NULL) {
            return false;
        }
        if (sibling != window && (sibling->style & WS_MINIMIZE) != 0 &&
            sibling->minimized_at.x == place.x && sibling->minimized_at.y == place.y) {
            return true;
        }
    }
}

POINT gui_window_child_icon_place(GuiWindows *windows, const GuiWindow *parent, int32_t width,
                                  int32_t height, const GuiWindow *window)
{
    int32_t columns = width / GUI_MINIMIZED_WIDTH;
    int32_t rows = height / GUI_MINIMIZED_HEIGHT;
    POINT first = {0, height - GUI_MINIMIZED_HEIGHT};

    for (int32_t row = 0; row < rows; row++) {
        for (int32_t column = 0; column < columns; column++) {
            POINT place = {column * GUI_MINIMIZED_WIDTH, height - (row + 1) * GUI_MINIMIZED_HEIGHT};

            if (!child_icon_place_taken(windows, parent, window, place)) {
                return place;
            }
        }
    }

    return first;
}

void gui_window_settle(GuiWindows *windows, const GuiWindow *window)
{
    uint32_t slot = slot_of(windows, window);

    if (window->parent == 0) {
        unlink(windows, slot);
        link_on_top(windows, slot);
    }
}

bool gui_window_raise_changes(GuiWindows *windows, const GuiWindow *window)
{
    uint8_t *order = windows->changes_order;
    uint8_t *children = windows->changes_children;
    uint32_t order_len = windows->order_len;
    uint32_t children_len = windows->children_len;

    memcpy(order, windows->order, order_len);
    memcpy(children, windows->children, children_len);
    gui_window_raise(windows, window);

    bool changed = memcmp(order, windows->order, order_len) != 0 ||
                   memcmp(children, windows->children, children_len) != 0;

    /* A window that was out of the order, as a closed menu's is, has come into it. */
    windows->order_len = order_len;
    memcpy(windows->order, order, order_len);
    memcpy(windows->children, children, children_len);

    return changed;
}

bool gui_window_owns(GuiWindows *windows, uint32_t owner, const GuiWindow *window)
{
    for (uint32_t step = 0; step < GUI_WINDOW_CAPACITY && window != NULL && owner != 0; step++) {
        if (window->owner_hwnd == owner) {
            return true;
        }
        window = window->owner_hwnd != 0 ? gui_window_find(windows, window->owner_hwnd) : NULL;
    }

    return false;
}

bool gui_window_set_owner(GuiWindows *windows, GuiWindow *window, uint32_t owner)
{
    if (owner == window->hwnd ||
        gui_window_owns(windows, window->hwnd, gui_window_find(windows, owner))) {
        return false;
    }
    window->owner_hwnd = owner;

    return true;
}

bool gui_window_grouped(GuiWindows *windows, const GuiWindow *window, const GuiWindow *other)
{
    return root_owner(windows, window) == root_owner(windows, other);
}

GuiWindow *gui_window_at_depth(GuiWindows *windows, uint32_t depth)
{
    return depth < windows->order_len ? &windows->storage[windows->order[depth]] : NULL;
}

/* Among top-level windows; a child's depth is past the bottom. */
uint32_t gui_window_depth(const GuiWindows *windows, const GuiWindow *window)
{
    uint32_t slot = slot_of(windows, window);
    uint32_t depth = 0;

    while (depth < windows->order_len && windows->order[depth] != slot) {
        depth++;
    }

    return depth;
}

static bool holds(RECT rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

bool gui_window_holds(const GuiWindow *window, int32_t x, int32_t y)
{
    return holds(window->window, x, y) &&
           (window->shape == NULL ||
            gui_rgn_contains(window->shape, x - window->window.left, y - window->window.top));
}

/* Keep of a region only what a window's shape holds, if it has one. */
static void keep_shape(GuiRegion *region, const GuiWindow *window)
{
    if (window->shape != NULL) {
        gui_region_intersect_shape(region, window->shape->rects, window->shape->count,
                                   window->window.left, window->window.top);
    }
}

/* Take out what a window covers inside @p limit: its rectangle, or its shape's. */
static void take_out(GuiRegion *region, const GuiWindow *window, RECT limit)
{
    const GuiRgn *shape = window->shape;
    RECT covered = gui_rect_intersect(window->window, limit);

    if (shape == NULL) {
        gui_region_subtract(region, covered);
        return;
    }

    RECT box = gui_rect_offset(shape->box, window->window.left, window->window.top);

    gui_region_subtract_shape(region, shape->rects, shape->count, window->window.left,
                              window->window.top, gui_rect_intersect(box, covered));
}

void gui_window_own_region(const GuiWindow *window, RECT limit, GuiRegion *region_out)
{
    gui_region_init(region_out, gui_rect_intersect(window->window, limit));
    keep_shape(region_out, window);
}

/* Take out every shown sibling stacked above @p window. */
static void subtract_siblings_above(GuiWindows *windows, const GuiWindow *window, GuiRegion *region)
{
    for (uint32_t index = 0; index < windows->children_len; index++) {
        const GuiWindow *above = &windows->storage[windows->children[index]];

        if (above == window) {
            return;
        }
        if (above->parent == window->parent && gui_window_shown(windows, above)) {
            take_out(region, above, above->window);
        }
    }
}

void gui_window_visible_region(GuiWindows *windows, const GuiWindow *window, RECT limit,
                               GuiRegion *region_out)
{
    gui_window_visible_region_flags(windows, window, limit, GUI_VISIBLE_STYLES, region_out);
}

void gui_window_visible_region_flags(GuiWindows *windows, const GuiWindow *window, RECT limit,
                                     uint32_t flags, GuiRegion *region_out)
{
    RECT nothing = {0, 0, 0, 0};
    bool explicit = (flags & GUI_VISIBLE_EXPLICIT) != 0;

    if (!gui_window_shown(windows, window)) {
        gui_region_init(region_out, nothing);
        return;
    }

    RECT rect = gui_rect_intersect(window->window, limit);
    const GuiWindow *node = window;

    for (const GuiWindow *parent = gui_window_parent(windows, node); parent != NULL;
         parent = gui_window_parent(windows, parent)) {
        rect = gui_rect_intersect(rect, parent->client);
    }

    gui_window_own_region(window, rect, region_out);
    for (const GuiWindow *parent = gui_window_parent(windows, node); parent != NULL;
         parent = gui_window_parent(windows, parent)) {
        keep_shape(region_out, parent);
    }

    while (node->parent != 0) {
        bool siblings = node == window && explicit ? (flags & GUI_VISIBLE_SIBLINGS) != 0
                                                   : (node->style & WS_CLIPSIBLINGS) != 0;

        if (siblings) {
            subtract_siblings_above(windows, node, region_out);
        }
        node = gui_window_parent(windows, node);
    }

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *above = &windows->storage[windows->order[depth]];

        if (above == node) {
            break;
        }
        if (above->visible) {
            take_out(region_out, above, above->window);
        }
    }

    if (explicit ? (flags & GUI_VISIBLE_CHILDREN) != 0 : (window->style & WS_CLIPCHILDREN) != 0) {
        for (uint32_t depth = 0;; depth++) {
            const GuiWindow *child = gui_window_child_at(windows, window, depth);

            if (child == NULL) {
                break;
            }
            /*
             * A child shows only inside its parent's client, so the frame
             * under a child placed past the client's edge stays the
             * parent's (Solitaire's status bar, one pixel wider than the
             * client on each side and one below it).
             */
            if (child->visible) {
                take_out(region_out, child, window->client);
            }
        }
    }
}

/* The deepest child of @p found that holds the point, or @p found itself. */
static GuiWindow *descend(GuiWindows *windows, GuiWindow *found, int32_t x, int32_t y)
{
    while (found != NULL && holds(found->client, x, y)) {
        GuiWindow *hit = NULL;

        for (uint32_t depth = 0; hit == NULL; depth++) {
            GuiWindow *child = gui_window_child_at(windows, found, depth);

            if (child == NULL) {
                break;
            }
            if (child->visible && gui_window_holds(child, x, y)) {
                hit = child;
            }
        }

        /* A disabled child lets the pointer through to its parent (Q19DRAW, click_disabled_child).
         */
        if (hit == NULL || (hit->style & WS_DISABLED) != 0) {
            break;
        }
        found = hit;
    }

    return found;
}

GuiWindow *gui_window_from_point(GuiWindows *windows, int32_t x, int32_t y)
{
    GuiWindow *found = NULL;

    for (uint32_t depth = 0; depth < windows->order_len && found == NULL; depth++) {
        GuiWindow *window = &windows->storage[windows->order[depth]];

        if (window->visible && gui_window_holds(window, x, y)) {
            found = window;
        }
    }

    return descend(windows, found, x, y);
}

GuiWindow *gui_window_below_at(GuiWindows *windows, const GuiWindow *window, int32_t x, int32_t y)
{
    GuiWindow *parent = gui_window_parent(windows, window);
    bool below = false;

    if (parent == NULL) {
        return NULL;
    }

    for (uint32_t depth = 0;; depth++) {
        GuiWindow *sibling = gui_window_child_at(windows, parent, depth);

        if (sibling == NULL) {
            return NULL;
        }
        if (sibling == window) {
            below = true;
            continue;
        }
        if (below && sibling->visible && gui_window_holds(sibling, x, y)) {
            return (sibling->style & WS_DISABLED) != 0 ? NULL : descend(windows, sibling, x, y);
        }
    }
}

void gui_window_desktop_region(GuiWindows *windows, RECT area, RECT screen, GuiRegion *region_out)
{
    gui_region_init(region_out, gui_rect_intersect(area, screen));

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *window = &windows->storage[windows->order[depth]];

        if (window->visible) {
            take_out(region_out, window, window->window);
        }
    }
}
