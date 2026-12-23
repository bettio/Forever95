/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * The kernel's sockets (ADR-703): records in pages that come as they are
 * needed and go once they are empty, no number that ever names another one,
 * and memory that runs out at each step.
 */

#include "host_test.h"

#include <stdlib.h>
#include <string.h>

#include "socket_table.h"

#define MANY 1000U

static uint32_t pages_out;
/* How many more may be taken. */
static uint32_t pages_left;

static void *take_page(void)
{
    if (pages_left == 0) {
        return NULL;
    }
    pages_left--;
    pages_out++;

    void *page = malloc(SOCKET_PAGE_SIZE);

    memset(page, 0xEE, SOCKET_PAGE_SIZE);

    return page;
}

static void give_page(void *page)
{
    pages_out--;
    free(page);
}

static const SocketPages pages = {take_page, give_page};
static SocketTable table;
static Socket *sockets[MANY];

static void start(uint32_t left)
{
    memset(&table, 0, sizeof(table));
    table.pages = &pages;
    pages_out = 0;
    pages_left = left;
}

static void check_one(void)
{
    start(100);
    host_expect("nothing to find at first", socket_table_find(&table, 0x10000U) == NULL &&
                                                socket_table_next(&table, 0) == NULL);

    Socket *socket = socket_table_take(&table);
    uint32_t owner = socket->owner;

    host_expect("a number", owner != 0);
    host_expect("and nothing else", socket->number == 0 && socket->handles == 0 && !socket->dead &&
                                        socket->known.stamp == 0 && socket->changed.head == NULL &&
                                        socket->next_closing == NULL);
    host_expect("found by it", socket_table_find(&table, owner) == socket);
    host_expect("not by another", socket_table_find(&table, owner + 1U) == NULL &&
                                      socket_table_find(&table, owner + 0x10000U) == NULL &&
                                      socket_table_find(&table, 0) == NULL &&
                                      socket_table_find(&table, 0xFFFFFFFFU) == NULL);
    socket->number = 7;
    socket_table_give(&table, socket);
    host_expect("not found once it is gone", socket_table_find(&table, owner) == NULL);
    host_expect_u32("every page is back", pages_out, 0);

    socket = socket_table_take(&table);
    host_expect("the next in its place has another", socket->owner != owner);
    host_expect("and nothing of its", socket->number == 0);
    host_expect("which the old one does not name", socket_table_find(&table, owner) == NULL);
    socket_table_give(&table, socket);
}

static void check_many(void)
{
    bool right = true;
    uint32_t seen = 0;

    start(1000);
    for (uint32_t i = 0; i < MANY; i++) {
        sockets[i] = socket_table_take(&table);
        sockets[i]->number = i;
    }
    for (uint32_t i = 0; i < MANY; i++) {
        right = socket_table_find(&table, sockets[i]->owner) == sockets[i] &&
                sockets[i]->number == i && right;
    }
    host_expect("each keeps its own", right);
    host_expect_u32("all counted", table.live, MANY);
    for (Socket *at = socket_table_next(&table, 0); at != NULL;
         at = socket_table_next(&table, at->owner)) {
        seen++;
    }
    host_expect_u32("each comes by once", seen, MANY);

    uint32_t full = pages_out;

    /* All but every hundredth: some pages are left with one, others with none. */
    for (uint32_t i = 0; i < MANY; i++) {
        if (i % 100U != 0) {
            socket_table_give(&table, sockets[i]);
        }
    }
    host_expect("empty pages went back", pages_out < full && pages_out > 1U);
    seen = 0;
    for (Socket *at = socket_table_next(&table, 0); at != NULL;
         at = socket_table_next(&table, at->owner)) {
        right = at->number % 100U == 0 && right;
        seen++;
    }
    host_expect("the others are there still", right && seen == MANY / 100U);

    uint32_t before = pages_out;

    sockets[1] = socket_table_take(&table);
    host_expect_u32("a new one goes where there is a page", pages_out, before);
    socket_table_give(&table, sockets[1]);

    /* As when the network process ends: each may go as it comes by. */
    uint32_t owner = 0;
    Socket *at;

    while ((at = socket_table_next(&table, owner)) != NULL) {
        owner = at->owner;
        socket_table_give(&table, at);
    }
    host_expect("and all can go one after the other", table.live == 0 && pages_out == 0);
}

/* A place taken again and again, past the end of the count. */
static void check_numbers(void)
{
    bool right = true;
    uint32_t before = 0;

    start(1000000);
    for (uint32_t i = 0; i < 0x10002U; i++) {
        Socket *socket = socket_table_take(&table);

        right = socket->owner != 0 && socket->owner != before && right;
        before = socket->owner;
        socket_table_give(&table, socket);
    }
    host_expect("never 0, never the one before", right);
}

static void check_no_memory(void)
{
    start(0);
    host_expect("no page at all", socket_table_take(&table) == NULL && pages_out == 0);
    start(1);
    host_expect("none for the first", socket_table_take(&table) == NULL);
    host_expect_u32("and nothing kept for it", pages_out, 0);

    start(2);

    uint32_t taken = 0;

    while (taken < MANY && (sockets[taken] = socket_table_take(&table)) != NULL) {
        taken++;
    }
    host_expect("a page full, and no more", taken > 10U && taken < MANY && pages_out == 2U);

    uint32_t gone = sockets[3]->owner;

    sockets[3]->number = 9;
    socket_table_give(&table, sockets[3]);
    sockets[3] = socket_table_take(&table);
    host_expect("but where one went",
                sockets[3] != NULL && sockets[3]->owner != gone && sockets[3]->number == 0);
    for (uint32_t i = 0; i < taken; i++) {
        socket_table_give(&table, sockets[i]);
    }
    host_expect_u32("all back", pages_out, 0);
}

void test_socket_table(void)
{
    check_one();
    check_many();
    check_numbers();
    check_no_memory();
}
