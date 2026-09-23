/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_resource.h"

#include "libk.h"

#define ICON_BASE 0x1600U
#define ACCEL_BASE 0x1700U
#define SYSTEM_ICON_BASE 0x1580U
#define HANDLE_TAG 3U
#define INDEX_SHIFT 2U
#define GENERATION_SHIFT 16U
#define LOW_MASK 0xFFFFU

#define WM_KEYDOWN 0x0100U
#define WM_CHAR 0x0102U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSCHAR 0x0106U

static uint32_t handle_of(uint32_t base, ObjectPoolRef ref)
{
    return (ref.generation << GENERATION_SHIFT) | (base + (ref.index << INDEX_SHIFT) + HANDLE_TAG);
}

static bool ref_of(uint32_t base, uint32_t capacity, uint32_t handle, ObjectPoolRef *ref)
{
    uint32_t low = handle & LOW_MASK;

    if (low < base || (low & ((1U << INDEX_SHIFT) - 1)) != HANDLE_TAG) {
        return false;
    }

    ref->index = (low - base) >> INDEX_SHIFT;
    ref->generation = handle >> GENERATION_SHIFT;

    return ref->index < capacity;
}

void gui_resources_init(GuiResources *resources)
{
    object_pool_init(&resources->icon_pool, resources->icon_slots, resources->icons,
                     sizeof(GuiIcon), GUI_ICON_CAPACITY);
    object_pool_init(&resources->accel_pool, resources->accel_slots, resources->accels,
                     sizeof(GuiAccelTable), GUI_ACCEL_CAPACITY);
}

uint32_t gui_icon_system(uint32_t id)
{
    if (id < GUI_IDI_FIRST || id >= GUI_IDI_FIRST + GUI_IDI_COUNT) {
        return 0;
    }

    return SYSTEM_ICON_BASE + 4U * (id - GUI_IDI_FIRST);
}

uint32_t gui_icon_load(GuiResources *resources, uint32_t owner_pid, uint32_t instance, uint32_t rva,
                       bool *created)
{
    *created = false;

    for (uint32_t index = 0; index < GUI_ICON_CAPACITY; index++) {
        const ObjectPoolSlot *slot = &resources->icon_slots[index];
        const GuiIcon *icon = &resources->icons[index];

        if (slot->used && slot->owner == owner_pid && icon->instance == instance &&
            icon->rva == rva) {
            return icon->handle;
        }
    }

    ObjectPoolRef ref;
    GuiIcon *icon = object_pool_alloc(&resources->icon_pool, GUI_OBJECT_ICON, owner_pid, &ref);

    if (icon == NULL) {
        return 0;
    }

    icon->handle = handle_of(ICON_BASE, ref);
    icon->instance = instance;
    icon->rva = rva;
    *created = true;

    return icon->handle;
}

uint32_t gui_icon_owned(const GuiResources *resources, uint32_t owner_pid)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < GUI_ICON_CAPACITY; index++) {
        const ObjectPoolSlot *slot = &resources->icon_slots[index];

        if (slot->used && slot->owner == owner_pid) {
            count++;
        }
    }

    return count;
}

uint32_t gui_accel_loaded(const GuiResources *resources, uint32_t owner_pid, uint32_t instance,
                          uint32_t rva)
{
    for (uint32_t index = 0; index < GUI_ACCEL_CAPACITY; index++) {
        const ObjectPoolSlot *slot = &resources->accel_slots[index];
        const GuiAccelTable *table = &resources->accels[index];

        if (slot->used && slot->owner == owner_pid && table->instance == instance &&
            table->rva == rva) {
            return table->handle;
        }
    }

    return 0;
}

uint32_t gui_accel_create(GuiResources *resources, uint32_t owner_pid, uint32_t instance,
                          uint32_t rva, const uint8_t *bytes, uint32_t size)
{
    uint32_t count = 0;

    while (count < GUI_ACCEL_ENTRIES && (count + 1) * GUI_ACCEL_RESOURCE_ENTRY <= size) {
        uint8_t flags = bytes[count * GUI_ACCEL_RESOURCE_ENTRY];

        count++;
        if ((flags & GUI_ACCEL_LAST) != 0) {
            break;
        }
    }

    if (count == 0) {
        return 0;
    }

    ObjectPoolRef ref;
    GuiAccelTable *table =
        object_pool_alloc(&resources->accel_pool, GUI_OBJECT_ACCEL, owner_pid, &ref);

    if (table == NULL) {
        return 0;
    }

    table->handle = handle_of(ACCEL_BASE, ref);
    table->instance = instance;
    table->rva = rva;
    table->count = count;

    for (uint32_t index = 0; index < count; index++) {
        const uint8_t *entry = bytes + index * GUI_ACCEL_RESOURCE_ENTRY;

        table->entries[index].flags = entry[0];
        memcpy(&table->entries[index].key, entry + 2, sizeof(uint16_t));
        memcpy(&table->entries[index].command, entry + 4, sizeof(uint16_t));
    }

    return table->handle;
}

const GuiAccelTable *gui_accel_find(const GuiResources *resources, uint32_t handle)
{
    ObjectPoolRef ref;

    if (!ref_of(ACCEL_BASE, GUI_ACCEL_CAPACITY, handle, &ref)) {
        return NULL;
    }

    return object_pool_find(&resources->accel_pool, ref, GUI_OBJECT_ACCEL, OBJECT_POOL_ANY);
}

static bool held(uint8_t flags, uint8_t bit, bool down)
{
    return ((flags & bit) != 0) == down;
}

bool gui_accel_match(const GuiAccelTable *table, uint32_t message, uint32_t wparam,
                     GuiModifiers modifiers, uint16_t *command_out)
{
    bool key = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
    bool character = message == WM_CHAR || message == WM_SYSCHAR;

    if (!key && !character) {
        return false;
    }

    for (uint32_t index = 0; index < table->count; index++) {
        const GuiAccelEntry *entry = &table->entries[index];
        bool virtual_key = (entry->flags & GUI_ACCEL_VIRTKEY) != 0;

        if (virtual_key != key || entry->key != (wparam & 0xFFFFU) ||
            !held(entry->flags, GUI_ACCEL_ALT, modifiers.alt)) {
            continue;
        }
        if (virtual_key && (!held(entry->flags, GUI_ACCEL_SHIFT, modifiers.shift) ||
                            !held(entry->flags, GUI_ACCEL_CONTROL, modifiers.control))) {
            continue;
        }

        *command_out = entry->command;
        return true;
    }

    return false;
}

uint32_t gui_resources_release_owner(GuiResources *resources, uint32_t owner_pid)
{
    return object_pool_release_owner(&resources->icon_pool, owner_pid, NULL, NULL) +
           object_pool_release_owner(&resources->accel_pool, owner_pid, NULL, NULL);
}

uint32_t gui_resources_live(const GuiResources *resources)
{
    return object_pool_live(&resources->icon_pool) + object_pool_live(&resources->accel_pool);
}
