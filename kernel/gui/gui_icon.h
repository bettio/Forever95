/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_ICON_H_
#define _GUI_ICON_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "object_pool.h"

/*
 * Icons and cursors as objects (ADR-149). An HICON and an HCURSOR are the
 * same kind of thing on Windows 95, an icon whose fIcon says which; GetIconInfo
 * answers either. The system's own are nobody's and never go: its six icons,
 * IDI_APPLICATION and its neighbours, have fixed handles from 0x1580, and its
 * cursors from 0x1500, in LoadCursorA's order. A program's are its process's
 * and go at its end, or when it destroys one.
 *
 * Handles of a program's are shaped like the created GDI objects':
 *
 *   bits 31..16  the slot's generation
 *   bits 15..0   0x1600 + 4 * slot + 3, or past slot 63 0x1900 + 4 * (slot - 64) + 3
 *
 * clear of windows, DCs, GDI objects, accelerator tables (0x1700) and deferred
 * placements (0x1800): the first 64 slots keep the values they had before
 * there were more (ADR-214). Windows 95's own values were not copied.
 *
 * What a picture holds is the window system's to keep; this table only says
 * which object a handle names, whose it is, and where it came from.
 */
#define GUI_ICON_CAPACITY 256U

#define GUI_OBJECT_ICON 6U

/* LoadIconA's IDI_ numbers for the system's icons. */
#define GUI_IDI_FIRST 32512U
#define GUI_IDI_COUNT 6U

/* LoadCursorA's IDC_ numbers. */
#define GUI_IDC_ARROW 32512U
#define GUI_IDC_SIZENWSE 32642U
#define GUI_IDC_HELP 32651U

typedef struct GuiIcon
{
    uint32_t handle;
    /* A cursor, whose fIcon is FALSE and whose hot spot is its own. */
    bool cursor;
    /*
     * LoadIconA's and LoadCursorA's, and LR_SHARED's: one object per
     * resource and size, which the same load answers again (Q37ICON shared)
     * and which DestroyIcon leaves alone.
     */
    bool shared;
    /*
     * Where it was loaded from: a module and its group resource, or a
     * system icon's IDI_ number with no module. Zero for one a program made.
     * CopyImage's LR_COPYFROMRESOURCE loads from there again.
     */
    uint32_t instance;
    uint32_t resource;
    /* The size and depth a load asked for, which a shared load must match. */
    uint32_t width;
    uint32_t height;
    bool mono;
} GuiIcon;

typedef struct GuiIcons
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_ICON_CAPACITY];
    GuiIcon icons[GUI_ICON_CAPACITY];
} GuiIcons;

void gui_icons_init(GuiIcons *icons);

/**
 * @brief A system icon's handle, by its IDI_ number, or 0
 */
uint32_t gui_icon_system(uint32_t id);

/**
 * @brief A system cursor's handle, by its IDC_ number, or 0
 *
 * IDC_SIZE and IDC_ICON have none: Windows 95 answers NULL for them
 * (Q37ICON system).
 */
uint32_t gui_cursor_system(uint32_t id);

/**
 * @brief Which system picture a handle is: an icon's gfx_icon_id_t, or a
 * cursor's gfx_cursor_id_t
 *
 * @return false for a handle that is not one of the system's
 */
bool gui_icon_system_index(uint32_t handle, bool *cursor_out, uint32_t *index_out);

/**
 * @brief A shared object a process loaded as @p key says, or NULL
 *
 * The key's cursor, instance, resource, width, height and mono must all
 * match.
 */
const GuiIcon *gui_icon_find_shared(const GuiIcons *icons, uint32_t owner_pid, const GuiIcon *key);

/**
 * @brief A new object of a process's, its handle set, or NULL when the table
 * is full
 */
GuiIcon *gui_icon_create(GuiIcons *icons, uint32_t owner_pid, uint32_t *slot_out);

/**
 * @brief The live object a handle names, whoever holds it, or NULL
 */
GuiIcon *gui_icon_find(GuiIcons *icons, uint32_t handle, uint32_t *slot_out);

/**
 * @brief Whether a handle is shaped as a program's icon whose object is gone
 *
 * Windows 95 answers TRUE when the same icon is destroyed twice (Q37ICON
 * destroy, second=1).
 */
bool gui_icon_was(const GuiIcons *icons, uint32_t handle);

/**
 * @brief Free an object
 *
 * @return false when the handle names no live one
 */
bool gui_icon_free(GuiIcons *icons, uint32_t handle);

/**
 * @brief How many objects a process holds
 */
uint32_t gui_icon_owned(const GuiIcons *icons, uint32_t owner_pid);

/**
 * @brief Free every object a process holds, each passed to @p release first
 * with its slot
 *
 * @return How many were freed
 */
uint32_t gui_icons_release_owner(GuiIcons *icons, uint32_t owner_pid,
                                 void (*release)(uint32_t slot, void *context), void *context);

/**
 * @brief How many objects are held, by every process together
 */
uint32_t gui_icons_live(const GuiIcons *icons);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_ICON_H_ */
