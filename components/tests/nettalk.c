/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network process that talks to another machine (ADR-699), by
 * the address QEMU's own network lends this one (ADR-700): to the service
 * there is for the tests, as many bytes in each direction as it is told
 * (.talk_config), each held to its place.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "netclient.h"
#include "netservice.h"
#include "test_print.h"

#define NETWORK 0U

/* Where the region is, written there by the start list. */
uintptr_t network_region;

/* How many bytes go each way, in decimal; a test's own when its start list has the section. */
__attribute__((section(".talk_config"))) volatile char talk_size[8] = "300000";

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

static uint32_t size_wanted(void)
{
    uint32_t size = 0;

    for (uint32_t i = 0; i < sizeof(talk_size) && talk_size[i] >= '0' && talk_size[i] <= '9'; i++) {
        size = size * 10U + (uint32_t) (talk_size[i] - '0');
    }

    return size;
}

void init(void)
{
    NetStatus status;
    uint32_t size = size_wanted();

    if (!netclient_start((NetRegion *) network_region, NETWORK) || netclient_status(&status) != 0 ||
        status.card != 1U) {
        say("a network", false);
        return;
    }
    say("an address", netclient_wait(&netclient_network, NET_STATE_CONNECTED) != 0 &&
                          netclient_status(&status) == 0 && status.from == NET_FROM_LEASE);
    say("bytes received", netservice_receive(size));
    say("bytes sent", netservice_send(size));

    netclient_status(&status);
    microkit_dbg_puts(status.frames_lost == 0 ? "no frame lost here\n" : "frames lost here\n");
    microkit_dbg_puts("done, the network process's start ");
    test_print_number(netclient_server_starts());
    microkit_dbg_puts(", the driver's ");
    test_print_number(status.driver_starts);
    microkit_dbg_puts("\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
