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
 * The calls on sockets, on a PC without a network (ADR-673). socket() is where
 * a program learns it: it makes none, so no number is one, and every other
 * call says so (Q113WSOK).
 */

#include "winsock.h"

#include "dll_stub.h"

/*
 * Windows 95 without TCP/IP refuses a type that is neither streams nor
 * datagrams first, then a family of 0, and any other family last. A family it
 * had, IPX's, is one more that is not here (PROVISIONAL: every PC measured
 * had IPX).
 */
SOCKET WINAPI socket(int af, int type, int protocol)
{
    (void) protocol;

    if (winsock_enter() == 0) {
        return INVALID_SOCKET;
    }

    winsock_handle_made();
    if (type != SOCK_STREAM && type != SOCK_DGRAM) {
        SetLastError(WSAESOCKTNOSUPPORT);
    } else {
        SetLastError(af == AF_UNSPEC ? WSAEPROTONOSUPPORT : WSAEAFNOSUPPORT);
    }

    return INVALID_SOCKET;
}

/* The calls whose first parameter is a socket, with how many DWORDs each takes. */
#define SOCKET_CALLS(X)                                                                            \
    X(accept, 3)                                                                                   \
    X(bind, 3)                                                                                     \
    X(closesocket, 1)                                                                              \
    X(connect, 3)                                                                                  \
    X(getpeername, 3)                                                                              \
    X(getsockname, 3)                                                                              \
    X(getsockopt, 5)                                                                               \
    X(ioctlsocket, 3)                                                                              \
    X(listen, 2)                                                                                   \
    X(recv, 4)                                                                                     \
    X(recvfrom, 6)                                                                                 \
    X(send, 4)                                                                                     \
    X(sendto, 6)                                                                                   \
    X(setsockopt, 5)                                                                               \
    X(shutdown, 2)                                                                                 \
    X(WSAAsyncSelect, 4)

#define X(name, dwords)                                                                            \
    int WINAPI name(DLL_STUB_PARAMETERS_##dwords)                                                  \
    {                                                                                              \
        if (winsock_enter() != 0) {                                                                \
            SetLastError(WSAENOTSOCK);                                                             \
        }                                                                                          \
        return SOCKET_ERROR;                                                                       \
    }
SOCKET_CALLS(X)
#undef X

static UINT count_of(const fd_set *set)
{
    return set != 0 ? set->fd_count & 0xFFFFU : 0U;
}

/*
 * With no socket to wait for it is over at once, whatever the time given, and
 * sets that hold what is no socket are left as they were (Q113WSEL).
 */
int WINAPI select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds,
                  const void *timeout)
{
    (void) nfds;
    (void) timeout;

    if (winsock_enter() == 0) {
        return SOCKET_ERROR;
    }
    if (count_of(readfds) + count_of(writefds) + count_of(exceptfds) == 0) {
        return 0;
    }
    SetLastError(WSAENOTSOCK);

    return SOCKET_ERROR;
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
