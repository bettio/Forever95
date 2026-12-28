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
 * Sockets from their making to their end (ADR-704), as Q114SOCK has them on
 * Windows 95: which there are, their addresses, who calls whom. What is wrong
 * with a call is said in Windows 95's order; the rest the network process
 * says, by the same numbers.
 */

#include "network.h"

/* The first four bits of the address of every group of machines. */
#define GROUPS 0xE

#define LISTEN_MAX 128

/*
 * Without TCP/IP Windows 95 refuses a type that is neither streams nor
 * datagrams first, then a family of 0, and any other family last (Q113WSOK). A
 * family it had, IPX's, is one more that is not here (PROVISIONAL: every PC
 * measured had IPX).
 */
static DWORD without_network(int af, int type)
{
    if (type != SOCK_STREAM && type != SOCK_DGRAM) {
        return WSAESOCKTNOSUPPORT;
    }

    return af == AF_UNSPEC ? WSAEPROTONOSUPPORT : WSAEAFNOSUPPORT;
}

/* What is asked for, NET_KIND_* in *kind, with each part there but one able to say it (Q114SOC). */
static DWORD kind_of(int af, int type, int protocol, DWORD *kind)
{
    int own = protocol == IPPROTO_TCP ? SOCK_STREAM : protocol == IPPROTO_UDP ? SOCK_DGRAM : 0;

    if (type < 0 || type > SOCK_DGRAM) {
        return WSAESOCKTNOSUPPORT;
    }
    if (af != AF_UNSPEC && af != AF_INET) {
        return WSAEAFNOSUPPORT;
    }
    if (protocol == 0) {
        *kind = (DWORD) type;
        return af == AF_UNSPEC || type == 0 ? WSAEPROTOTYPE : 0;
    }
    if (own == 0) {
        return WSAEPROTONOSUPPORT;
    }
    *kind = (DWORD) own;

    return type == 0 || type == own ? 0 : WSAEPROTOTYPE;
}

SOCKET WINAPI socket(int af, int type, int protocol)
{
    DWORD kind = 0;
    DWORD error;

    if (winsock_enter() == 0) {
        return INVALID_SOCKET;
    }

    winsock_handle_made();
    if (!network_there()) {
        SetLastError(without_network(af, type));
        return INVALID_SOCKET;
    }
    error = kind_of(af, type, protocol, &kind);

    NetAsk ask = {.op = NET_OP_OPEN, .arguments = {NET_FAMILY_IPV4, kind, 0}};

    if (error == 0) {
        error = network_ask(&ask);
    }
    if (error == 0 && kind == NET_KIND_DATAGRAM) {
        error = network_note(ask.results[0], NET_NOTE_FLAGS, 0xFFFFFFFFUL, NOTED_DATAGRAMS);
    }
    SetLastError(error);

    return error == 0 ? ask.results[0] : INVALID_SOCKET;
}

int WINAPI closesocket(SOCKET s)
{
    NetWaited look;

    return socket_enter(s, &look) != 0 ? socket_answer(network_ask_of(s, NET_OP_CLOSE, 0))
                                       : SOCKET_ERROR;
}

DWORD address_read(const void *name, int length, NetAddress *out)
{
    const SOCKADDR_IN *in = name;

    if (length < (int) sizeof(*in) || IsBadReadPtr(name, sizeof(*in))) {
        return WSAEFAULT;
    }
    if (in->sin_family != AF_INET) {
        return WSAEAFNOSUPPORT;
    }
    *out = (NetAddress) {
        .family = NET_FAMILY_IPV4, .length = sizeof(in->sin_addr), .port = ntohs(in->sin_port)};
    *(DWORD *) out->bytes = in->sin_addr;

    return 0;
}

BOOL address_is_outside(const NetAddress *address)
{
    return address->bytes[0] != 127 && *(const DWORD *) address->bytes != 0;
}

BOOL address_fits(const void *name, const int *length)
{
    return name == 0 || length == 0 ||
           (*length >= (int) sizeof(SOCKADDR_IN) &&
            !IsBadWritePtr((void *) name, sizeof(SOCKADDR_IN)));
}

void address_write(void *name, int *length, const NetAddress *from)
{
    SOCKADDR_IN *out = name;

    if (name == 0 || length == 0) {
        return;
    }
    *out = (SOCKADDR_IN) {.sin_family = AF_INET,
                          .sin_port = htons(from->port),
                          .sin_addr = *(const DWORD *) from->bytes};
    *length = sizeof(*out);
}

int WINAPI bind(SOCKET s, const void *addr, int namelen)
{
    NetAsk ask = {.op = NET_OP_BIND, .socket = s};
    NetWaited look;

    if (socket_enter(s, &look) == 0) {
        return SOCKET_ERROR;
    }

    DWORD error = address_read(addr, namelen, &ask.address);

    /* A group is no address of this PC's (Q114GRP). */
    if (error == 0 && ask.address.bytes[0] >> 4 == GROUPS) {
        error = WSAEADDRNOTAVAIL;
    }

    return socket_answer(error != 0 ? error : network_ask(&ask));
}

/*
 * As many callers wait as the program asks for, 128 at most; Windows 95 lets
 * no more than five.
 *
 * A queue of more than five:
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
int WINAPI listen(SOCKET s, int backlog)
{
    NetWaited look;

    if (socket_enter(s, &look) == 0) {
        return SOCKET_ERROR;
    }
    if ((look.flags & NOTED_DATAGRAMS) != 0) {
        return socket_answer(WSAEOPNOTSUPP);
    }
    if ((look.found & NET_STATE_CONNECTED) != 0) {
        return socket_answer(WSAEISCONN);
    }
    if ((look.found & (NET_STATE_BOUND | NET_STATE_LISTENING)) != NET_STATE_BOUND) {
        return socket_answer(WSAEINVAL);
    }
    if (backlog < 1) {
        backlog = 1;
    }

    return socket_answer(
        network_ask_of(s, NET_OP_LISTEN, backlog < LISTEN_MAX ? (DWORD) backlog : LISTEN_MAX));
}

SOCKET WINAPI accept(SOCKET s, void *addr, int *addrlen)
{
    NetAsk ask;
    NetWaited look;
    WinsockThread *thread = socket_enter(s, &look);
    DWORD error = 0;

    if (thread == 0) {
        return INVALID_SOCKET;
    }
    if ((look.flags & NOTED_DATAGRAMS) != 0) {
        error = WSAEOPNOTSUPP;
    } else if ((look.found & NET_STATE_LISTENING) == 0) {
        error = WSAEINVAL;
    } else if (!address_fits(addr, addrlen)) {
        error = WSAEFAULT;
    }
    while (error == 0) {
        ask = (NetAsk) {.op = NET_OP_ACCEPT, .socket = s};
        error = network_ask(&ask);
        if (error != WSAEWOULDBLOCK || (look.flags & NET_NOTED_NO_WAITING) != 0) {
            break;
        }
        error = socket_wait(thread, &look, NET_STATE_READABLE, NET_WAIT_FOR_EVER);
    }
    SetLastError(error);
    if (error != 0) {
        return INVALID_SOCKET;
    }
    winsock_handle_made();
    address_write(addr, addrlen, &ask.address);

    return ask.results[0];
}

/* Streams go to one machine at one port; datagrams may be let go of their peer (Q114CON). */
static DWORD refused_to_call(const NetWaited *look, NetAddress *to)
{
    DWORD address = *(const DWORD *) to->bytes;

    if ((look->flags & NOTED_DATAGRAMS) != 0) {
        if (address == 0 && to->port == 0) {
            to->family = 0;
        }
        return 0;
    }
    if ((look->found & (NET_STATE_CONNECTED | NET_STATE_ENDED)) != 0) {
        return WSAEISCONN;
    }
    if ((look->found & (NET_STATE_LISTENING | NET_STATE_CONNECTING)) != 0) {
        return WSAEINVAL;
    }

    return address == 0 || address == INADDR_NONE || to->port == 0 ? WSAEADDRNOTAVAIL : 0;
}

int WINAPI connect(SOCKET s, const void *name, int namelen)
{
    NetAsk ask = {.op = NET_OP_CONNECT, .socket = s};
    NetWaited look;
    WinsockThread *thread = socket_enter(s, &look);

    if (thread == 0) {
        return SOCKET_ERROR;
    }

    DWORD error = address_read(name, namelen, &ask.address);

    if (error == 0) {
        error = refused_to_call(&look, &ask.address);
    }
    if (error == 0 && (look.flags & NOTED_FAILURE_TOLD) != 0) {
        error = network_note(s, NET_NOTE_FLAGS, ~NOTED_FAILURE_TOLD, 0);
    }
    if (error == 0 && (look.flags & NET_NOTED_NO_WAITING) == 0 &&
        address_is_outside(&ask.address)) {
        error = network_await_address(thread);
    }
    if (error == 0) {
        error = network_ask(&ask);
    }
    if (error != WSAEINPROGRESS) {
        return socket_answer(error);
    }
    if ((look.flags & NET_NOTED_NO_WAITING) != 0) {
        return socket_answer(WSAEWOULDBLOCK);
    }
    error = socket_wait(thread, &look, NET_STATE_CONNECTED | NET_STATE_ENDED | NET_STATE_FAILED,
                        NET_WAIT_FOR_EVER);
    if (error == 0 && (look.found & (NET_STATE_CONNECTED | NET_STATE_ENDED)) == 0) {
        error = look.error;
    }

    return socket_answer(error);
}

/* What was still to be received is lost to the program, and nothing it asks for comes. */
int WINAPI shutdown(SOCKET s, int how)
{
    NetWaited look;

    if (socket_enter(s, &look) == 0) {
        return SOCKET_ERROR;
    }
    if (how < SHUT_RECEIVE || how > SHUT_BOTH) {
        return socket_answer(WSAEINVAL);
    }
    if ((look.flags & NOTED_DATAGRAMS) == 0 &&
        (look.found & (NET_STATE_CONNECTED | NET_STATE_ENDED)) == 0) {
        return socket_answer(WSAENOTCONN);
    }
    /* One whose connection is over has nothing left to shut. */
    if ((look.found & NET_STATE_CONNECTED) != 0) {
        (void) network_ask_of(s, NET_OP_SHUTDOWN, (DWORD) how);
    }

    return socket_answer(how == NET_SHUTDOWN_SEND
                             ? 0
                             : network_note(s, NET_NOTE_FLAGS, 0xFFFFFFFFUL, NOTED_SHUT_RECEIVE));
}

static int name_of(SOCKET s, void *name, int *namelen, DWORD state, DWORD without)
{
    NetAsk ask = {.op = NET_OP_NAME, .socket = s, .arguments = {state != NET_STATE_BOUND, 0, 0}};
    NetWaited look;

    if (socket_enter(s, &look) == 0) {
        return SOCKET_ERROR;
    }
    if (name == 0 || namelen == 0 || !address_fits(name, namelen)) {
        return socket_answer(WSAEFAULT);
    }

    DWORD error = (look.found & state) == 0 ? without : network_ask(&ask);

    if (error == 0) {
        address_write(name, namelen, &ask.address);
    }

    return socket_answer(error);
}

int WINAPI getsockname(SOCKET s, void *name, int *namelen)
{
    return name_of(s, name, namelen, NET_STATE_BOUND, WSAEINVAL);
}

int WINAPI getpeername(SOCKET s, void *name, int *namelen)
{
    return name_of(s, name, namelen, NET_STATE_CONNECTED, WSAENOTCONN);
}
