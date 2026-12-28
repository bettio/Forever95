/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SOCKET_TABLE_H_
#define _SOCKET_TABLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_call.h"
#include "forever95/net_protocol.h"
#include "wait_queue.h"

/*
 * The sockets the kernel has made for programs (ADR-703), each a record that
 * the handles to it name. There are as many as there is memory for: they are
 * kept in pages, taken as they are needed and given back once they are empty.
 *
 * The network process knows one by its owner's number, a place here and how
 * many were taken before it, which its events bring back. It finds nothing
 * once the socket is gone, whoever has its place then.
 */

/* A window that is told of a socket's events (socket_watch.h). */
typedef struct
{
    /* 0 while there is none. */
    uint32_t window;
    uint32_t message;
    /* The NET_EVENT_* it is told, and those of them that are to be told once they are so. */
    uint32_t events;
    uint32_t due;
    /* The socket as its program names it, and which that is. */
    uint32_t handle;
    uint32_t pid;
    /*
     * The window's thread, from a request of its own about the socket until it looks for a message:
     * what it is to be told of waits as long.
     */
    uint32_t held_by;
} SocketWatch;

typedef struct Socket
{
    /* Never 0, but for a place that is free. */
    uint32_t owner;
    /* The network process's number for it: 0 before it has one, and once that process ended. */
    uint32_t number;
    /* How many handles name it, in every process. */
    uint32_t handles;
    /* The network process ended, and nothing comes of it any more. */
    bool dead;
    /* Its connection is cut when it is closed. */
    bool cut;
    /* One that waits for several looked at it, and is to look again once it changes. */
    bool watched;
    /* It has called another, whose answer is an event. */
    bool called;
    /* The newest that is known of it, its stamp 0 before there is anything. */
    NetReport known;
    /* What WSOCK32.DLL keeps with it (forever95/net_call.h). */
    uint32_t notes[NET_NOTES];
    SocketWatch watch;
    /* The threads that wait for this one's state alone to change. */
    WaitQueue changed;
    /* The next in the list of those the network process has still to close. */
    struct Socket *next_closing;
} Socket;

#define SOCKET_PAGE_SIZE 0x1000U

typedef struct
{
    /* A page of memory, or NULL. */
    void *(*take)(void);
    void (*give)(void *page);
} SocketPages;

typedef struct
{
    const SocketPages *pages;
    /* A page of the pages' addresses, while there is any socket. */
    Socket **directory;
    /* How many sockets were taken so far, but that it goes on with 1 past 0xFFFF. */
    uint32_t taken;
    uint32_t live;
} SocketTable;

/**
 * @brief Take a place for a new socket, zeroed but for its owner's number
 *
 * @return NULL when there is no memory
 */
Socket *socket_table_take(SocketTable *table);

/**
 * @brief The socket an owner's number names, or NULL
 */
Socket *socket_table_find(const SocketTable *table, uint32_t owner);

void socket_table_give(SocketTable *table, Socket *socket);

/**
 * @brief The next socket after one, in no order that means anything
 *
 * One given back meanwhile is not looked for: only the one last returned may be.
 *
 * @param after The owner's number to go on from, or 0 for the first
 * @return NULL when there is none further
 */
Socket *socket_table_next(const SocketTable *table, uint32_t after);

#ifdef __cplusplus
}
#endif

#endif /* _SOCKET_TABLE_H_ */
