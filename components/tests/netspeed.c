/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network card's driver that sends and receives as fast as
 * the two of them can (ADR-692): the longest frames all one way, then all the
 * other, then one at a time there and back; first with the machine idle, and
 * then beside a component that never waits. Every frame has to come. How long
 * each part takes is for whoever times the log's lines: a component has no
 * clock.
 */

#include <stddef.h>
#include <stdint.h>

#include "microkit.h"
#include "netkit.h"
#include "netpeer.h"

#define BUSY_CHANNEL 2U
#define ANSWER_MS 5000U
#define LENGTH NET_FRAME_MAX

#define IDLE_FRAMES 20000U
#define IDLE_TRIPS 2000U
/* Fewer beside the busy component: whoever is woken waits for its turn to end. */
#define BUSY_FRAMES 1500U
#define BUSY_TRIPS 50U
#define ALONE_MS 500U

/*
 * How many go before the peer says that it has them all. QEMU keeps what a
 * slow peer has not taken yet, but past 10,000 frames it drops the rest.
 */
#define BATCH 2000U

/* Written by the start list: a page with whether the busy component is to go on, and its work. */
uintptr_t busy_at;

static uint32_t next_number;

static void send(uint32_t copies)
{
    uint8_t *buffer = netkit_buffer();

    if (buffer == NULL) {
        microkit_dbg_puts("no buffer came back\n");
        return;
    }
    /* Its header alone: to fill the rest takes longer than the driver takes to send it. */
    netpeer_make(buffer, NETPEER_FRAME_MIN, copies, next_number++);
    netkit_send(buffer, LENGTH);
}

static uint32_t receive(uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        uint32_t length;
        const uint8_t *frame = netkit_receive(&length, ANSWER_MS);

        if (frame == NULL) {
            return i;
        }
        netkit_done(frame);
    }

    return count;
}

/* Returns how many of them the peer has taken. */
static uint32_t send_all(uint32_t frames)
{
    uint32_t taken = 0;

    while (taken < frames) {
        uint32_t batch = frames - taken < BATCH ? frames - taken : BATCH;

        for (uint32_t i = 1; i < batch; i++) {
            send(0);
        }
        send(1);
        if (receive(1) == 0) {
            break;
        }
        taken += batch;
    }

    return taken;
}

/* What came of a part, and how far the busy component got meanwhile. */
static void say_done(const char *what, uint32_t count)
{
    static uint32_t last;
    const volatile uint32_t *busy = (const volatile uint32_t *) busy_at;
    uint32_t work = busy[1];

    netkit_say(what, count);
    if (busy[0] != 0) {
        netkit_say("work done beside it ", work - last);
    }
    last = work;
}

static void measure(uint32_t frames, uint32_t trips)
{
    say_done("frames sent ", send_all(frames));

    send(frames);
    say_done("frames received ", receive(frames));

    uint32_t back = 0;

    for (uint32_t i = 0; i < trips; i++) {
        send(1);
        back += receive(1);
    }
    say_done("round trips ", back);
}

void init(void)
{
    volatile uint32_t *busy = (volatile uint32_t *) busy_at;
    uint32_t none;

    if (!netkit_open()) {
        return;
    }

    microkit_dbg_puts("the machine idle\n");
    measure(IDLE_FRAMES, IDLE_TRIPS);

    busy[0] = 1;
    microkit_notify(BUSY_CHANNEL);
    microkit_dbg_puts("beside a busy component\n");
    /* Nothing is under way, so this waits its whole time. */
    (void) netkit_receive(&none, ALONE_MS);
    say_done("milliseconds with nothing to do ", ALONE_MS);
    measure(BUSY_FRAMES, BUSY_TRIPS);
    busy[0] = 0;

    netkit_say("errors ", netkit_info->tx_errors);
    netkit_say("card resets ", netkit_info->restarts);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
