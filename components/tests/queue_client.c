/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The queue's client: it asks the server how many entries its rings hold,
 * then sends fifty requests, never more at once than the response ring can
 * take, notifying the server only when the server asked, and counts the
 * answers as they come: in order, and each what the server should answer.
 * What it found is left in the shared region for the test to read.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "os/sddf.h"
#include "ring.h"
#include "test_print.h"

#define SERVER 0
#define SERVER_CALLS 1
#define VALUE_OFFSET 7U

uintptr_t queues_at;

static uint32_t sent;

static Queues *queues(void)
{
    return (Queues *) queues_at;
}

static void send(void)
{
    Queues *shared = queues();
    bool added = false;

    while (sent < QUEUE_REQUESTS && sent - shared->answered < shared->responses.capacity) {
        RingEntry request = {sent, sent + VALUE_OFFSET};

        if (!ring_add(&shared->requests, request)) {
            break;
        }
        sent++;
        added = true;
    }

    if (added && ring_take_signal_request(&shared->requests)) {
        shared->client_notifications++;
        microkit_notify(SERVER);
    }
}

static void receive(void)
{
    Queues *shared = queues();
    RingEntry response;

    for (;;) {
        while (ring_take(&shared->responses, &response)) {
            if (response.id != shared->answered) {
                shared->out_of_order++;
            }
            if (response.value != queue_answer(response.id + VALUE_OFFSET)) {
                shared->wrong++;
            }
            shared->answered++;
        }
        ring_request_signal(&shared->responses);
        if (ring_empty(&shared->responses)) {
            break;
        }
    }
}

void init(void)
{
    microkit_msginfo reply =
        microkit_ppcall(SERVER_CALLS, microkit_msginfo_new(QUEUE_LABEL_CAPACITY, 0));

    if (microkit_msginfo_get_label(reply) != QUEUE_LABEL_CAPACITY ||
        sddf_get_mr(0) != queues()->requests.capacity) {
        microkit_dbg_puts("the server gave another capacity\n");
        return;
    }

    microkit_dbg_puts("the server's rings hold ");
    test_print_number((unsigned int) sddf_get_mr(0));
    microkit_dbg_puts(" entries\n");

    ring_request_signal(&queues()->responses);
    send();
}

void notified(microkit_channel ch)
{
    if (ch != SERVER) {
        return;
    }

    receive();
    send();
    if (queues()->answered == QUEUE_REQUESTS) {
        test_print_number(QUEUE_REQUESTS);
        microkit_dbg_puts(" requests answered\n");
    }
}
