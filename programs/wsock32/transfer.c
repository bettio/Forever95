/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * Bytes over a socket (ADR-704). The network process answers a request at once,
 * with "not yet" when there is nothing, or no room: a call that may wait waits
 * for the socket's state and asks again. In what order a call's parameters are
 * looked at is PROVISIONAL where Q114SOCK did not measure it.
 */

#include "network.h"

/* More than this no datagram has, which Windows 95 says so. */
#define DATAGRAM_MAX 65507

/*
 * What a request that was refused comes to. One still connecting has no
 * connection to the network process, but may have; one that could not be
 * connected has none, whatever the reason was; and a datagram to nobody lacks
 * an address there, and here a peer.
 */
static DWORD error_of(DWORD error, const NetAsk *ask)
{
    if (error == WSAENOTCONN && (ask->report.state & NET_STATE_CONNECTING) != 0) {
        return WSAEWOULDBLOCK;
    }
    if (error == WSAEDESTADDRREQ || (error != 0 && never_connected(ask->report.state))) {
        return WSAENOTCONN;
    }

    return error;
}

/* Whether the call goes on after "not yet", for it may wait: 0, or what ends it. */
static DWORD wait_again(WinsockThread *thread, const NetAsk *ask, NetWaited *one, DWORD states,
                        DWORD time)
{
    if ((ask->notes[NET_NOTE_FLAGS] & NET_NOTED_NO_WAITING) != 0) {
        return WSAEWOULDBLOCK;
    }

    return socket_wait(thread, one, states | NET_STATE_FAILED, ask->notes[time] - 1UL);
}

/* All of a stream's bytes, or one datagram; how many went, whatever the error. */
static DWORD send_all(WinsockThread *thread, const NetAsk *what, BOOL datagram, DWORD *sent)
{
    NetWaited one = {.socket = what->socket};

    *sent = 0;
    for (;;) {
        NetAsk ask = *what;
        DWORD left = what->length - *sent;
        DWORD error;

        ask.data += *sent;
        ask.length = left < NET_AREA_SIZE ? left : NET_AREA_SIZE;
        error = error_of(network_ask(&ask), &ask);
        if (error == 0) {
            *sent += ask.results[0];
            if (datagram || *sent >= what->length) {
                return 0;
            }
        } else if (error == WSAEWOULDBLOCK) {
            error = wait_again(thread, &ask, &one, NET_STATE_WRITABLE, NET_NOTE_SEND_TIME);
        }
        if (error != 0) {
            return error;
        }
    }
}

/* What is wrong with a call before anything is sent for it. */
static DWORD refused_to_send(const NetWaited *look, const void *buf, int len, int flags)
{
    if (buf == 0 || len < 0) {
        return WSAEFAULT;
    }
    if ((flags & ~(MSG_OOB | MSG_DONTROUTE)) != 0) {
        return WSAEOPNOTSUPP;
    }

    return (look->flags & NOTED_DATAGRAMS) != 0 && len > DATAGRAM_MAX ? WSAEINVAL : 0;
}

int WINAPI sendto(SOCKET s, const void *buf, int len, int flags, const void *to, int tolen)
{
    NetAsk ask = {.op = NET_OP_SEND,
                  .socket = s,
                  .arguments = {(flags & MSG_OOB) != 0 ? NET_FLAG_URGENT : 0, 0, 0},
                  .data = (DWORD) buf,
                  .length = (DWORD) len};
    NetWaited look;
    WinsockThread *thread = socket_enter(s, &look);
    DWORD sent = 0;

    if (thread == 0) {
        return SOCKET_ERROR;
    }

    BOOL datagram = (look.flags & NOTED_DATAGRAMS) != 0;
    DWORD error = refused_to_send(&look, buf, len, flags);

    /* A stream has its peer, whatever address comes with the call. */
    if (error == 0 && datagram && to != 0) {
        error = address_read(to, tolen, &ask.address);
        if (error == 0 && (ask.address.port == 0 || *(const DWORD *) ask.address.bytes == 0)) {
            /* Nobody is there, which nobody is told (Q114DGM). */
            SetLastError(0);
            return len;
        }
        if (error == 0 && (look.flags & NET_NOTED_NO_WAITING) == 0 &&
            address_is_outside(&ask.address)) {
            error = network_await_address(thread);
        }
    }
    if (error == 0) {
        error = send_all(thread, &ask, datagram, &sent);
    }
    /* What went before there was no more room has gone. */
    if (error == WSAEWOULDBLOCK && sent != 0) {
        error = 0;
    }
    SetLastError(error);

    return error == 0 ? (int) sent : SOCKET_ERROR;
}

int WINAPI send(SOCKET s, const void *buf, int len, int flags)
{
    return sendto(s, buf, len, flags, 0, 0);
}

/* What is wrong with a call before anything is asked for it. */
static DWORD refused_to_receive(const NetWaited *look, const void *buf, int len, int flags)
{
    if (buf == 0 || len < 0) {
        return WSAEFAULT;
    }
    if ((flags & ~(MSG_OOB | MSG_PEEK)) != 0) {
        return WSAEOPNOTSUPP;
    }
    if ((look->flags & NOTED_SHUT_RECEIVE) != 0) {
        return WSAESHUTDOWN;
    }

    /* Nothing ever comes to where nobody can send. */
    return (look->flags & NOTED_DATAGRAMS) != 0 && (look->found & NET_STATE_BOUND) == 0 ? WSAEINVAL
                                                                                        : 0;
}

int WINAPI recvfrom(SOCKET s, void *buf, int len, int flags, void *from, int *fromlen)
{
    BOOL urgent = (flags & MSG_OOB) != 0;
    NetAsk ask;
    NetWaited look;
    WinsockThread *thread = socket_enter(s, &look);
    BOOL datagram;
    DWORD error;

    if (thread == 0) {
        return SOCKET_ERROR;
    }
    if (len == 0) {
        return 0;
    }
    datagram = (look.flags & NOTED_DATAGRAMS) != 0;
    error = refused_to_receive(&look, buf, len, flags);
    if (error == 0 && datagram && !address_fits(from, fromlen)) {
        error = WSAEFAULT;
    }
    while (error == 0) {
        ask = (NetAsk) {.op = NET_OP_RECEIVE,
                        .socket = s,
                        .arguments = {(DWORD) flags, 0, 0},
                        .data = (DWORD) buf,
                        .length = (DWORD) len};
        error = error_of(network_ask(&ask), &ask);
        /* There is no urgent byte, or not yet. */
        if (urgent && error == WSAEINVAL) {
            error = WSAEWOULDBLOCK;
        }
        if (error != WSAEWOULDBLOCK) {
            break;
        }
        error = wait_again(thread, &ask, &look, urgent ? NET_STATE_URGENT : NET_STATE_READABLE,
                           NET_NOTE_RECEIVE_TIME);
    }
    /* Of a stream nobody is told whom it is from (PROVISIONAL: as documented, no run has asked). */
    if (error == 0 && datagram) {
        address_write(from, fromlen, &ask.address);
        if ((ask.results[1] & NET_FLAG_TRUNCATED) != 0) {
            error = WSAEMSGSIZE;
        }
    }
    SetLastError(error);

    return error == 0 ? (int) ask.results[0] : SOCKET_ERROR;
}

int WINAPI recv(SOCKET s, void *buf, int len, int flags)
{
    return recvfrom(s, buf, len, flags, 0, 0);
}

/*
 * Microsoft's own, which is to say in the flags that a datagram was cut short.
 * Windows 95 fails for it as recv does, and the flags are 0 afterwards (Q114EXM,
 * Q114ENU).
 */
int WINAPI WSARecvEx(SOCKET s, void *buf, int len, int *flags)
{
    int wanted = *flags;

    *flags = 0;

    return recv(s, buf, len, wanted);
}
