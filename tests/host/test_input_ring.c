/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "input_ring.h"

static InputRing ring;

static InputEvent key(uint16_t usage)
{
    InputEvent event = {0};

    event.type = InputKey;
    event.u.key.usage = usage;
    event.u.key.pressed = 1;

    return event;
}

static void test_fifo(void)
{
    InputEvent out;

    input_ring_init(&ring);

    host_expect("an empty ring gives nothing", !input_ring_pop(&ring, &out));

    InputEvent a = key(0x04);
    InputEvent b = key(0x05);
    InputEvent move = {0};
    move.type = InputPointerMove;
    move.u.move.dx = -3;
    move.u.move.dy = 7;

    host_expect("first pushed", input_ring_push(&ring, &a));
    host_expect("second pushed", input_ring_push(&ring, &b));
    host_expect("third pushed", input_ring_push(&ring, &move));
    host_expect_u32("three waiting", (uint32_t) input_ring_count(&ring), 3);

    host_expect("the first out", input_ring_pop(&ring, &out) && out.u.key.usage == 0x04);
    host_expect("then the second", input_ring_pop(&ring, &out) && out.u.key.usage == 0x05);
    host_expect("then the move, whole", input_ring_pop(&ring, &out) &&
                                            out.type == InputPointerMove && out.u.move.dx == -3 &&
                                            out.u.move.dy == 7);
    host_expect("empty again", !input_ring_pop(&ring, &out));
}

static void test_overflow_drops_newest(void)
{
    InputEvent out;

    input_ring_init(&ring);

    for (uint32_t i = 0; i < INPUT_RING_CAPACITY; i++) {
        InputEvent event = key((uint16_t) i);
        input_ring_push(&ring, &event);
    }

    InputEvent late = key(0xFFFF);
    host_expect("a full ring refuses", !input_ring_push(&ring, &late));
    host_expect("and refuses again", !input_ring_push(&ring, &late));

    const InputRingStats *stats = input_ring_stats(&ring);
    host_expect_u32("two dropped", stats->dropped, 2);
    host_expect_u32("the pushed ones counted", stats->pushed, INPUT_RING_CAPACITY);
    host_expect_u32("high water at capacity", stats->high_water, INPUT_RING_CAPACITY);

    /* What was already queued is kept: the oldest comes out first, intact. */
    host_expect("the oldest kept", input_ring_pop(&ring, &out) && out.u.key.usage == 0);

    uint32_t last = 0;
    while (input_ring_pop(&ring, &out)) {
        last = out.u.key.usage;
    }
    host_expect_u32("the newest queued is the last out", last, INPUT_RING_CAPACITY - 1);
    host_expect_u32("every queued one popped", stats->popped, INPUT_RING_CAPACITY);
}

static void test_wrap(void)
{
    InputEvent out;
    bool in_order = true;

    input_ring_init(&ring);

    /* Three and a half laps, never more than five waiting. */
    uint16_t next_in = 0;
    uint16_t next_out = 0;
    while (next_in < INPUT_RING_CAPACITY * 3 + INPUT_RING_CAPACITY / 2) {
        for (uint32_t i = 0; i < 5; i++) {
            InputEvent event = key(next_in++);
            input_ring_push(&ring, &event);
        }
        for (uint32_t i = 0; i < 5; i++) {
            if (!input_ring_pop(&ring, &out) || out.u.key.usage != next_out++) {
                in_order = false;
            }
        }
    }

    host_expect("order kept across the wrap", in_order);
    host_expect_u32("nothing dropped", input_ring_stats(&ring)->dropped, 0);
    host_expect_u32("high water five", input_ring_stats(&ring)->high_water, 5);
}

void test_input_ring(void)
{
    test_fifo();
    test_overflow_drops_newest();
    test_wrap();
}
