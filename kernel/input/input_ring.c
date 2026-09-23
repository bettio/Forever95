/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "input_ring.h"

#include "libk.h"

void input_ring_init(InputRing *ring)
{
    memset(ring, 0, sizeof(*ring));
}

bool input_ring_push(InputRing *ring, const InputEvent *event)
{
    if (ring->len == INPUT_RING_CAPACITY) {
        ring->stats.dropped++;
        return false;
    }

    ring->events[(ring->head + ring->len) % INPUT_RING_CAPACITY] = *event;
    ring->len++;
    ring->stats.pushed++;

    if (ring->len > ring->stats.high_water) {
        ring->stats.high_water = ring->len;
    }

    return true;
}

bool input_ring_pop(InputRing *ring, InputEvent *out)
{
    if (ring->len == 0) {
        return false;
    }

    *out = ring->events[ring->head];
    ring->head = (ring->head + 1) % INPUT_RING_CAPACITY;
    ring->len--;
    ring->stats.popped++;

    return true;
}

size_t input_ring_count(const InputRing *ring)
{
    return ring->len;
}

const InputRingStats *input_ring_stats(const InputRing *ring)
{
    return &ring->stats;
}
