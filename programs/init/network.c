/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The network of a PC without a network card (ADR-706). Its process has left
 * at the boot, and nothing of it is in memory. The first program that asks for
 * it, through WSOCK32.DLL, has init start it again: from then on programs can
 * talk to one another at 127.0.0.1. When it ends later, it is started again as
 * any component (supervise.c).
 */

#include "init.h"

#include "forever95/net_call.h"
#include "network_start.h"

/* Its name in the boot's start list. */
#define NETWORK_COMPONENT "tcpip"

static HANDLE wanted;
static HANDLE answered;

/* The kernel is offered one, by a process that found a card. */
static BOOL network_there(void)
{
    static NetWaited network;
    static NetWait wait;
    DWORD id = NET_CALL;

    wait.waited = (DWORD) &network;
    wait.count = 1;
    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(NET_CALL_WAIT), "d"(&wait) : "memory");

    return id != NET_CALL_NO_NETWORK;
}

static DWORD WINAPI start_when_wanted(void *unused)
{
    (void) unused;
    WaitForSingleObject(wanted, INFINITE);
    init_log_write_text("a program wants the network: starting it, for this PC alone");
    if (restart_component(NETWORK_COMPONENT) != 0) {
        init_log_write_text("this PC has no network");
    }
    SetEvent(answered);

    return 0;
}

void network_start(void)
{
    DWORD id;

    if (network_there()) {
        return;
    }
    wanted = CreateEventA(0, FALSE, FALSE, NETWORK_WANTED_EVENT);
    answered = CreateEventA(0, TRUE, FALSE, NETWORK_ANSWERED_EVENT);
    CloseHandle(CreateThread(0, 0, start_when_wanted, 0, 0, &id));
}
