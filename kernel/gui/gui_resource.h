/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_RESOURCE_H_
#define _GUI_RESOURCE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "object_pool.h"

/*
 * Icons and accelerator tables loaded from a program's resources (ADR-103).
 * Windows 95 hands out one handle per resource: loading the same icon or the
 * same table again answers the handle it gave the first time (Q18RES). So
 * each object remembers which module and which resource it came from, and a
 * load looks for it before making another. Each belongs to the process that
 * loaded it and goes when that process ends.
 *
 * Handles are shaped like the created GDI objects' but based elsewhere:
 *
 *   bits 31..16  the slot's generation
 *   bits 15..0   base + 4 * slot + 3
 *
 * with icons based at 0x1600 and tables at 0x1700, clear of windows, DCs,
 * pens, brushes and cursors. The system's icons, IDI_APPLICATION and its five
 * neighbours, are nobody's and have fixed handles from 0x1580. Windows 95's
 * own values were not copied.
 *
 * An icon holds no picture yet: nothing that loads one draws it so far.
 */
#define GUI_ICON_CAPACITY 32U
#define GUI_ACCEL_CAPACITY 16U
#define GUI_ACCEL_ENTRIES 128U

#define GUI_OBJECT_ICON 6U
#define GUI_OBJECT_ACCEL 7U

/* LoadIconA's IDI_ numbers for the system's icons. */
#define GUI_IDI_FIRST 32512U
#define GUI_IDI_COUNT 6U

/* An ACCEL entry's fVirt bits. */
#define GUI_ACCEL_VIRTKEY 0x01U
#define GUI_ACCEL_SHIFT 0x04U
#define GUI_ACCEL_CONTROL 0x08U
#define GUI_ACCEL_ALT 0x10U
#define GUI_ACCEL_LAST 0x80U

/* The size of an ACCEL entry in a resource: fVirt, key, cmd and padding. */
#define GUI_ACCEL_RESOURCE_ENTRY 8U

typedef struct GuiIcon
{
    uint32_t handle;
    uint32_t instance;
    uint32_t rva;
} GuiIcon;

typedef struct GuiAccelEntry
{
    uint8_t flags;
    uint16_t key;
    uint16_t command;
} GuiAccelEntry;

typedef struct GuiAccelTable
{
    uint32_t handle;
    uint32_t instance;
    uint32_t rva;
    uint32_t count;
    GuiAccelEntry entries[GUI_ACCEL_ENTRIES];
} GuiAccelTable;

typedef struct GuiResources
{
    ObjectPool icon_pool;
    ObjectPoolSlot icon_slots[GUI_ICON_CAPACITY];
    GuiIcon icons[GUI_ICON_CAPACITY];
    ObjectPool accel_pool;
    ObjectPoolSlot accel_slots[GUI_ACCEL_CAPACITY];
    GuiAccelTable accels[GUI_ACCEL_CAPACITY];
} GuiResources;

/* Which modifier keys are down, as the key state programs see says. */
typedef struct GuiModifiers
{
    bool shift;
    bool control;
    bool alt;
} GuiModifiers;

void gui_resources_init(GuiResources *resources);

/**
 * @brief The handle of a system icon, by its IDI_ number, or 0
 */
uint32_t gui_icon_system(uint32_t id);

/**
 * @brief The icon a process loaded from a module's resource, made if new
 *
 * @param[out] created Whether this call made it
 * @return Its handle, or 0 when the table is full
 */
uint32_t gui_icon_load(GuiResources *resources, uint32_t owner_pid, uint32_t instance, uint32_t rva,
                       bool *created);

/**
 * @brief How many icons a process holds
 */
uint32_t gui_icon_owned(const GuiResources *resources, uint32_t owner_pid);

/**
 * @brief The table a process loaded from a module's resource, or 0
 */
uint32_t gui_accel_loaded(const GuiResources *resources, uint32_t owner_pid, uint32_t instance,
                          uint32_t rva);

/**
 * @brief Make a table from a resource's bytes
 *
 * The entries run to the one marked last or to the end of the bytes,
 * whichever comes first, and at most GUI_ACCEL_ENTRIES are kept.
 *
 * @return Its handle, or 0 when the table is full or the bytes hold no entry
 */
uint32_t gui_accel_create(GuiResources *resources, uint32_t owner_pid, uint32_t instance,
                          uint32_t rva, const uint8_t *bytes, uint32_t size);

/**
 * @brief The table a handle names, if the process may use it, or NULL
 */
const GuiAccelTable *gui_accel_find(const GuiResources *resources, uint32_t handle);

/**
 * @brief The command a message is an accelerator for, as TranslateAcceleratorA reads it
 *
 * A key press (WM_KEYDOWN or WM_SYSKEYDOWN) matches a VIRTKEY entry for its
 * virtual key; a character (WM_CHAR or WM_SYSCHAR) matches any other entry
 * for exactly that character, case included. The entry's SHIFT, CONTROL and
 * ALT must be the modifiers held, all three for a VIRTKEY entry and only ALT
 * for a character. The first entry that matches wins (Q18RES).
 *
 * @return Whether one matched
 */
bool gui_accel_match(const GuiAccelTable *table, uint32_t message, uint32_t wparam,
                     GuiModifiers modifiers, uint16_t *command_out);

/**
 * @brief Free everything a process loaded
 */
uint32_t gui_resources_release_owner(GuiResources *resources, uint32_t owner_pid);

/**
 * @brief How many icons and tables are held, by every process together
 */
uint32_t gui_resources_live(const GuiResources *resources);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_RESOURCE_H_ */
