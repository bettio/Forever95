/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* select, and what a program is told of a set (ADR-704; Q114SEL). */

#include "network.h"

#define SETS 3

static UINT count_of(const fd_set *set)
{
    return set != 0 ? set->fd_count & 0xFFFFU : 0U;
}

/*
 * Whether the socket is one for its set: to read, to write, or with something
 * out of the ordinary. After shutdown() nothing comes to be read, and an urgent
 * byte in line is one like the others. One that could not be connected is in
 * every set it was asked for, and one whose network is gone.
 */
static BOOL belongs(const NetWaited *one, int set)
{
    if (never_connected(one->found) || one->error == WSAENETDOWN) {
        return TRUE;
    }
    switch (set) {
    case 0:
        return (one->found & NET_STATE_READABLE) != 0 && (one->flags & NOTED_SHUT_RECEIVE) == 0;
    case 1:
        return (one->found & NET_STATE_WRITABLE) != 0;
    default:
        return (one->found & NET_STATE_URGENT) != 0 && (one->flags & NOTED_URGENT_INLINE) == 0;
    }
}

/* The states that may bring it there, as it is now. */
static DWORD awaited(const NetWaited *one, int set)
{
    DWORD states = 0;

    switch (set) {
    case 0:
        return (one->flags & NOTED_SHUT_RECEIVE) == 0 ? NET_STATE_READABLE : 0;
    case 1:
        return NET_STATE_WRITABLE;
    default:
        states |= (one->flags & NOTED_URGENT_INLINE) == 0 ? NET_STATE_URGENT : 0;
        states |= (one->found & (NET_STATE_CONNECTED | NET_STATE_ENDED)) == 0 ? NET_STATE_FAILED : 0;
        return states;
    }
}

typedef struct Selection
{
    fd_set *sets[SETS];
    /* One for each place in the sets, in their order. */
    NetWaited *all;
    DWORD count;
} Selection;

/* Whether there is any that belongs in its set; what the others are to be waited for. */
static BOOL look_through(const Selection *selection)
{
    NetWaited *one = selection->all;
    BOOL any = FALSE;

    for (int set = 0; set < SETS; set++) {
        for (UINT i = 0; i < count_of(selection->sets[set]); i++, one++) {
            any = any || belongs(one, set);
            one->states = awaited(one, set);
        }
    }

    return any;
}

/* Those that belong, in the order they were in; how many are left in all the sets. */
static int keep_those(const Selection *selection)
{
    const NetWaited *one = selection->all;
    UINT left = 0;

    for (int set = 0; set < SETS; set++) {
        fd_set *own = selection->sets[set];
        UINT count = count_of(own);
        UINT kept = 0;

        for (UINT i = 0; i < count; i++, one++) {
            if (belongs(one, set)) {
                own->fd_array[kept++] = one->socket;
            }
        }
        if (own != 0) {
            own->fd_count = kept;
        }
        left += kept;
    }

    return (int) left;
}

/* For ever without a time, and with one below 0 seconds; no time at all for less than 0 of a part. */
static DWORD milliseconds_of(const TIMEVAL *timeout)
{
    if (timeout == 0 || timeout->tv_sec < 0) {
        return NET_WAIT_FOR_EVER;
    }

    DWORD parts = timeout->tv_usec > 0 ? (DWORD) timeout->tv_usec / 1000UL : 0;

    /* As many seconds as there are milliseconds for: 49 days. */
    return (DWORD) timeout->tv_sec < 4294966UL ? (DWORD) timeout->tv_sec * 1000UL + parts
                                               : NET_WAIT_FOR_EVER - 1UL;
}

/*
 * Windows 95 tells only a select that waits as it happens that a socket could
 * not be connected, by all its sets, and to a later one it is no socket until
 * it is connected again (Q114NBC). There a refusal takes a second and a half:
 * here it is over before a program asks, so the first that may wait is told.
 */
static DWORD first_look(WinsockThread *thread, const Selection *selection, BOOL may_wait)
{
    DWORD ready;

    if (network_wait(thread, selection->all, selection->count, 0, &ready) != 0) {
        return WSAENOTSOCK;
    }
    for (DWORD i = 0; i < selection->count; i++) {
        const NetWaited *one = &selection->all[i];

        if (never_connected(one->found) &&
            (!may_wait || (one->flags & NOTED_FAILURE_TOLD) != 0)) {
            return WSAENOTSOCK;
        }
    }

    return 0;
}

static void note_failures(const Selection *selection)
{
    for (DWORD i = 0; i < selection->count; i++) {
        const NetWaited *one = &selection->all[i];

        if (never_connected(one->found)) {
            (void) network_note(one->socket, NET_NOTE_FLAGS, 0xFFFFFFFFUL, NOTED_FAILURE_TOLD);
        }
    }
}

/* Until one belongs, or the time is over. Something else about one may end a wait before. */
static DWORD wait_for_any(WinsockThread *thread, const Selection *selection, DWORD milliseconds)
{
    DWORD began = GetTickCount();
    DWORD error = first_look(thread, selection, milliseconds != 0);

    while (error == 0 && !look_through(selection)) {
        DWORD passed = GetTickCount() - began;
        DWORD ready;

        if (milliseconds != NET_WAIT_FOR_EVER && passed >= milliseconds) {
            break;
        }
        error = network_wait(thread, selection->all, selection->count,
                             milliseconds != NET_WAIT_FOR_EVER ? milliseconds - passed
                                                               : NET_WAIT_FOR_EVER,
                             &ready);
    }

    return error;
}

/*
 * With no socket to wait for it is over at once, whatever the time given. When
 * it fails the sets are left as they were (Q113WSEL).
 */
int WINAPI select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds,
                  const TIMEVAL *timeout)
{
    Selection selection = {.sets = {readfds, writefds, exceptfds}};
    WinsockThread *thread = winsock_enter();
    NetWaited *one;
    int left = SOCKET_ERROR;

    (void) nfds;
    if (thread == 0) {
        return SOCKET_ERROR;
    }
    selection.count = count_of(readfds) + count_of(writefds) + count_of(exceptfds);
    if (selection.count == 0) {
        return 0;
    }

    selection.all = HeapAlloc(GetProcessHeap(), 0, selection.count * sizeof(*selection.all));
    if (selection.all == 0) {
        return socket_answer(WSAENOBUFS);
    }
    one = selection.all;
    for (int set = 0; set < SETS; set++) {
        for (UINT i = 0; i < count_of(selection.sets[set]); i++, one++) {
            one->socket = selection.sets[set]->fd_array[i];
            one->states = 0;
        }
    }

    DWORD error = wait_for_any(thread, &selection, milliseconds_of(timeout));

    if (error == 0) {
        left = keep_those(&selection);
        note_failures(&selection);
    }
    HeapFree(GetProcessHeap(), 0, selection.all);
    SetLastError(error);

    return left;
}

/* FD_ISSET, for the program's own set: it asks nobody and touches no error. */
int WINAPI __WSAFDIsSet(SOCKET s, const fd_set *set)
{
    for (UINT index = 0; index < count_of(set); index++) {
        if (set->fd_array[index] == s) {
            return TRUE;
        }
    }

    return FALSE;
}
