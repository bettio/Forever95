/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "tls.h"

static uint32_t bit_of(uint32_t slot)
{
    return 1U << (slot % 32);
}

bool tls_alloc(TlsSlots *slots, uint32_t *slot_out)
{
    for (uint32_t slot = 0; slot < THREAD_TLS_SLOTS; slot++) {
        if ((slots->used[slot / 32] & bit_of(slot)) != 0) {
            continue;
        }

        slots->used[slot / 32] |= bit_of(slot);
        *slot_out = slot;

        return true;
    }

    return false;
}

bool tls_allocated(const TlsSlots *slots, uint32_t slot)
{
    return slot < THREAD_TLS_SLOTS && (slots->used[slot / 32] & bit_of(slot)) != 0;
}

bool tls_free(TlsSlots *slots, uint32_t slot)
{
    if (!tls_allocated(slots, slot)) {
        return false;
    }

    slots->used[slot / 32] &= ~bit_of(slot);

    return true;
}
