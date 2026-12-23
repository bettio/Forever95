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
 * The calls of WSOCK32.DLL that ours does not build yet (ADR-673): each says
 * once per process that it was reached (ADR-251), writes nothing and fails.
 * And three that Windows 95's own only fails.
 */

#include "dll_stub.h"
#include "network.h"

/*
 * Each with how many DWORDs it takes off the stack, none where Windows 95's
 * has C's convention, its answer and its error. The names of services and
 * protocols are answered as Windows 95 does without its files SERVICES and
 * PROTOCOL (Q113WNAM).
 */
/* clang-format off: the list keeps one call to a line, in the order of the ordinals. */
#define WSOCK32_STUBS(X)                                                                           \
    X(getprotobyname, 1, 0, WSANO_RECOVERY)                                                        \
    X(getprotobynumber, 1, 0, WSANO_RECOVERY)                                                      \
    X(getservbyname, 2, 0, WSANO_RECOVERY)                                                         \
    X(getservbyport, 2, 0, WSANO_RECOVERY)                                                         \
    X(WSAAsyncGetHostByAddr, 7, 0, WSAENETDOWN)                                                    \
    X(WSAAsyncGetHostByName, 5, 0, WSAENETDOWN)                                                    \
    X(WSAAsyncGetProtoByNumber, 5, 0, WSAENETDOWN)                                                 \
    X(WSAAsyncGetProtoByName, 5, 0, WSAENETDOWN)                                                   \
    X(WSAAsyncGetServByPort, 6, 0, WSAENETDOWN)                                                    \
    X(WSAAsyncGetServByName, 6, 0, WSAENETDOWN)                                                    \
    X(WsControl, 6, WSAENETDOWN, WSAENETDOWN)                                                      \
    X(closesockinfo, 1, WSAENETDOWN, WSAENETDOWN)                                                  \
    X(Arecv, 4, SOCKET_ERROR, WSAENETDOWN)                                                         \
    X(Asend, 4, SOCKET_ERROR, WSAENETDOWN)                                                         \
    X(WSHEnumProtocols, 0, SOCKET_ERROR, WSAENETDOWN)                                              \
    X(getnetbyname, 1, 0, WSANO_RECOVERY)                                                          \
    X(rcmd, 6, SOCKET_ERROR, WSAENETDOWN)                                                          \
    X(rresvport, 0, SOCKET_ERROR, WSAENETDOWN)                                                     \
    X(dn_expand, 0, SOCKET_ERROR, WSAENETDOWN)                                                     \
    X(WSARecvEx, 4, SOCKET_ERROR, WSAENETDOWN)                                                     \
    X(s_perror, 2, 0, WSAENETDOWN)                                                                 \
    X(GetAddressByNameA, 10, SOCKET_ERROR, WSAENETDOWN)                                            \
    X(GetAddressByNameW, 10, SOCKET_ERROR, WSAENETDOWN)                                            \
    X(EnumProtocolsA, 3, SOCKET_ERROR, WSAENETDOWN)                                                \
    X(EnumProtocolsW, 3, SOCKET_ERROR, WSAENETDOWN)                                                \
    X(GetTypeByNameA, 2, SOCKET_ERROR, WSAENETDOWN)                                                \
    X(GetTypeByNameW, 2, SOCKET_ERROR, WSAENETDOWN)                                                \
    X(GetNameByTypeA, 3, SOCKET_ERROR, WSAENETDOWN)                                                \
    X(GetNameByTypeW, 3, SOCKET_ERROR, WSAENETDOWN)                                                \
    X(SetServiceA, 6, SOCKET_ERROR, WSAENETDOWN)                                                   \
    X(SetServiceW, 6, SOCKET_ERROR, WSAENETDOWN)                                                   \
    X(GetServiceA, 7, SOCKET_ERROR, WSAENETDOWN)                                                   \
    X(GetServiceW, 7, SOCKET_ERROR, WSAENETDOWN)                                                   \
    X(NPLoadNameSpaces, 3, SOCKET_ERROR, WSAENETDOWN)
/* clang-format on */

enum
{
#define X(name, dwords, answer, error) Stub##name,
    WSOCK32_STUBS(X)
#undef X
        StubCount
};

static unsigned char said[StubCount];

#define X(name, dwords, answer, error)                                                             \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_##dwords)                                                \
    {                                                                                              \
        dll_stub_said("WSOCK32!" #name, &said[Stub##name]);                                        \
        if (winsock_enter() != 0) {                                                                \
            SetLastError(error);                                                                   \
        }                                                                                          \
        return (DWORD) (answer);                                                                   \
    }
WSOCK32_STUBS(X)
#undef X

/* What is no socket is told so all the same. */
int WINAPI WSAAsyncSelect(SOCKET s, HWND hWnd, UINT wMsg, LONG lEvent)
{
    static unsigned char messages_said;
    NetWaited look;

    (void) hWnd;
    (void) wMsg;
    (void) lEvent;
    if (socket_enter(s, &look) == 0) {
        return SOCKET_ERROR;
    }
    dll_stub_said("WSOCK32!WSAAsyncSelect", &messages_said);

    return socket_answer(WSAENETDOWN);
}

/* Windows 95's own failing answers (PROVISIONAL); its sethostname takes nothing off the stack. */

int WINAPI sethostname(void)
{
    SetLastError(WSAEINVAL);

    return SOCKET_ERROR;
}

int WINAPI rexec(DLL_STUB_PARAMETERS_6)
{
    SetLastError(WSAEINVAL);

    return SOCKET_ERROR;
}

BOOL WINAPI TransmitFile(DLL_STUB_PARAMETERS_7)
{
    SetLastError(WSAEOPNOTSUPP);

    return FALSE;
}
