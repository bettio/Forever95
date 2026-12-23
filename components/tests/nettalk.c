/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network process that talks to another machine (ADR-699), by
 * the address QEMU's own network lends this one (ADR-700): to the service
 * there is for the tests, as many bytes in each direction as it is told
 * (.talk_config), each held to its place. Then come more frames at once than
 * the card's driver has buffers for.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_info.h"
#include "forever95/wait_channel.h"
#include "microkit.h"
#include "netclient.h"
#include "netservice.h"
#include "test_print.h"

#define NETWORK 0U

/* The largest datagram there is, in its fragments, and as many of them as fill the buffers twice.
 */
#define DATAGRAM_SIZE 65507U
#define FRAGMENTS 45U
#define DATAGRAMS (2U * NET_BUFFERS / FRAGMENTS + 1U)
/* More frames than the question for an address and one that waited for the answer. */
#define SMALL_ONES 3U
/* Room for more than one, and no more than the stack gives. */
#define SEND_BUFFER 200000
#define LOOK_MS 20U
#define LOOKS 250U

/* Where the region is, written there by the start list. */
uintptr_t network_region;

/* How many bytes go each way, in decimal; a test's own when its start list has the section. */
__attribute__((section(".talk_config"))) volatile char talk_size[8] = "300000";

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

/* Whether as many frames more than before go out, sooner or later. */
static bool go_out(const NetStatus *before, uint32_t frames)
{
    NetStatus now;

    for (uint32_t i = 0; i < LOOKS; i++) {
        if (netclient_status(&now) == 0 && now.frames_sent - before->frames_sent >= frames) {
            return true;
        }
        (void) forever95_wait_channel(NETWORK, LOOK_MS);
    }

    return false;
}

/* What there is no buffer for waits for its turn, and none of it is lost. */
static bool burst_goes_out(void)
{
    static const NetAddress anybody = {
        .family = NET_FAMILY_IPV4, .length = 4, .port = 9, .bytes = {10, 0, 2, 2}};
    static uint8_t bytes[DATAGRAM_SIZE];
    static NetSocket datagrams;
    NetStatus before;
    bool sent = netclient_open(&datagrams, NET_KIND_DATAGRAM) == 0 &&
                netclient_set_option(&datagrams, NetOptionSendBuffer, SEND_BUFFER) == 0 &&
                netclient_status(&before) == 0;

    /* The other's hardware address may have to be asked for first, and most would not wait for it.
     */
    for (uint32_t i = 0; i < SMALL_ONES && sent; i++) {
        sent = netclient_send(&datagrams, bytes, 1, &anybody) == 0;
    }
    sent = sent && go_out(&before, SMALL_ONES) && netclient_status(&before) == 0;
    for (uint32_t i = 0; i < DATAGRAMS && sent; i++) {
        sent = netclient_send(&datagrams, bytes, sizeof(bytes), &anybody) == 0;
    }
    sent = sent && go_out(&before, DATAGRAMS * FRAGMENTS);
    netclient_close(&datagrams);

    return sent;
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
    say("more at once than there are buffers", burst_goes_out());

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
