/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The queue's server: it answers every request on the request ring with a
 * response on the response ring, in a region it shares with the client, and
 * notifies the client only when the client asked. A protected call tells the
 * client how many entries its rings hold.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "os/sddf.h"
#include "ring.h"

#define CLIENT 0
#define CLIENT_CALLS 1

/* Where the queues' region is, written by the start list. */
uintptr_t queues_at;

static Queues *queues(void)
{
    return (Queues *) queues_at;
}

void init(void)
{
    Queues *shared = queues();

    shared->requests.capacity = RING_CAPACITY;
    shared->responses.capacity = RING_CAPACITY;
    ring_request_signal(&shared->requests);
}

/* Takes until the ring stays empty after asking to be told of more. */
static void serve(void)
{
    Queues *shared = queues();
    bool answered = false;
    RingEntry request;

    for (;;) {
        while (ring_take(&shared->requests, &request)) {
            RingEntry response = {request.id, queue_answer(request.value)};

            ring_add(&shared->responses, response);
            answered = true;
        }
        ring_request_signal(&shared->requests);
        if (ring_empty(&shared->requests)) {
            break;
        }
    }

    if (answered && ring_take_signal_request(&shared->responses)) {
        shared->server_notifications++;
        microkit_notify(CLIENT);
    }
}

void notified(microkit_channel ch)
{
    if (ch == CLIENT) {
        serve();
    }
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    if (ch != CLIENT_CALLS || microkit_msginfo_get_label(msginfo) != QUEUE_LABEL_CAPACITY) {
        return microkit_msginfo_new(0, 0);
    }

    sddf_set_mr(0, queues()->requests.capacity);

    return microkit_msginfo_new(QUEUE_LABEL_CAPACITY, 1);
}
