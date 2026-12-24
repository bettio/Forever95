/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_menu.h"

#include "codepage.h"
#include "gui_font.h"
#include "gui_frame.h"
#include "libk.h"

#define MENU_BASE 0x2000U
#define HANDLE_TAG 1U
#define INDEX_SHIFT 2U
#define GENERATION_SHIFT 16U
#define LOW_MASK 0xFFFFU

#define TEMPLATE_HEADER_SIZE 4U

#define TEMPLATE_PLAIN 0U
#define TEMPLATE_EXTENDED 1U
/* An extended item's bResInfo: it opens a popup, and it is its list's last. */
#define EXTENDED_POPUP 0x01U
#define EXTENDED_LAST 0x80U

/* The flags a template item may carry, besides MF_END which only ends a list. */
#define TEMPLATE_FLAGS 0x7F7FU

static uint32_t handle_of(ObjectPoolRef ref)
{
    return (ref.generation << GENERATION_SHIFT) |
           (MENU_BASE + (ref.index << INDEX_SHIFT) + HANDLE_TAG);
}

static bool ref_of(uint32_t handle, ObjectPoolRef *ref)
{
    uint32_t low = handle & LOW_MASK;

    if (low < MENU_BASE || (low & ((1U << INDEX_SHIFT) - 1)) != HANDLE_TAG) {
        return false;
    }

    ref->index = (low - MENU_BASE) >> INDEX_SHIFT;
    ref->generation = handle >> GENERATION_SHIFT;

    return ref->index < GUI_MENU_CAPACITY;
}

void gui_menus_init(GuiMenus *menus, GuiMenuStore store)
{
    object_pool_init(&menus->pool, store.slots, store.storage, sizeof(GuiMenu), GUI_MENU_CAPACITY);
    menus->items = store.items;
    memset(menus->taken, 0, sizeof(menus->taken));
}

static bool block_taken(const GuiMenus *menus, uint32_t block)
{
    return (menus->taken[block / 32U] & (1U << (block % 32U))) != 0;
}

static void mark_blocks(GuiMenus *menus, uint32_t first, uint32_t count, bool taken)
{
    for (uint32_t block = first; block < first + count; block++) {
        if (taken) {
            menus->taken[block / 32U] |= 1U << (block % 32U);
        } else {
            menus->taken[block / 32U] &= ~(1U << (block % 32U));
        }
    }
}

static void give_back_items(GuiMenus *menus, GuiMenu *menu)
{
    if (menu->capacity != 0) {
        mark_blocks(menus, menu->first, menu->capacity / GUI_MENU_BLOCK, false);
    }
    menu->capacity = 0;
    menu->items = NULL;
}

/*
 * Room for @p count items in @p menu's run, moving its items to a longer
 * run, the first that fits, when they need one.
 */
static bool make_room(GuiMenus *menus, GuiMenu *menu, uint32_t count)
{
    if (count <= menu->capacity) {
        return true;
    }
    if (count > GUI_MENU_ITEMS) {
        return false;
    }

    uint32_t capacity = menu->capacity != 0 ? menu->capacity : GUI_MENU_BLOCK;

    while (capacity < count) {
        capacity *= 2U;
    }
    if (capacity > GUI_MENU_ITEMS) {
        capacity = GUI_MENU_ITEMS;
    }

    uint32_t blocks = capacity / GUI_MENU_BLOCK;
    uint32_t held = menu->capacity / GUI_MENU_BLOCK;
    uint32_t run = 0;

    /* A run grows where it is when the blocks after it are free: menus filled in turn pack. */
    if (held != 0 && menu->first + blocks <= GUI_MENU_BLOCKS) {
        uint32_t block = menu->first + held;

        while (block < menu->first + blocks && !block_taken(menus, block)) {
            block++;
        }
        if (block == menu->first + blocks) {
            mark_blocks(menus, menu->first + held, blocks - held, true);
            menu->capacity = capacity;
            return true;
        }
    }

    for (uint32_t block = 0; block < GUI_MENU_BLOCKS; block++) {
        run = block_taken(menus, block) ? 0 : run + 1U;
        if (run == blocks) {
            uint32_t first = block + 1U - blocks;
            GuiMenuItem *items = &menus->items[first * GUI_MENU_BLOCK];

            if (menu->count != 0) {
                memcpy(items, menu->items, menu->count * sizeof(items[0]));
            }
            give_back_items(menus, menu);
            mark_blocks(menus, first, blocks, true);
            menu->first = first;
            menu->capacity = capacity;
            menu->items = items;
            return true;
        }
    }

    return false;
}

GuiMenu *gui_menu_find(GuiMenus *menus, uint32_t handle)
{
    ObjectPoolRef ref;

    if (!ref_of(handle, &ref)) {
        return NULL;
    }

    return object_pool_find(&menus->pool, ref, GUI_OBJECT_MENU, OBJECT_POOL_ANY);
}

bool gui_menu_destroy(GuiMenus *menus, uint32_t handle)
{
    ObjectPoolRef ref;
    GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL) {
        return false;
    }

    /* The template's depth bounds this, and a popup is freed before it is reached again. */
    for (uint32_t index = 0; index < menu->count; index++) {
        if (menu->items[index].submenu != 0) {
            gui_menu_destroy(menus, menu->items[index].submenu);
        }
    }

    give_back_items(menus, menu);
    ref_of(handle, &ref);

    return object_pool_free(&menus->pool, ref);
}

static uint32_t new_menu(GuiMenus *menus, uint32_t owner_pid)
{
    ObjectPoolRef ref;
    GuiMenu *menu = object_pool_alloc(&menus->pool, GUI_OBJECT_MENU, owner_pid, &ref);

    if (menu == NULL) {
        return 0;
    }

    memset(menu, 0, sizeof(*menu));
    menu->handle = handle_of(ref);

    return menu->handle;
}

/* One level of items into @p handle, to the one marked MF_END. */
static bool read_items(GuiMenus *menus, uint32_t owner_pid, GuiTemplateReader *reader,
                       uint32_t handle, uint32_t depth)
{
    if (depth >= GUI_MENU_DEPTH) {
        return false;
    }

    for (;;) {
        uint16_t flags;
        uint16_t id = 0;
        GuiMenuItem item;

        memset(&item, 0, sizeof(item));

        if (!gui_template_u16(reader, &flags) ||
            ((flags & GUI_MF_POPUP) == 0 && !gui_template_u16(reader, &id)) ||
            !gui_template_text(reader, item.text, sizeof(item.text), NULL)) {
            return false;
        }

        item.flags = flags & TEMPLATE_FLAGS;
        item.id = id;

        if ((flags & GUI_MF_POPUP) != 0) {
            item.submenu = new_menu(menus, owner_pid);
            if (item.submenu == 0 ||
                !read_items(menus, owner_pid, reader, item.submenu, depth + 1)) {
                if (item.submenu != 0) {
                    gui_menu_destroy(menus, item.submenu);
                }
                return false;
            }
        } else if (id == 0 && item.text[0] == '\0') {
            item.flags |= GUI_MF_SEPARATOR;
        }
        if ((item.flags & GUI_MF_SEPARATOR) != 0) {
            item.flags |= GUI_MENU_SEPARATOR;
        }

        GuiMenu *menu = gui_menu_find(menus, handle);

        if (!make_room(menus, menu, menu->count + 1U)) {
            if (item.submenu != 0) {
                gui_menu_destroy(menus, item.submenu);
            }
            return false;
        }

        menu->items[menu->count++] = item;

        if ((flags & GUI_MF_END) != 0) {
            return true;
        }
    }
}

/* An extended template's items into @p handle, to the one marked last. */
static bool read_extended_items(GuiMenus *menus, uint32_t owner_pid, GuiTemplateReader *reader,
                                uint32_t handle, uint32_t depth)
{
    if (depth >= GUI_MENU_DEPTH) {
        return false;
    }

    for (;;) {
        uint32_t type;
        uint32_t state;
        uint32_t id;
        uint16_t info;
        GuiMenuItem item;

        memset(&item, 0, sizeof(item));
        gui_template_align(reader);
        if (!gui_template_u32(reader, &type) || !gui_template_u32(reader, &state) ||
            !gui_template_u32(reader, &id) || !gui_template_u16(reader, &info) ||
            !gui_template_text(reader, item.text, sizeof(item.text), NULL)) {
            return false;
        }

        item.flags = (type & GUI_MENU_TYPE_FLAGS) | (state & GUI_MENU_STATE_FLAGS);
        item.id = (uint16_t) id;

        if ((info & EXTENDED_POPUP) != 0) {
            uint32_t help_id;

            gui_template_align(reader);
            item.flags |= GUI_MF_POPUP;
            item.own_id = true;
            item.submenu = new_menu(menus, owner_pid);
            if (item.submenu == 0 || !gui_template_u32(reader, &help_id) ||
                !read_extended_items(menus, owner_pid, reader, item.submenu, depth + 1)) {
                if (item.submenu != 0) {
                    gui_menu_destroy(menus, item.submenu);
                }
                return false;
            }
            gui_menu_find(menus, item.submenu)->help_id = help_id;
        }
        /* An item with no text is a line, a popup item too, which keeps its menu (Q82MEX). */
        if ((item.flags & GUI_MF_SEPARATOR) != 0 || item.text[0] == '\0') {
            item.flags = (item.flags & ~GUI_MENU_STATE_FLAGS) | GUI_MENU_SEPARATOR;
        }

        GuiMenu *menu = gui_menu_find(menus, handle);

        if (!make_room(menus, menu, menu->count + 1U)) {
            if (item.submenu != 0) {
                gui_menu_destroy(menus, item.submenu);
            }
            return false;
        }

        menu->items[menu->count++] = item;

        if ((info & EXTENDED_LAST) != 0) {
            return true;
        }
    }
}

/* An item's text, cut to fit; none leaves it empty. */
static void set_text(GuiMenuItem *item, const char *text)
{
    if (text == NULL) {
        return;
    }

    size_t length = strlen(text);

    if (length > sizeof(item->text) - 1) {
        length = sizeof(item->text) - 1;
    }
    memcpy(item->text, text, length);
    item->text[length] = '\0';
}

uint32_t gui_menu_new(GuiMenus *menus, uint32_t owner_pid)
{
    return new_menu(menus, owner_pid);
}

bool gui_menu_append(GuiMenus *menus, uint32_t handle, uint32_t flags, uint16_t id,
                     const char *text)
{
    GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL || !make_room(menus, menu, menu->count + 1U)) {
        return false;
    }

    GuiMenuItem *item = &menu->items[menu->count++];

    memset(item, 0, sizeof(*item));
    item->flags = flags & ~(GUI_MF_POPUP | GUI_MF_END);
    item->id = id;
    set_text(item, text);

    return true;
}

bool gui_menu_insert(GuiMenus *menus, uint32_t handle, uint32_t position, uint32_t flags,
                     uint16_t id, uint32_t submenu, const char *text, uint32_t data)
{
    GuiMenu *menu = gui_menu_find(menus, handle);
    bool popup = (flags & GUI_MF_POPUP) != 0;

    if (menu == NULL || (popup && gui_menu_find(menus, submenu) == NULL) ||
        !make_room(menus, menu, menu->count + 1U)) {
        return false;
    }
    if (position > menu->count) {
        position = menu->count;
    }

    memmove(&menu->items[position + 1], &menu->items[position],
            (menu->count - position) * sizeof(menu->items[0]));
    menu->count++;

    GuiMenuItem *item = &menu->items[position];

    memset(item, 0, sizeof(*item));
    item->flags = flags & ~GUI_MF_END;
    item->id = popup ? 0 : id;
    item->submenu = popup ? submenu : 0;
    item->data = (flags & GUI_MF_OWNERDRAW) != 0 ? data : 0;
    item->bitmap = (flags & GUI_MF_BITMAP) != 0 ? data : 0;
    set_text(item, text);

    return true;
}

void gui_menu_take_out(GuiMenus *menus, GuiMenuPlace place, bool destroy)
{
    GuiMenu *menu = place.menu;
    uint32_t submenu = menu->items[place.position].submenu;

    memmove(&menu->items[place.position], &menu->items[place.position + 1],
            (menu->count - place.position - 1) * sizeof(menu->items[0]));
    menu->count--;

    if (destroy && submenu != 0) {
        gui_menu_destroy(menus, submenu);
    }
}

bool gui_menu_modify(GuiMenus *menus, GuiMenuPlace place, uint32_t flags, uint16_t id,
                     uint32_t submenu, const char *text, uint32_t data)
{
    bool popup = (flags & GUI_MF_POPUP) != 0;

    if (popup && gui_menu_find(menus, submenu) == NULL) {
        return false;
    }

    GuiMenuItem *item = &place.menu->items[place.position];

    memset(item, 0, sizeof(*item));
    item->flags = flags & ~GUI_MF_END;
    item->id = popup ? 0 : id;
    item->submenu = popup ? submenu : 0;
    item->data = (flags & GUI_MF_OWNERDRAW) != 0 ? data : 0;
    item->bitmap = (flags & GUI_MF_BITMAP) != 0 ? data : 0;
    set_text(item, text);

    return true;
}

bool gui_menu_owner_drawn(const GuiMenuItem *item)
{
    return (item->flags & GUI_MF_OWNERDRAW) != 0;
}

bool gui_menu_picture(const GuiMenuItem *item)
{
    return (item->flags & GUI_MF_BITMAP) != 0 && item->bitmap >= GUI_MENU_PICTURE_SYSTEM &&
           item->bitmap <= GUI_MENU_PICTURE_MINIMIZE_GRAYED;
}

bool gui_menu_put(GuiMenus *menus, uint32_t handle, uint32_t position, const GuiMenuItem *item)
{
    GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL || (item->submenu != 0 && gui_menu_find(menus, item->submenu) == NULL) ||
        !make_room(menus, menu, menu->count + 1U)) {
        return false;
    }
    if (position > menu->count) {
        position = menu->count;
    }

    memmove(&menu->items[position + 1], &menu->items[position],
            (menu->count - position) * sizeof(menu->items[0]));
    menu->count++;
    menu->items[position] = *item;

    return true;
}

void gui_menu_clear_default(GuiMenu *menu)
{
    for (uint32_t index = 0; index < menu->count; index++) {
        menu->items[index].flags &= ~GUI_MF_DEFAULT;
    }
}

void gui_menu_set_default(GuiMenuPlace place)
{
    gui_menu_clear_default(place.menu);
    place.menu->items[place.position].flags |= GUI_MF_DEFAULT;
}

uint32_t gui_menu_item_answer_id(const GuiMenuItem *item)
{
    return item->submenu != 0 && !item->own_id ? item->submenu : item->id;
}

uint32_t gui_menu_default(GuiMenus *menus, uint32_t handle, bool by_position, uint32_t flags)
{
    for (uint32_t depth = 0; depth <= GUI_MENU_DEPTH; depth++) {
        const GuiMenu *menu = gui_menu_find(menus, handle);
        uint32_t position = 0;

        if (menu == NULL) {
            return GUI_MENU_NO_ITEM;
        }
        while (position < menu->count && (menu->items[position].flags & GUI_MF_DEFAULT) == 0) {
            position++;
        }
        if (position == menu->count) {
            return GUI_MENU_NO_ITEM;
        }

        const GuiMenuItem *item = &menu->items[position];

        if ((item->flags & GUI_MF_ENABLE_MASK) != 0 && (flags & GUI_GMDI_USEDISABLED) == 0) {
            return GUI_MENU_NO_ITEM;
        }
        if ((flags & GUI_GMDI_GOINTOPOPUPS) != 0 && item->submenu != 0 &&
            gui_menu_default(menus, item->submenu, by_position, flags & ~GUI_GMDI_GOINTOPOPUPS) !=
                GUI_MENU_NO_ITEM) {
            handle = item->submenu;
            continue;
        }

        return by_position ? position : gui_menu_item_answer_id(item);
    }

    return GUI_MENU_NO_ITEM;
}

bool gui_menu_radio(GuiMenus *menus, uint32_t handle, uint32_t first, uint32_t last, uint32_t check,
                    bool by_position)
{
    GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL) {
        return false;
    }
    if (!by_position) {
        GuiMenuPlace first_place;
        GuiMenuPlace last_place;
        GuiMenuPlace check_place;

        if (!gui_menu_locate(menus, handle, first, false, &first_place) ||
            !gui_menu_locate(menus, handle, last, false, &last_place) ||
            !gui_menu_locate(menus, handle, check, false, &check_place) ||
            first_place.menu != last_place.menu || first_place.menu != check_place.menu) {
            return false;
        }
        menu = first_place.menu;
        first = first_place.position;
        last = last_place.position;
        check = check_place.position;
    }
    if (menu->count == 0 || first > last) {
        return false;
    }
    if (last >= menu->count) {
        last = menu->count - 1U;
    }
    if (check < first || check > last) {
        return false;
    }

    for (uint32_t position = first; position <= last; position++) {
        menu->items[position].flags &= ~GUI_MF_CHECKED;
    }
    menu->items[check].flags |= GUI_MF_CHECKED | GUI_MF_RADIOCHECK;

    return true;
}

uint32_t gui_menu_load(GuiMenus *menus, uint32_t owner_pid, const GuiTemplate *source)
{
    GuiTemplateReader reader;
    uint16_t version;
    uint16_t header_size;
    uint32_t help_id = 0;

    gui_template_reader_init(&reader, source, source->start);
    if (!gui_template_u16(&reader, &version) || !gui_template_u16(&reader, &header_size) ||
        (version != TEMPLATE_PLAIN && version != TEMPLATE_EXTENDED) ||
        (version == TEMPLATE_EXTENDED && !gui_template_u32(&reader, &help_id))) {
        return 0;
    }

    /* The size the header gives counts from after it. */
    gui_template_reader_init(&reader, source, source->start + TEMPLATE_HEADER_SIZE + header_size);

    uint32_t handle = new_menu(menus, owner_pid);

    if (handle == 0) {
        return 0;
    }

    bool read = version == TEMPLATE_EXTENDED
                    ? read_extended_items(menus, owner_pid, &reader, handle, 0)
                    : read_items(menus, owner_pid, &reader, handle, 0);

    if (!read) {
        gui_menu_destroy(menus, handle);
        return 0;
    }
    gui_menu_find(menus, handle)->help_id = help_id;

    return handle;
}

uint32_t gui_menu_submenu(GuiMenus *menus, uint32_t handle, uint32_t position)
{
    const GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL || position >= menu->count) {
        return 0;
    }

    return menu->items[position].submenu;
}

static bool locate_command(GuiMenus *menus, uint32_t handle, uint32_t command, uint32_t depth,
                           GuiMenuPlace *place_out)
{
    GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL || depth > GUI_MENU_DEPTH) {
        return false;
    }

    for (uint32_t position = 0; position < menu->count; position++) {
        const GuiMenuItem *item = &menu->items[position];

        if (item->submenu != 0) {
            if (item->own_id && item->id == command) {
                place_out->menu = menu;
                place_out->position = position;
                return true;
            }
            if (locate_command(menus, item->submenu, command, depth + 1, place_out)) {
                return true;
            }
            continue;
        }
        if (item->id == command) {
            place_out->menu = menu;
            place_out->position = position;
            return true;
        }
    }

    return false;
}

bool gui_menu_locate(GuiMenus *menus, uint32_t handle, uint32_t item, bool by_position,
                     GuiMenuPlace *place_out)
{
    GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL) {
        return false;
    }

    if (by_position) {
        if (item >= menu->count) {
            return false;
        }
        place_out->menu = menu;
        place_out->position = item;
        return true;
    }

    return locate_command(menus, handle, item & 0xFFFFU, 0, place_out);
}

uint32_t gui_menu_check(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags)
{
    GuiMenuPlace place;

    if (!gui_menu_locate(menus, handle, item, (flags & GUI_MF_BYPOSITION) != 0, &place)) {
        return GUI_MENU_NO_ITEM;
    }

    GuiMenuItem *entry = &place.menu->items[place.position];
    uint32_t before = entry->flags & GUI_MF_CHECKED;

    entry->flags = (entry->flags & ~GUI_MF_CHECKED) | (flags & GUI_MF_CHECKED);

    return before;
}

uint32_t gui_menu_enable(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags)
{
    GuiMenuPlace place;

    if (!gui_menu_locate(menus, handle, item, (flags & GUI_MF_BYPOSITION) != 0, &place)) {
        return GUI_MENU_NO_ITEM;
    }

    GuiMenuItem *entry = &place.menu->items[place.position];
    uint32_t before = entry->flags & GUI_MF_ENABLE_MASK;

    if ((flags & GUI_MF_ENABLE_MASK) == 0) {
        entry->flags &= ~GUI_MF_ENABLE_MASK;
    } else {
        entry->flags |= flags & GUI_MF_ENABLE_MASK;
    }

    return before;
}

uint32_t gui_menu_item_count(GuiMenus *menus, uint32_t handle)
{
    const GuiMenu *menu = gui_menu_find(menus, handle);

    return menu != NULL ? menu->count : GUI_MENU_NO_ITEM;
}

uint32_t gui_menu_item_id(GuiMenus *menus, uint32_t handle, uint32_t position)
{
    const GuiMenu *menu = gui_menu_find(menus, handle);

    if (menu == NULL || position >= menu->count || menu->items[position].submenu != 0) {
        return GUI_MENU_NO_ITEM;
    }

    return menu->items[position].id;
}

uint32_t gui_menu_state(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags)
{
    GuiMenuPlace place;

    if (!gui_menu_locate(menus, handle, item, (flags & GUI_MF_BYPOSITION) != 0, &place)) {
        return GUI_MENU_NO_ITEM;
    }

    const GuiMenuItem *entry = &place.menu->items[place.position];

    if (entry->submenu == 0) {
        return entry->flags;
    }

    const GuiMenu *submenu = gui_menu_find(menus, entry->submenu);
    uint32_t count = submenu != NULL ? submenu->count : 0;

    return (count << 8) | (entry->flags & 0xFFU);
}

bool gui_menu_string(GuiMenus *menus, uint32_t handle, uint32_t item, uint32_t flags, char *out,
                     uint32_t out_size, uint32_t *length_out)
{
    GuiMenuPlace place;

    if (out_size == 0 ||
        !gui_menu_locate(menus, handle, item, (flags & GUI_MF_BYPOSITION) != 0, &place)) {
        return false;
    }

    const char *text = place.menu->items[place.position].text;
    uint32_t length = (uint32_t) strlen(text);

    if (length > out_size - 1) {
        length = out_size - 1;
    }
    memcpy(out, text, length);
    out[length] = '\0';
    *length_out = length;

    return true;
}

#define SC_SIZE 0xF000U
#define SC_MOVE 0xF010U
#define SC_MINIMIZE 0xF020U
#define SC_MAXIMIZE 0xF030U
#define SC_NEXTWINDOW 0xF040U
#define SC_CLOSE 0xF060U
#define SC_RESTORE 0xF120U

#define SYSTEM_MENU_GRAYED (GUI_MF_GRAYED | GUI_MF_DISABLED)

uint32_t gui_menu_system_create(GuiMenus *menus, uint32_t owner_pid, bool mdi_child)
{
    static const struct
    {
        uint16_t id;
        uint32_t flags;
        const char *text;
    } items[] = {
        {SC_RESTORE, 0, "&Restore"},   {SC_MOVE, 0, "&Move"},         {SC_SIZE, 0, "&Size"},
        {SC_MINIMIZE, 0, "Mi&nimize"}, {SC_MAXIMIZE, 0, "Ma&ximize"}, {0, GUI_MENU_SEPARATOR, ""},
    };
    uint32_t outer = gui_menu_new(menus, owner_pid);
    uint32_t popup = gui_menu_new(menus, owner_pid);
    GuiMenu *menu = gui_menu_find(menus, outer);

    if (menu == NULL || gui_menu_find(menus, popup) == NULL || !make_room(menus, menu, 1)) {
        gui_menu_destroy(menus, outer);
        gui_menu_destroy(menus, popup);
        return 0;
    }

    memset(&menu->items[0], 0, sizeof(menu->items[0]));
    menu->items[0].flags = GUI_MF_POPUP;
    menu->items[0].submenu = popup;
    menu->count = 1;
    for (uint32_t index = 0; index < sizeof(items) / sizeof(items[0]); index++) {
        (void) gui_menu_append(menus, popup, items[index].flags, items[index].id,
                               items[index].text);
    }
    (void) gui_menu_append(menus, popup, 0, SC_CLOSE,
                           mdi_child ? "&Close\tCtrl+F4" : "&Close\tAlt+F4");
    if (mdi_child) {
        (void) gui_menu_append(menus, popup, GUI_MENU_SEPARATOR, 0, "");
        (void) gui_menu_append(menus, popup, 0, SC_NEXTWINDOW, "Nex&t\tCtrl+F6");
    }

    return outer;
}

static void set_grayed(GuiMenus *menus, uint32_t popup, uint32_t command, bool grayed)
{
    (void) gui_menu_enable(menus, popup, command, 0);
    if (grayed) {
        (void) gui_menu_enable(menus, popup, command, SYSTEM_MENU_GRAYED);
    }
}

void gui_menu_system_ready(GuiMenus *menus, uint32_t popup, GuiMenuSystemState state)
{
    GuiMenuPlace place;

    static const uint32_t defaults[] = {SC_CLOSE, SC_MAXIMIZE, SC_RESTORE};
    uint32_t chosen = SC_CLOSE;

    if (state.from_task) {
        chosen = state.maximized || state.minimized ? SC_RESTORE : SC_MAXIMIZE;
    }

    set_grayed(menus, popup, SC_RESTORE, !state.maximized && !state.minimized);
    set_grayed(menus, popup, SC_MOVE, state.maximized);
    set_grayed(menus, popup, SC_SIZE, state.maximized || state.minimized || !state.sizable);
    set_grayed(menus, popup, SC_MINIMIZE, state.minimized || !state.minimize_box);
    set_grayed(menus, popup, SC_MAXIMIZE, state.maximized || !state.maximize_box);
    for (uint32_t index = 0; index < sizeof(defaults) / sizeof(defaults[0]); index++) {
        if (defaults[index] != chosen &&
            gui_menu_locate(menus, popup, defaults[index], false, &place)) {
            place.menu->items[place.position].flags &= ~GUI_MF_DEFAULT;
        }
    }
    if (gui_menu_locate(menus, popup, chosen, false, &place)) {
        place.menu->items[place.position].flags |= GUI_MF_DEFAULT;
    }
}

bool gui_menu_command_popup(GuiMenus *menus, uint32_t handle, uint32_t command, uint32_t *popup_out,
                            uint32_t *position_out, uint32_t *item_flags_out)
{
    const GuiMenu *menu = gui_menu_find(menus, handle);
    GuiMenuPlace place;

    if (menu == NULL) {
        return false;
    }

    for (uint32_t position = 0; position < menu->count; position++) {
        const GuiMenuItem *item = &menu->items[position];

        if (item->submenu == 0) {
            if (item->id == command) {
                *popup_out = 0;
                *position_out = position;
                *item_flags_out = item->flags;
                return true;
            }
            continue;
        }
        if (locate_command(menus, item->submenu, command, 1, &place)) {
            *popup_out = item->submenu;
            *position_out = position;
            *item_flags_out = place.menu->items[place.position].flags;
            return true;
        }
    }

    return false;
}

static void release_items(void *object, void *context)
{
    give_back_items(context, object);
}

uint32_t gui_menu_release_owner(GuiMenus *menus, uint32_t owner_pid)
{
    return object_pool_release_owner(&menus->pool, owner_pid, release_items, menus);
}

uint32_t gui_menu_live(const GuiMenus *menus)
{
    return object_pool_live(&menus->pool);
}

const char *gui_menu_accelerator(const char *text)
{
    for (; *text != '\0'; text++) {
        if (*text == '\t') {
            return text + 1;
        }
    }

    return NULL;
}

char gui_menu_mnemonic(const char *text)
{
    for (uint32_t index = 0; text[index] != '\0' && text[index] != '\t'; index++) {
        if (text[index] == '&') {
            return text[index + 1] != '&' ? text[index + 1] : 0;
        }
    }

    return 0;
}

typedef struct
{
    uint8_t letter;
    bool marked;
} LabelKey;

typedef struct
{
    uint32_t answering;
    uint32_t usable;
    uint32_t first;
    uint32_t after_selected;
} LetterTally;

static LabelKey label_key(const char *text)
{
    LabelKey key = {0U, false};
    const char *cursor = text;

    while (*cursor != '\0') {
        if (*cursor != '&') {
            cursor++;
        } else if (cursor[1] == '&') {
            cursor += 2;
        } else {
            /* A single '&' at the end yields letter 0, which no typed letter can equal. */
            key.letter = codepage_lower_1252((uint8_t) cursor[1]);
            key.marked = cursor[1] != '\0';
            return key;
        }
    }

    cursor = text;
    if (*cursor == '\b') {
        cursor++;
    }
    while (*cursor == ' ') {
        cursor++;
    }
    key.letter = codepage_lower_1252((uint8_t) *cursor);

    return key;
}

static void tally_add(LetterTally *tally, uint32_t position, uint32_t flags, uint32_t selected)
{
    tally->answering++;
    if ((flags & (GUI_MF_GRAYED | GUI_MF_DISABLED)) != 0U) {
        return;
    }

    if (tally->usable == 0U) {
        tally->first = position;
    }
    /* GUI_MENU_NO_POSITION is above every position, so then nothing comes after the selection. */
    if (position > selected && tally->after_selected == GUI_MENU_NO_POSITION) {
        tally->after_selected = position;
    }
    tally->usable++;
}

gui_menu_letter_t gui_menu_letter(const GuiMenu *menu, uint32_t selected, uint32_t character,
                                  uint32_t *position_out)
{
    const uint32_t silent_flags = GUI_MF_SEPARATOR | GUI_MF_BITMAP | GUI_MF_OWNERDRAW;
    LetterTally marking = {0U, 0U, GUI_MENU_NO_POSITION, GUI_MENU_NO_POSITION};
    LetterTally beginning = marking;
    uint8_t letter = (uint8_t) (character & 0xFFU);

    if (menu == NULL || menu->items == NULL || letter == 0U) {
        return GuiMenuLetterNone;
    }

    letter = codepage_lower_1252(letter);
    for (uint32_t position = 0U; position < menu->count; position++) {
        const GuiMenuItem *item = &menu->items[position];

        if ((item->flags & silent_flags) == 0U) {
            LabelKey key = label_key(item->text);

            if (key.letter == letter) {
                tally_add(key.marked ? &marking : &beginning, position, item->flags, selected);
            }
        }
    }

    /* A grayed item that marks the letter still keeps those that merely begin with it silent. */
    const LetterTally *tally = marking.answering != 0U ? &marking : &beginning;

    if (tally->answering == 0U) {
        return GuiMenuLetterNone;
    }
    if (tally->usable == 0U) {
        return GuiMenuLetterGrayed;
    }
    if (tally->usable == 1U) {
        *position_out = tally->first;
        return GuiMenuLetterOne;
    }

    if (tally->after_selected != GUI_MENU_NO_POSITION) {
        *position_out = tally->after_selected;
    } else {
        *position_out = tally->first;
    }

    return GuiMenuLetterMany;
}

int32_t gui_menu_label_width(const char *text, const GfxFace *face)
{
    int32_t width = 0;

    for (uint32_t index = 0; text[index] != '\0' && text[index] != '\t'; index++) {
        if (text[index] == '&' && text[index + 1] != '\0') {
            index++;
        }
        width += gfx_face_advance(face, (uint8_t) text[index]);
    }

    return width;
}

int32_t gui_menu_accelerator_width(const char *text, const GfxFace *face)
{
    const char *accelerator = gui_menu_accelerator(text);

    return accelerator != NULL
               ? gfx_text_width(face, accelerator, (uint32_t) strlen(accelerator), NULL)
               : 0;
}

/*
 * An item's label as wide as it is drawn: a default item bold, a pixel wider
 * a character, and one more for the emboldening's overhang (Q95ACT3: a
 * minimized window's system menu, Restore its default, 2 wider than a normal
 * one's, whose default Close stays narrower than Maximize; SHOTSB2's B09).
 */
static int32_t drawn_label_width(const GuiMenuItem *item, const GfxFace *face)
{
    if ((item->flags & GUI_MF_DEFAULT) == 0) {
        return gui_menu_label_width(item->text, face);
    }

    GfxFace bold = *face;

    bold.bold = true;

    return gui_menu_label_width(item->text, &bold) + 1;
}

/* The widest label of a menu's items, and the widest accelerator. */
static void widest(const GuiMenu *menu, const GfxFace *face, int32_t *label_out,
                   int32_t *accelerator_out)
{
    int32_t label = 0;
    int32_t accelerator = 0;

    for (uint32_t position = 0; position < menu->count; position++) {
        if (gui_menu_owner_drawn(&menu->items[position])) {
            continue;
        }

        int32_t item_label = drawn_label_width(&menu->items[position], face);
        int32_t item_accelerator = gui_menu_accelerator_width(menu->items[position].text, face);

        label = item_label > label ? item_label : label;
        accelerator = item_accelerator > accelerator ? item_accelerator : accelerator;
    }

    *label_out = label;
    *accelerator_out = accelerator;
}

static uint32_t column_end(const GuiMenu *menu, uint32_t first);

int32_t gui_menu_accelerator_left_at(const GuiMenu *menu, uint32_t position, const GfxFace *face)
{
    uint32_t first = gui_menu_column_first(menu, position);
    uint32_t end = column_end(menu, first);
    int32_t label = 0;

    for (uint32_t index = first; index < end && index < menu->count; index++) {
        if (!gui_menu_owner_drawn(&menu->items[index])) {
            int32_t width = drawn_label_width(&menu->items[index], face);

            label = width > label ? width : label;
        }
    }

    return GUI_MENU_POPUP_TEXT_LEFT + label + GUI_MENU_POPUP_ACCEL_GAP;
}

int32_t gui_menu_accelerator_left(const GuiMenu *menu, const GfxFace *face)
{
    int32_t label;
    int32_t accelerator;

    widest(menu, face, &label, &accelerator);

    return GUI_MENU_POPUP_TEXT_LEFT + label + GUI_MENU_POPUP_ACCEL_GAP;
}

static int32_t owner_drawn_width(const GuiMenuItem *item, const GfxFace *face)
{
    return (int32_t) item->drawn_width + 2 * gui_font_base_width(face);
}

static int32_t bar_item_width(const GuiMenuItem *item, const GfxFace *face, bool byte_aligned)
{
    if (gui_menu_picture(item)) {
        return item->bitmap == GUI_MENU_PICTURE_SYSTEM ? GUI_MENU_PICTURE_ICON_WIDTH
                                                       : GUI_MENU_PICTURE_BUTTON_WIDTH;
    }

    int32_t width = gui_menu_owner_drawn(item)
                        ? owner_drawn_width(item, face)
                        : 2 * GUI_MENU_BAR_PADDING + gui_menu_label_width(item->text, face);

    if (byte_aligned) {
        width = (width + GUI_MENU_BAR_BYTE - 1) / GUI_MENU_BAR_BYTE * GUI_MENU_BAR_BYTE;
    }

    return width;
}

/*
 * A bar's items, left to right; the run from its first MFT_RIGHTJUSTIFY
 * item to its end is laid as one, ending at the bar's right edge; an item
 * with MF_MENUBREAK starts a row, back at the left before the run, but not
 * inside it, where the rest drops a row where it was (82X:365-368, MN08).
 * Running out of room was not measured: items go on past the edge
 * (PROVISIONAL).
 */
static RECT bar_layout(const GuiMenu *menu, RECT bar, uint32_t position, const GfxFace *face,
                       bool byte_aligned, uint32_t *rows_out)
{
    uint32_t run = 0;
    int32_t run_width = 0;
    int32_t x = bar.left;
    uint32_t row = 0;
    RECT found = {bar.left, bar.top, bar.left, bar.top + GUI_MENU_BAR_ITEM_HEIGHT};

    while (run < menu->count && (menu->items[run].flags & GUI_MF_RIGHTJUSTIFY) == 0) {
        run++;
    }
    for (uint32_t index = run; index < menu->count; index++) {
        run_width += bar_item_width(&menu->items[index], face, byte_aligned);
    }

    for (uint32_t index = 0; index < menu->count; index++) {
        int32_t width = bar_item_width(&menu->items[index], face, byte_aligned);

        if (index > 0 && (menu->items[index].flags & GUI_MF_MENUBREAK) != 0) {
            row++;
            if (index <= run) {
                x = bar.left;
            }
        }
        if (index == run && bar.right - run_width > x) {
            x = bar.right - run_width;
        }
        if (index == position) {
            int32_t top = bar.top + (int32_t) row * GUI_MENU_BAR_ITEM_HEIGHT;

            found = (RECT) {x, top, x + width, top + GUI_MENU_BAR_ITEM_HEIGHT};
        }
        x += width;
    }
    if (rows_out != NULL) {
        *rows_out = row + 1U;
    }

    return found;
}

RECT gui_menu_bar_item(const GuiMenu *menu, RECT bar, uint32_t position, const GfxFace *face,
                       bool byte_aligned)
{
    return bar_layout(menu, bar, position, face, byte_aligned, NULL);
}

uint32_t gui_menu_bar_rows(const GuiMenu *menu, RECT bar, const GfxFace *face, bool byte_aligned)
{
    uint32_t rows;

    (void) bar_layout(menu, bar, GUI_MENU_NO_POSITION, face, byte_aligned, &rows);

    return rows;
}

static bool holds(RECT rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

uint32_t gui_menu_bar_hit(const GuiMenu *menu, RECT bar, int32_t x, int32_t y, const GfxFace *face,
                          bool byte_aligned)
{
    for (uint32_t position = 0; position < menu->count; position++) {
        if (holds(gui_menu_bar_item(menu, bar, position, face, byte_aligned), x, y)) {
            return position;
        }
    }

    return GUI_MENU_NO_POSITION;
}

static int32_t item_height(const GuiMenuItem *item)
{
    if (gui_menu_owner_drawn(item)) {
        return item->drawn_height;
    }

    return (item->flags & GUI_MF_SEPARATOR) != 0 ? GUI_MENU_POPUP_SEPARATOR_HEIGHT
                                                 : GUI_MENU_POPUP_ITEM_HEIGHT;
}

static bool starts_column(const GuiMenu *menu, uint32_t position)
{
    return position > 0 &&
           (menu->items[position].flags & (GUI_MF_MENUBREAK | GUI_MF_MENUBARBREAK)) != 0;
}

/* The end of the column that starts at @p first: the next item that starts one, or the menu's. */
static uint32_t column_end(const GuiMenu *menu, uint32_t first)
{
    uint32_t end = first + 1U;

    while (end < menu->count && !starts_column(menu, end)) {
        end++;
    }

    return end;
}

/* How wide a column's items are, its widest label and accelerator's, or widest owner-drawn item. */
static int32_t column_width(const GuiMenu *menu, uint32_t first, uint32_t end, const GfxFace *face)
{
    int32_t label = 0;
    int32_t accelerator = 0;
    int32_t drawn = -1;
    bool written = false;

    for (uint32_t position = first; position < end; position++) {
        const GuiMenuItem *item = &menu->items[position];

        if (gui_menu_owner_drawn(item)) {
            int32_t width = owner_drawn_width(item, face);

            drawn = width > drawn ? width : drawn;
            continue;
        }
        written = written || (item->flags & GUI_MF_SEPARATOR) == 0;

        int32_t item_label = drawn_label_width(item, face);
        int32_t item_accelerator = gui_menu_accelerator_width(item->text, face);

        label = item_label > label ? item_label : label;
        accelerator = item_accelerator > accelerator ? item_accelerator : accelerator;
    }

    /* A column of owner-drawn items alone, separators aside, is as wide as its widest one. */
    int32_t inner = drawn >= 0 && !written
                        ? 0
                        : GUI_MENU_POPUP_TEXT_LEFT + label +
                              (accelerator != 0 ? GUI_MENU_POPUP_ACCEL_GAP + accelerator +
                                                      GUI_MENU_POPUP_ACCEL_RIGHT
                                                : GUI_MENU_POPUP_TEXT_RIGHT);

    return drawn > inner ? drawn : inner;
}

void gui_menu_popup_size(const GuiMenu *menu, const GfxFace *face, int32_t *width_out,
                         int32_t *height_out)
{
    int32_t width = 0;
    int32_t tallest = 0;

    for (uint32_t first = 0; first < menu->count;) {
        uint32_t end = column_end(menu, first);
        int32_t height = 0;

        for (uint32_t position = first; position < end; position++) {
            height += item_height(&menu->items[position]);
        }
        width += (first > 0 ? GUI_MENU_COLUMN_GAP : 0) + column_width(menu, first, end, face);
        tallest = height > tallest ? height : tallest;
        first = end;
    }
    if (menu->count == 0) {
        width = column_width(menu, 0, 0, face);
    }

    *width_out = 2 * GUI_MENU_POPUP_BORDER + width;
    *height_out = 2 * GUI_MENU_POPUP_BORDER + tallest;
}

bool gui_menu_has_columns(const GuiMenu *menu)
{
    return column_end(menu, 0) < menu->count;
}

RECT gui_menu_popup_column(const GuiMenu *menu, RECT popup, uint32_t position)
{
    RECT column = {popup.left + GUI_MENU_POPUP_BORDER, popup.top + GUI_MENU_POPUP_BORDER,
                   popup.right - GUI_MENU_POPUP_BORDER, popup.bottom - GUI_MENU_POPUP_BORDER};

    if (!gui_menu_has_columns(menu)) {
        return column;
    }

    GfxFace face = gui_font_interface_face(GuiFontMenu);
    int32_t left = column.left;

    for (uint32_t first = 0; first < menu->count;) {
        uint32_t end = column_end(menu, first);
        int32_t width = column_width(menu, first, end, &face);

        if (position < end) {
            column.left = left;
            column.right = left + width;
            return column;
        }
        left += width + GUI_MENU_COLUMN_GAP;
        first = end;
    }

    return column;
}

uint32_t gui_menu_column_first(const GuiMenu *menu, uint32_t position)
{
    while (position > 0 && position < menu->count && !starts_column(menu, position)) {
        position--;
    }

    return position;
}

RECT gui_menu_popup_item(const GuiMenu *menu, RECT popup, uint32_t position)
{
    RECT column = gui_menu_popup_column(menu, popup, position);
    uint32_t first = position < menu->count ? gui_menu_column_first(menu, position) : 0;
    int32_t top = column.top;

    for (uint32_t index = first; index < position && index < menu->count; index++) {
        top += item_height(&menu->items[index]);
    }

    int32_t height = position < menu->count ? item_height(&menu->items[position]) : 0;
    RECT item = {column.left, top, column.right, top + height};

    return item;
}

uint32_t gui_menu_popup_hit(const GuiMenu *menu, RECT popup, int32_t x, int32_t y)
{
    for (uint32_t position = 0; position < menu->count; position++) {
        if (holds(gui_menu_popup_item(menu, popup, position), x, y)) {
            return position;
        }
    }

    return GUI_MENU_NO_POSITION;
}
