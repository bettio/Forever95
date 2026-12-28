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
 * The network as somebody wanted it, and that of a PC without a network card.
 * A network's process begins by asking for an address, before any drive is
 * there: once the settings are read it is told what was typed in, if anything
 * was (ADR-714), and again when it had to be started again.
 *
 * On a PC without a card the process has left at the boot, and nothing of it
 * is in memory (ADR-706). The first program that asks for it, through
 * WSOCK32.DLL, has init start it again: from then on programs can talk to one
 * another at 127.0.0.1. When it ends later, it is started again as any
 * component (supervise.c).
 */

#include "init.h"

#include "../netcall/settings.h"
#include "network_start.h"

static HANDLE wanted;
static HANDLE answered;

/* The kernel is offered one, by a process that found a card. */
static BOOL offered(void)
{
    NetWaited network = {.socket = 0};
    DWORD ready;

    return network_look(&network, 1, 0, &ready) == 0;
}

void network_configure(void)
{
    NetworkSettings settings;

    network_settings_read(&settings);
    if (!network_settings_plain(&settings) && network_settings_apply(&settings) != 0) {
        init_log_write_text("the network does not take the address that was typed in");
    }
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

    if (offered()) {
        network_configure();
        return;
    }
    wanted = CreateEventA(0, FALSE, FALSE, NETWORK_WANTED_EVENT);
    answered = CreateEventA(0, TRUE, FALSE, NETWORK_ANSWERED_EVENT);
    CloseHandle(CreateThread(0, 0, start_when_wanted, 0, 0, &id));
}
