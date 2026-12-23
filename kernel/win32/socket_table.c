/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "socket_table.h"

#include "libk.h"

#define PER_PAGE ((uint32_t) (SOCKET_PAGE_SIZE / sizeof(Socket)))
#define PAGES_MAX ((uint32_t) (SOCKET_PAGE_SIZE / sizeof(Socket *)))

/* An owner's number: its place, and above it the count that tells it from those before it there. */
#define OWNER_COUNT_SHIFT 16U
#define OWNER_PLACE_MASK 0xFFFFU
#define OWNER_COUNT_MAX 0xFFFFU

_Static_assert(sizeof(Socket) * 0x40U <= SOCKET_PAGE_SIZE || sizeof(void *) != 4U,
               "sixty-four sockets fit a page");

static void *take_page(const SocketTable *table)
{
    void *page = table->pages->take();

    if (page != NULL) {
        memset(page, 0, SOCKET_PAGE_SIZE);
    }

    return page;
}

static bool is_empty(const Socket *page)
{
    for (uint32_t i = 0; i < PER_PAGE; i++) {
        if (page[i].owner != 0) {
            return false;
        }
    }

    return true;
}

/* The socket at a place, taken or not, or NULL where there is no page. */
static Socket *at(const SocketTable *table, uint32_t place)
{
    uint32_t page = place / PER_PAGE;

    if (table->directory == NULL || page >= PAGES_MAX || table->directory[page] == NULL) {
        return NULL;
    }

    return &table->directory[page][place % PER_PAGE];
}

/* A free place in the pages there are, or else in a new one; false when there is none. */
static bool find_free(const SocketTable *table, uint32_t *place)
{
    uint32_t new_page = PAGES_MAX;

    for (uint32_t page = 0; page < PAGES_MAX; page++) {
        const Socket *sockets = table->directory[page];

        if (sockets == NULL) {
            new_page = page < new_page ? page : new_page;
            continue;
        }
        for (uint32_t i = 0; i < PER_PAGE; i++) {
            if (sockets[i].owner == 0) {
                *place = page * PER_PAGE + i;
                return true;
            }
        }
    }
    *place = new_page * PER_PAGE;
    if (new_page == PAGES_MAX || *place + PER_PAGE > OWNER_PLACE_MASK + 1U) {
        return false;
    }
    table->directory[new_page] = take_page(table);

    return table->directory[new_page] != NULL;
}

static void give_directory(SocketTable *table)
{
    if (table->live == 0 && table->directory != NULL) {
        table->pages->give(table->directory);
        table->directory = NULL;
    }
}

Socket *socket_table_take(SocketTable *table)
{
    uint32_t place;

    if (table->directory == NULL) {
        table->directory = take_page(table);
        if (table->directory == NULL) {
            return NULL;
        }
    }
    if (!find_free(table, &place)) {
        give_directory(table);
        return NULL;
    }

    Socket *socket = at(table, place);

    table->taken = table->taken % OWNER_COUNT_MAX + 1U;
    table->live++;
    memset(socket, 0, sizeof(*socket));
    socket->owner = table->taken << OWNER_COUNT_SHIFT | place;

    return socket;
}

Socket *socket_table_find(const SocketTable *table, uint32_t owner)
{
    Socket *socket = owner != 0 ? at(table, owner & OWNER_PLACE_MASK) : NULL;

    return socket != NULL && socket->owner == owner ? socket : NULL;
}

void socket_table_give(SocketTable *table, Socket *socket)
{
    uint32_t page = (socket->owner & OWNER_PLACE_MASK) / PER_PAGE;

    socket->owner = 0;
    table->live--;
    if (is_empty(table->directory[page])) {
        table->pages->give(table->directory[page]);
        table->directory[page] = NULL;
    }
    give_directory(table);
}

Socket *socket_table_next(const SocketTable *table, uint32_t after)
{
    uint32_t place = after != 0 ? (after & OWNER_PLACE_MASK) + 1U : 0;

    while (place / PER_PAGE < PAGES_MAX) {
        Socket *socket = at(table, place);

        if (socket != NULL && socket->owner != 0) {
            return socket;
        }
        place = socket != NULL ? place + 1U : (place / PER_PAGE + 1U) * PER_PAGE;
    }

    return NULL;
}
