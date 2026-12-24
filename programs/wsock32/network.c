/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#include "network.h"

/* About as often as Windows 95 calls a program's blocking hook (Q114HOK). */
#define HOOK_EVERY 10UL
/* A network with a DHCP server gives an address in less than a second, one without in ten. */
#define FIRST_ADDRESS_WAIT 20000UL

DWORD network_ask_of(SOCKET s, DWORD op, DWORD argument)
{
    NetAsk ask = {.op = op, .socket = s, .arguments = {argument, 0, 0}};

    return network_ask(&ask);
}

DWORD network_note(SOCKET s, DWORD which, DWORD keep, DWORD set)
{
    NetNote note = {s, which, keep, set};

    return network_call(NET_CALL_NOTE, &note);
}

DWORD network_watch(NetWatch *watch)
{
    return network_call(NET_CALL_WATCH, watch);
}

WinsockThread *socket_enter(SOCKET s, NetWaited *look)
{
    WinsockThread *thread = winsock_enter();
    DWORD ready;

    if (thread == 0) {
        return 0;
    }

    look->socket = s;
    look->states = 0;
    /* 0 is the network itself to the kernel, and no socket. */
    if (s == 0 || network_look(look, 1, 0, &ready) != 0) {
        SetLastError(WSAENOTSOCK);
        return 0;
    }

    return thread;
}

/*
 * Windows 95 lets a thread that waits sleep, and wakes it for the hook alone;
 * the default one does nothing, and is not called here. A call cancelled when
 * there was none is the next one that waits (Q114HOK). A socket that is closed
 * meanwhile ends the wait as a cancelled one is (Q114TWO).
 */
DWORD network_wait(WinsockThread *thread, NetWaited *waited, DWORD count, DWORD milliseconds,
                   DWORD *ready)
{
    BOOL hooked = thread->blocking_hook != winsock_default_hook && milliseconds != 0;
    DWORD began = GetTickCount();
    DWORD left = milliseconds;

    for (;;) {
        *ready = 0;
        if (milliseconds != 0 && thread->cancelled) {
            thread->cancelled = FALSE;
            return WSAEINTR;
        }

        DWORD error =
            network_look(waited, count, hooked && left > HOOK_EVERY ? HOOK_EVERY : left, ready);

        if (error != 0) {
            return error == WSAENOTSOCK ? WSAEINTR : error;
        }
        if (*ready != 0 || !hooked || left == 0) {
            return 0;
        }

        thread->blocking = TRUE;
        while (thread->blocking_hook() != 0) {
        }
        thread->blocking = FALSE;
        if (milliseconds != NET_WAIT_FOR_EVER) {
            DWORD passed = GetTickCount() - began;

            left = passed < milliseconds ? milliseconds - passed : 0;
        }
    }
}

DWORD socket_wait(WinsockThread *thread, NetWaited *one, DWORD states, DWORD milliseconds)
{
    DWORD ready;

    one->states = states;

    DWORD error = network_wait(thread, one, 1, milliseconds, &ready);

    if (error != 0) {
        return error;
    }

    return ready != 0 ? 0 : WSAETIMEDOUT;
}

/*
 * A program that starts with the PC is quicker than its first address, which on
 * Windows 95 is there before any program runs.
 */
DWORD network_await_address(WinsockThread *thread)
{
    NetWaited network = {.socket = 0, .states = NET_STATE_CONNECTED | NET_STATE_FAILED};
    DWORD ready;
    DWORD error = network_wait(thread, &network, 1, 0, &ready);

    return error != 0 || ready != 0 ? error
                                    : network_wait(thread, &network, 1, FIRST_ADDRESS_WAIT, &ready);
}

BOOL never_connected(DWORD states)
{
    return (states & (NET_STATE_FAILED | NET_STATE_ENDED)) == NET_STATE_FAILED;
}

int socket_answer(DWORD error)
{
    SetLastError(error);

    return error == 0 ? 0 : SOCKET_ERROR;
}
