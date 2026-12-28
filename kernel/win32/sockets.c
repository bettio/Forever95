/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "sockets.h"

#include "net_client.h"
#include "physmap.h"
#include "scheduler.h"
#include "socket_pending.h"
#include "socket_watch.h"
#include "thread.h"

static PhysAllocator *memory;

void *sockets_take_page(void)
{
    PhysRange page;

    if (phys_allocate_aligned_range(memory, SOCKET_PAGE_SIZE, PHYS_FRAME_SIZE, &page) != PhysOk) {
        return NULL;
    }

    return phys_to_virt(page.base);
}

void sockets_give_page(void *page)
{
    PhysRange range = {virt_to_phys_kernel_direct(page), SOCKET_PAGE_SIZE};

    (void) phys_release_range(memory, range);
}

static const SocketPages pages = {sockets_take_page, sockets_give_page};
static SocketTable table = {.pages = &pages};

/* Those the network process has not been asked to close yet, for want of room. */
static Socket *closing;

/* The threads that wait for several sockets, or for the network itself. */
static WaitQueue watching;

static void wake_all(WaitQueue *queue)
{
    Thread *thread;

    while ((thread = wait_queue_pop(queue)) != NULL) {
        scheduler_wake(thread, 0);
    }
}

static void tell_changed(Socket *socket)
{
    wake_all(&socket->changed);
    if (socket->watched) {
        socket->watched = false;
        wake_all(&watching);
    }
    socket_watch_look(socket);
    socket_pending_look(socket);
}

void sockets_use(PhysAllocator *allocator)
{
    memory = allocator;
}

Socket *socket_new(void)
{
    return socket_table_take(&table);
}

void socket_made(Socket *socket, uint32_t number)
{
    socket->number = number;
}

void socket_drop(Socket *socket)
{
    if (socket->number == 0) {
        socket_table_give(&table, socket);
        return;
    }
    socket->next_closing = closing;
    closing = socket;
    sockets_close_left();
}

void socket_hold(Socket *socket)
{
    socket->handles++;
}

void socket_release(Socket *socket)
{
    tell_changed(socket);
    if (--socket->handles == 0) {
        socket_drop(socket);
    }
}

void socket_abandoned(Socket *socket)
{
    socket->cut = socket->handles == 1U;
}

Socket *sockets_find(uint32_t owner)
{
    return socket_table_find(&table, owner);
}

void sockets_told(uint32_t owner, const NetReport *report)
{
    Socket *socket = socket_table_find(&table, owner);

    if (socket == NULL) {
        return;
    }

    uint32_t before = socket->known.state;

    /* Nobody is woken to find what was so before: those who wait would lose their turn. */
    if (net_link_learn(&socket->known, report) && socket->known.state != before) {
        tell_changed(socket);
    }
}

void sockets_network_changed(void)
{
    wake_all(&watching);
}

void sockets_wait(Socket *socket, uint32_t ticks)
{
    (void) thread_wait_for_network(socket != NULL ? &socket->changed : &watching, 0, ticks);
}

void sockets_answered_nobody(uint32_t owner, const NetAnswer *answer)
{
    Socket *socket = socket_table_find(&table, owner);

    if (socket == NULL) {
        return;
    }
    if (answer->error == 0) {
        socket_made(socket, answer->results[0]);
    }
    socket_drop(socket);
}

void sockets_close_left(void)
{
    while (closing != NULL && net_client_close(closing->number, closing->cut)) {
        Socket *asked = closing;

        closing = asked->next_closing;
        socket_table_give(&table, asked);
    }
}

void sockets_server_ended(void)
{
    uint32_t owner = 0;
    Socket *socket;

    closing = NULL;
    socket_pending_unasked();
    while ((socket = socket_table_next(&table, owner)) != NULL) {
        owner = socket->owner;
        if (socket->handles == 0) {
            socket_table_give(&table, socket);
            continue;
        }
        socket->number = 0;
        socket->dead = true;
        socket->known = (NetReport) {.stamp = 1,
                                     .state = NET_STATE_FAILED | NET_STATE_ENDED |
                                              NET_STATE_READABLE | NET_STATE_WRITABLE,
                                     .error = NET_ERROR_DOWN};
        tell_changed(socket);
    }
    sockets_network_changed();
}

Socket *sockets_after(uint32_t owner)
{
    return socket_table_next(&table, owner);
}

uint32_t sockets_live(void)
{
    return table.live;
}
