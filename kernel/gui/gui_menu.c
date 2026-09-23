/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_menu.h"

#include "codepage.h"
#include "libk.h"

#define MENU_BASE 0x2000U
#define HANDLE_TAG 1U
#define INDEX_SHIFT 2U
#define GENERATION_SHIFT 16U
#define LOW_MASK 0xFFFFU

#define TEMPLATE_HEADER_SIZE 4U
#define CODE_PAGE_ANSI 1252U

/* The flags a template item may carry, besides MF_END which only ends a list. */
#define TEMPLATE_FLAGS 0x7F7FU

typedef struct
{
    const uint8_t *bytes;
    uint32_t size;
    uint32_t offset;
} Reader;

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

static bool read_u16(Reader *reader, uint16_t *out)
{
    if (reader->offset + 2 > reader->size) {
        return false;
    }

    memcpy(out, reader->bytes + reader->offset, sizeof(*out));
    reader->offset += 2;

    return true;
}

/* A NUL-terminated UTF-16 string, kept in 1252 as far as it fits. */
static bool read_text(Reader *reader, char *out, uint32_t out_size)
{
    uint32_t length = 0;

    for (;;) {
        uint16_t character;
        uint8_t byte;

        if (!read_u16(reader, &character)) {
            return false;
        }
        if (character == 0) {
            break;
        }
        if (!codepage_from_unicode(CODE_PAGE_ANSI, character, &byte)) {
            byte = '?';
        }
        if (length + 1 < out_size) {
            out[length++] = (char) byte;
        }
    }

    out[length] = '\0';

    return true;
}

void gui_menus_init(GuiMenus *menus)
{
    object_pool_init(&menus->pool, menus->slots, menus->storage, sizeof(GuiMenu),
                     GUI_MENU_CAPACITY);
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
static bool read_items(GuiMenus *menus, uint32_t owner_pid, Reader *reader, uint32_t handle,
                       uint32_t depth)
{
    if (depth >= GUI_MENU_DEPTH) {
        return false;
    }

    for (;;) {
        uint16_t flags;
        uint16_t id = 0;
        GuiMenuItem item;

        memset(&item, 0, sizeof(item));

        if (!read_u16(reader, &flags) || ((flags & GUI_MF_POPUP) == 0 && !read_u16(reader, &id)) ||
            !read_text(reader, item.text, sizeof(item.text))) {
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

        GuiMenu *menu = gui_menu_find(menus, handle);

        if (menu->count == GUI_MENU_ITEMS) {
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

uint32_t gui_menu_load(GuiMenus *menus, uint32_t owner_pid, const uint8_t *bytes, uint32_t size)
{
    Reader reader = {bytes, size, 0};
    uint16_t version;
    uint16_t header_size;

    if (!read_u16(&reader, &version) || !read_u16(&reader, &header_size) || version != 0) {
        return 0;
    }

    reader.offset = TEMPLATE_HEADER_SIZE + header_size;

    uint32_t handle = new_menu(menus, owner_pid);

    if (handle == 0) {
        return 0;
    }

    if (!read_items(menus, owner_pid, &reader, handle, 0)) {
        gui_menu_destroy(menus, handle);
        return 0;
    }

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

uint32_t gui_menu_release_owner(GuiMenus *menus, uint32_t owner_pid)
{
    return object_pool_release_owner(&menus->pool, owner_pid, NULL, NULL);
}

uint32_t gui_menu_live(const GuiMenus *menus)
{
    return object_pool_live(&menus->pool);
}
