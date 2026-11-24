/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_icon.h"

#include <stddef.h>

#define ICON_BASE 0x1600U
#define ICON_SECOND_BASE 0x1900U
#define ICON_FIRST_BAND 64U
#define SYSTEM_ICON_BASE 0x1580U
#define SYSTEM_CURSOR_BASE 0x1500U
#define HANDLE_TAG 3U
#define INDEX_SHIFT 2U
#define GENERATION_SHIFT 16U
#define LOW_MASK 0xFFFFU

_Static_assert(ICON_BASE + 4U * ICON_FIRST_BAND <= 0x1700U, "the first band ends below 0x1700");
_Static_assert(ICON_SECOND_BASE + 4U * (GUI_ICON_CAPACITY - ICON_FIRST_BAND) <= 0x2000U,
               "the second band ends below the menus");

/*
 * LoadCursorA's IDC_ numbers in the order their handles have always had,
 * IDC_SIZE and IDC_ICON keeping their places though they name nothing, and
 * IDC_HELP after them. 0 marks a place with no cursor.
 */
static const uint32_t system_cursor_ids[] = {
    32512U, 32513U, 32514U, 32515U, 32516U, 0U,     0U,     32642U,
    32643U, 32644U, 32645U, 32646U, 32648U, 32650U, 32651U,
};

/* Each place's gfx_cursor_id_t: the places past IDC_ICON's are two lower. */
static uint32_t cursor_picture(uint32_t place)
{
    return place < 5U ? place : place - 2U;
}

#define SYSTEM_CURSORS (sizeof(system_cursor_ids) / sizeof(system_cursor_ids[0]))

static uint32_t handle_of(ObjectPoolRef ref)
{
    return (ref.generation << GENERATION_SHIFT) |
           (ref.index < ICON_FIRST_BAND
                ? ICON_BASE + (ref.index << INDEX_SHIFT) + HANDLE_TAG
                : ICON_SECOND_BASE + ((ref.index - ICON_FIRST_BAND) << INDEX_SHIFT) + HANDLE_TAG);
}

static bool ref_of(uint32_t handle, ObjectPoolRef *ref)
{
    uint32_t low = handle & LOW_MASK;

    if ((low & ((1U << INDEX_SHIFT) - 1)) != HANDLE_TAG) {
        return false;
    }
    if (low >= ICON_BASE && low < ICON_BASE + (ICON_FIRST_BAND << INDEX_SHIFT)) {
        ref->index = (low - ICON_BASE) >> INDEX_SHIFT;
    } else if (low >= ICON_SECOND_BASE &&
               low < ICON_SECOND_BASE + ((GUI_ICON_CAPACITY - ICON_FIRST_BAND) << INDEX_SHIFT)) {
        ref->index = ICON_FIRST_BAND + ((low - ICON_SECOND_BASE) >> INDEX_SHIFT);
    } else {
        return false;
    }
    ref->generation = handle >> GENERATION_SHIFT;

    return true;
}

void gui_icons_init(GuiIcons *icons)
{
    object_pool_init(&icons->pool, icons->slots, icons->icons, sizeof(GuiIcon), GUI_ICON_CAPACITY);
}

uint32_t gui_icon_system(uint32_t id)
{
    if (id < GUI_IDI_FIRST || id >= GUI_IDI_FIRST + GUI_IDI_COUNT) {
        return 0;
    }

    return SYSTEM_ICON_BASE + 4U * (id - GUI_IDI_FIRST);
}

uint32_t gui_cursor_system(uint32_t id)
{
    for (uint32_t place = 0; place < SYSTEM_CURSORS; place++) {
        if (id != 0 && system_cursor_ids[place] == id) {
            return SYSTEM_CURSOR_BASE + 4U * place;
        }
    }

    return 0;
}

bool gui_icon_system_index(uint32_t handle, bool *cursor_out, uint32_t *index_out)
{
    if (handle >= SYSTEM_ICON_BASE && handle < SYSTEM_ICON_BASE + 4U * GUI_IDI_COUNT &&
        (handle & 3U) == 0) {
        *cursor_out = false;
        *index_out = (handle - SYSTEM_ICON_BASE) / 4U;
        return true;
    }
    if (handle >= SYSTEM_CURSOR_BASE && handle < SYSTEM_CURSOR_BASE + 4U * SYSTEM_CURSORS &&
        (handle & 3U) == 0 && system_cursor_ids[(handle - SYSTEM_CURSOR_BASE) / 4U] != 0) {
        *cursor_out = true;
        *index_out = cursor_picture((handle - SYSTEM_CURSOR_BASE) / 4U);
        return true;
    }

    return false;
}

const GuiIcon *gui_icon_find_shared(const GuiIcons *icons, uint32_t owner_pid, const GuiIcon *key)
{
    for (uint32_t index = 0; index < GUI_ICON_CAPACITY; index++) {
        const ObjectPoolSlot *slot = &icons->slots[index];
        const GuiIcon *icon = &icons->icons[index];

        if (slot->used && slot->owner == owner_pid && icon->shared && icon->cursor == key->cursor &&
            icon->instance == key->instance && icon->resource == key->resource &&
            icon->width == key->width && icon->height == key->height && icon->mono == key->mono) {
            return icon;
        }
    }

    return NULL;
}

GuiIcon *gui_icon_create(GuiIcons *icons, uint32_t owner_pid, uint32_t *slot_out)
{
    ObjectPoolRef ref;
    GuiIcon *icon = object_pool_alloc(&icons->pool, GUI_OBJECT_ICON, owner_pid, &ref);

    if (icon == NULL) {
        return NULL;
    }

    icon->handle = handle_of(ref);
    *slot_out = ref.index;

    return icon;
}

GuiIcon *gui_icon_find(GuiIcons *icons, uint32_t handle, uint32_t *slot_out)
{
    ObjectPoolRef ref;

    if (!ref_of(handle, &ref)) {
        return NULL;
    }

    GuiIcon *icon = object_pool_find(&icons->pool, ref, GUI_OBJECT_ICON, OBJECT_POOL_ANY);

    if (icon != NULL && slot_out != NULL) {
        *slot_out = ref.index;
    }

    return icon;
}

bool gui_icon_was(const GuiIcons *icons, uint32_t handle)
{
    ObjectPoolRef ref;

    return ref_of(handle, &ref) &&
           object_pool_find(&icons->pool, ref, GUI_OBJECT_ICON, OBJECT_POOL_ANY) == NULL;
}

bool gui_icon_free(GuiIcons *icons, uint32_t handle)
{
    ObjectPoolRef ref;

    return ref_of(handle, &ref) && object_pool_free(&icons->pool, ref);
}

uint32_t gui_icon_owned(const GuiIcons *icons, uint32_t owner_pid)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < GUI_ICON_CAPACITY; index++) {
        const ObjectPoolSlot *slot = &icons->slots[index];

        if (slot->used && slot->owner == owner_pid) {
            count++;
        }
    }

    return count;
}

typedef struct ReleaseContext
{
    GuiIcons *icons;
    void (*release)(uint32_t slot, void *context);
    void *context;
} ReleaseContext;

static void release_one(void *object, void *context)
{
    const ReleaseContext *releasing = context;

    if (releasing->release != NULL) {
        releasing->release((uint32_t) ((GuiIcon *) object - releasing->icons->icons),
                           releasing->context);
    }
}

uint32_t gui_icons_release_owner(GuiIcons *icons, uint32_t owner_pid,
                                 void (*release)(uint32_t slot, void *context), void *context)
{
    ReleaseContext releasing = {icons, release, context};

    return object_pool_release_owner(&icons->pool, owner_pid, release_one, &releasing);
}

uint32_t gui_icons_live(const GuiIcons *icons)
{
    return object_pool_live(&icons->pool);
}
