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
 * ICMP.DLL, ours: echo requests, as PING and TRACERT make them (ADR-710). What
 * its calls check, and in what order, is what Q114ICM measured, and PROVISIONAL
 * beyond that.
 */

#include "../netcall/netcall.h"
#include "dll_stub.h"
#include "icmp_api.h"
#include "winsock_api.h"

/* What Windows 95 gives for a handle, which names nothing and closes as often as anybody likes. */
#define ICMP_HANDLE ((HANDLE) 0xDFFFFFFFUL)
#define ERROR_INSUFFICIENT_BUFFER 122UL

/* A network with a DHCP server gives an address in less than a second, one without in ten. */
#define FIRST_ADDRESS_WAIT 20000UL
/* The performance counter's, but for a millionth part. */
#define COUNTS_PER_MILLISECOND 1193UL

/* The codes of an unreachable place that mean its network, a bit each; most others mean the host.
 */
#define CODES_OF_NETWORKS (1UL << 0 | 1UL << 6 | 1UL << 9 | 1UL << 11)

BOOL WINAPI _DllMain(HANDLE hinstDLL, DWORD fdwReason, void *lpvReserved);
HANDLE WINAPI register_icmp(void);

HANDLE WINAPI IcmpCreateFile(void)
{
    return ICMP_HANDLE;
}

HANDLE WINAPI register_icmp(void)
{
    return IcmpCreateFile();
}

BOOL WINAPI IcmpCloseHandle(HANDLE IcmpHandle)
{
    (void) IcmpHandle;

    return TRUE;
}

static DWORD unreachable_status(DWORD code)
{
    switch (code) {
    case 2:
        return IP_DEST_PROT_UNREACHABLE;
    case 3:
        return IP_DEST_PORT_UNREACHABLE;
    case 4:
        return IP_PACKET_TOO_BIG;
    case 5:
        return IP_BAD_ROUTE;
    default:
        return code < 32U && (CODES_OF_NETWORKS >> code & 1UL) != 0 ? IP_DEST_NET_UNREACHABLE
                                                                    : IP_DEST_HOST_UNREACHABLE;
    }
}

static DWORD answer_status(DWORD came)
{
    switch (NET_ECHO_TYPE(came)) {
    case NET_ECHO_REPLY:
        return IP_SUCCESS;
    case NET_ECHO_UNREACHABLE:
        return unreachable_status(NET_ECHO_CODE(came));
    case NET_ECHO_EXPIRED:
        return NET_ECHO_CODE(came) == 0 ? IP_TTL_EXPIRED_TRANSIT : IP_TTL_EXPIRED_REASSEM;
    default:
        return IP_PARAM_PROBLEM;
    }
}

/* Why nothing was sent. */
static DWORD error_status(DWORD error)
{
    switch (error) {
    case NET_ERROR_UNREACHABLE:
    case NET_ERROR_HOST_UNREACHABLE:
        return IP_DEST_HOST_UNREACHABLE;
    case NET_ERROR_MESSAGE_SIZE:
        return IP_PACKET_TOO_BIG;
    case NET_ERROR_NO_BUFFERS:
        return IP_NO_RESOURCES;
    case NET_ERROR_NOT_AVAILABLE:
        return IP_BAD_DESTINATION;
    default:
        return IP_GENERAL_FAILURE;
    }
}

/* A PC that has just started has no address yet, which is no reason to say that there is no way. */
static BOOL is_network_ready(DWORD destination)
{
    NetWaited network = {.socket = 0, .states = NET_STATE_CONNECTED | NET_STATE_FAILED};
    DWORD ready;

    if (!network_there()) {
        return FALSE;
    }
    if ((destination & 0xFFUL) != 127UL) {
        network_look(&network, 1, FIRST_ADDRESS_WAIT, &ready);
    }

    return TRUE;
}

/* What came of a request that is on its way, TRUE when somebody answered. */
static BOOL await_answer(DWORD request, ICMP_ECHO_REPLY *reply, DWORD room, DWORD patience)
{
    NetWaited one = {.socket = request, .states = NET_STATE_READABLE | NET_STATE_FAILED};
    NetAsk take = {.op = NET_OP_RECEIVE,
                   .socket = request,
                   .data = (DWORD) (reply + 1),
                   .length = room < NET_AREA_SIZE ? room : NET_AREA_SIZE};
    DWORD ready;

    if (network_look(&one, 1, patience, &ready) != 0 || (ready != 0 && network_ask(&take) != 0)) {
        reply->Status = IP_GENERAL_FAILURE;
        return FALSE;
    }
    if (ready == 0) {
        reply->Status = IP_REQ_TIMED_OUT;
        return FALSE;
    }
    reply->Address = *(const DWORD *) take.address.bytes;
    reply->Status = answer_status(take.results[1]);
    reply->DataSize = (WORD) take.results[0];
    reply->Data = reply + 1;
    if (reply->Status == IP_SUCCESS) {
        reply->Options.Ttl = NET_ECHO_STEPS(take.results[1]);
        reply->Options.Tos = NET_ECHO_SERVICE(take.results[1]);
    }

    return TRUE;
}

static BOOL send_echo(NetAsk *ask, ICMP_ECHO_REPLY *reply, DWORD room, DWORD patience)
{
    DWORD began[2];
    DWORD ended[2];
    DWORD error;

    if (!is_network_ready(*(const DWORD *) ask->address.bytes)) {
        reply->Status = IP_GENERAL_FAILURE;
        return FALSE;
    }
    QueryPerformanceCounter(began);
    error = network_ask(ask);
    if (error != 0) {
        reply->Status = error_status(error);
        return FALSE;
    }

    BOOL answered = await_answer(ask->results[0], reply, room, patience);

    QueryPerformanceCounter(ended);
    CloseHandle((HANDLE) ask->results[0]);
    if (answered) {
        reply->RoundTripTime = (ended[0] - began[0]) / COUNTS_PER_MILLISECOND;
    }

    return answered;
}

/*
 * One computer answers one request here; to Windows 95 a broadcast can have
 * several answers, each with an ICMP_ECHO_REPLY of its own. Options of IP's own
 * header, a route written on the way for one, are not there yet.
 */
DWORD WINAPI IcmpSendEcho(HANDLE IcmpHandle, DWORD DestinationAddress, const void *RequestData,
                          WORD RequestSize, const IP_OPTION_INFORMATION *RequestOptions,
                          void *ReplyBuffer, DWORD ReplySize, DWORD Timeout)
{
    ICMP_ECHO_REPLY *reply = ReplyBuffer;
    DWORD room = ReplySize - sizeof(*reply);
    NetAsk ask = {.op = NET_OP_ECHO,
                  .address = {.family = NET_FAMILY_IPV4, .length = sizeof(DestinationAddress)},
                  .data = (DWORD) RequestData,
                  .length = RequestSize};
    BOOL answered = FALSE;

    (void) IcmpHandle;
    if (ReplySize < sizeof(*reply)) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    *reply = (ICMP_ECHO_REPLY) {0};
    *(DWORD *) ask.address.bytes = DestinationAddress;
    /* It would not get anywhere, and the answer is not told of that (Q114PTS). */
    if (RequestOptions != 0 && RequestOptions->Ttl == 0) {
        SetLastError(IP_BAD_OPTION);
        return 0;
    }
    if (RequestOptions != 0) {
        ask.arguments[0] = RequestOptions->Ttl;
        ask.arguments[1] = RequestOptions->Tos;
        ask.arguments[2] = (RequestOptions->Flags & IP_FLAG_DF) != 0;
    }
    if (RequestOptions != 0 && RequestOptions->OptionsSize != 0) {
        reply->Status = IP_BAD_OPTION;
    } else if (room < RequestSize) {
        reply->Status = IP_BUF_TOO_SMALL;
    } else {
        answered = send_echo(&ask, reply, room, Timeout);
    }
    SetLastError(answered ? 0 : reply->Status);

    return answered ? 1 : 0;
}

/* The older two, which no program is known to call: each says that it was reached, and fails. */
#define X(name)                                                                                    \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_10);                                                     \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_10)                                                      \
    {                                                                                              \
        static unsigned char said;                                                                 \
                                                                                                   \
        dll_stub_said("ICMP!" #name, &said);                                                       \
        SetLastError(IP_GENERAL_FAILURE);                                                          \
        return (DWORD) (-1);                                                                       \
    }
X(do_echo_rep)
X(do_echo_req)
#undef X

BOOL WINAPI _DllMain(HANDLE hinstDLL, DWORD fdwReason, void *lpvReserved)
{
    (void) hinstDLL;
    (void) fdwReason;
    (void) lpvReserved;

    return TRUE;
}
