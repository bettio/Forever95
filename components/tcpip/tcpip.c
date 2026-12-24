/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The network process (ADR-697 to 702): one TCP/IP stack for the whole
 * machine, whose programs share its addresses and its ports. Its client, the
 * kernel for all of them, asks for sockets in a region the two share, and the
 * card's driver has its rings in another.
 *
 * The stack starts with the component's first timeout, not in init(), so that
 * a boot goes on meanwhile. On a machine with no network card there is
 * nothing to do, and the process leaves as the driver has; it comes back alone
 * once a program wants to talk to another there (ADR-706).
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/leave.h"
#include "forever95/net_protocol.h"
#include "forever95/net_server.h"
#include "host_loop.h"
#include "microkit.h"
#include "names.h"
#include "network.h"
#include "server.h"
#include "stack.h"
#include "tcpip.h"

/* Where the regions are, written there by the start list; 0 for those of a driver or a client that
 * it does not have. A client that is a component shares tcpip_region; the kernel is offered
 * kernel_region, in that one's place. */
uintptr_t tcpip_region;
uintptr_t kernel_region;
uintptr_t shared_at;
uintptr_t rx_data_at;
uintptr_t rx_data_paddr;
uintptr_t tx_data_at;
uintptr_t tx_data_paddr;

static CardRegions regions;

static void notify_client(void)
{
    microkit_notify(TCPIP_CLIENT_CHANNEL);
}

/* Without a client the machine is on its network all the same, and the log says how. */
static bool has_client(void)
{
    return tcpip_region != 0;
}

static void notify_driver(uint32_t channel)
{
    microkit_notify(TCPIP_DRIVER_CHANNEL + channel);
}

static void main_of_tcpip(void)
{
    static const NetworkClient network_client = {notify_driver, server_network_changed};

    if (has_client()) {
        server_start((NetRegion *) tcpip_region, notify_client);
    }
    names_start(server_changed);
    network_start(regions.shared_at != 0 ? &regions : NULL, &network_client);
    if (has_client()) {
        /* It may have come to wait for the region before there was one. */
        notify_client();
    }

    for (;;) {
        uint64_t until = network_serve();
        uint64_t names_until = names_serve();

        if (has_client()) {
            server_serve();
        }
        stack_wait(until < names_until ? until : names_until);
    }
}

void init(void)
{
    static const StackClient client = {main_of_tcpip, server_changed};

    /* What the driver found, or nothing in a region made since, when init starts this alone. */
    uint32_t card = shared_at != 0 ? ((const NetInfo *) shared_at)->card : NET_CARD_UNKNOWN;

    if (card == NET_CARD_NONE) {
        microkit_dbg_puts("no network card\n");
        forever95_leave();
    }
    if (card == NET_CARD_READY) {
        regions = (CardRegions) {shared_at, rx_data_at, rx_data_paddr, tx_data_at, tx_data_paddr};
    }
    if (kernel_region != 0) {
        tcpip_region = kernel_region;
    }
    if (has_client()) {
        server_not_yet((NetRegion *) tcpip_region);
    }
    /* Before the stack starts, so that what a program asks meanwhile waits for it. */
    if (kernel_region != 0 &&
        forever95_offer_network((NetRegion *) kernel_region, TCPIP_CLIENT_CHANNEL) == 0) {
        microkit_dbg_puts("the kernel has a network already\n");
        tcpip_region = 0;
    }
    host_start(&client);
}

void notified(microkit_channel ch)
{
    if (ch != HOST_TIMER_CHANNEL) {
        stack_wake();
    }
    host_loop();
}
