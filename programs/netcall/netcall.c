/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "netcall.h"

#include "network_start.h"

#define WSAEFAULT (NET_ERROR_BASE + 14U)
/* The network process is there in less than a second. */
#define START_WAIT 20000UL

DWORD network_call(DWORD call, void *structure)
{
    DWORD answer = NET_CALL;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : "c"(call), "d"(structure) : "memory", "cc");

    switch (answer) {
    case NET_CALL_NO_NETWORK:
        return NET_ERROR_DOWN;
    case NET_CALL_BAD_POINTER:
        return WSAEFAULT;
    case NET_CALL_REFUSED:
        return NET_ERROR_NOT_SUPPORTED;
    default:
        return answer;
    }
}

DWORD network_look(NetWaited *waited, DWORD count, DWORD milliseconds, DWORD *ready)
{
    NetWait wait = {(DWORD) waited, count, milliseconds, 0};
    DWORD error = network_call(NET_CALL_WAIT, &wait);

    *ready = wait.ready;

    return error;
}

static BOOL network_offered(void)
{
    NetWaited network = {.socket = 0};
    DWORD ready;

    return network_look(&network, 1, 0, &ready) == 0;
}

/*
 * A PC without a network card has nothing of a network in memory until the
 * first program wants it, and init starts it then, for programs to talk to one
 * another (ADR-706). Without init there is none.
 */
BOOL network_there(void)
{
    if (network_offered()) {
        return TRUE;
    }

    HANDLE wanted = OpenEventA(EVENT_MODIFY_STATE, FALSE, NETWORK_WANTED_EVENT);
    HANDLE answered = OpenEventA(SYNCHRONIZE, FALSE, NETWORK_ANSWERED_EVENT);

    if (wanted != 0 && answered != 0) {
        SetEvent(wanted);
        WaitForSingleObject(answered, START_WAIT);
    }
    if (wanted != 0) {
        CloseHandle(wanted);
    }
    if (answered != 0) {
        CloseHandle(answered);
    }

    return network_offered();
}

DWORD network_ask(NetAsk *ask)
{
    return network_call(NET_CALL_ASK, ask);
}
