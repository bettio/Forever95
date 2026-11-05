/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "process.h"
#include "user32_internal.h"

/*
 * What an owner-drawn control or menu item asks its owner. Each structure
 * travels on the program's stack, lParam pointing at it, and what the owner
 * wrote into it is read back from there (ADR-152). Windows 95 leaves some
 * fields as they happened to be: a fixed box's WM_MEASUREITEM item and
 * value, an owner-drawn button's or static's item. Here they are 0.
 */

bool user32_measure_item(const GuiCall *call, uint32_t owner, uint32_t id, MEASUREITEMSTRUCT *item)
{
    uint32_t address = 0;

    if (owner == 0 ||
        !user32_send_with(call, owner, WM_MEASUREITEM, id, item, sizeof(*item), &address, NULL)) {
        return false;
    }

    return process_copy_in(item, (const void *) (uintptr_t) address, sizeof(*item));
}

void user32_draw_item(const GuiCall *call, uint32_t owner, const DRAWITEMSTRUCT *item)
{
    if (owner != 0) {
        (void) user32_send_with(call, owner, WM_DRAWITEM, item->CtlID, item, sizeof(*item), NULL,
                                NULL);
    }
}

int32_t user32_compare_items(const GuiCall *call, uint32_t owner, const COMPAREITEMSTRUCT *item)
{
    uint32_t answer = 0;

    if (owner != 0) {
        (void) user32_send_with(call, owner, WM_COMPAREITEM, item->CtlID, item, sizeof(*item), NULL,
                                &answer);
    }

    return (int32_t) answer;
}

void user32_delete_item(const GuiCall *call, uint32_t owner, const DELETEITEMSTRUCT *item)
{
    if (owner != 0) {
        (void) user32_send_with(call, owner, WM_DELETEITEM, item->CtlID, item, sizeof(*item), NULL,
                                NULL);
    }
}
