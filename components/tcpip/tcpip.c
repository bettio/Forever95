/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The network process (ADR-697, 698): one TCP/IP stack for the whole machine,
 * whose programs share its addresses and its ports. Its client asks for
 * sockets in a region the two share.
 *
 * The stack starts with the component's first timeout, not in init(), so that
 * a boot goes on meanwhile.
 */

#include <stdint.h>

#include "forever95/net_protocol.h"
#include "host_loop.h"
#include "microkit.h"
#include "server.h"
#include "stack.h"
#include "tcpip.h"

/* Where the region is, written there by the start list. */
uintptr_t tcpip_region;

static void notify_client(void)
{
    microkit_notify(TCPIP_CLIENT_CHANNEL);
}

static void main_of_tcpip(void)
{
    server_start((NetRegion *) tcpip_region, notify_client);
    /* The client may have come to wait for the region before there was one. */
    notify_client();

    for (;;) {
        server_serve();
        stack_wait(UINT64_MAX);
    }
}

void init(void)
{
    static const StackClient client = {main_of_tcpip, server_changed};

    host_start(&client);
}

void notified(microkit_channel ch)
{
    if (ch != HOST_TIMER_CHANNEL) {
        stack_wake();
    }
    host_loop();
}
