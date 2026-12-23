/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "arp.h"

#include <string.h>

#include "bytes.h"

#define ETHERTYPE_ARP 0x0806U

/* The Ethernet header, and the packet behind it. */
#define AT_SOURCE 6U
#define AT_ETHERTYPE 12U
#define AT_KINDS 14U
#define AT_OPERATION 20U
#define AT_SENDER_HARDWARE 22U
#define AT_SENDER 28U
#define AT_TARGET 38U

#define REQUEST 1U
#define REPLY 2U

/* Ethernet's addresses, of 6 bytes, for IPv4's, of 4. */
static const uint8_t kinds[] = {0, 1, 0x08, 0x00, 6, 4};

void arp_write_request(uint8_t frame[ARP_FRAME_SIZE], const uint8_t hardware[ARP_HARDWARE_SIZE],
                       uint32_t sender, uint32_t target)
{
    memset(frame, 0, ARP_FRAME_SIZE);
    memset(frame, 0xFF, ARP_HARDWARE_SIZE);
    memcpy(frame + AT_SOURCE, hardware, ARP_HARDWARE_SIZE);
    bytes_put_16(frame + AT_ETHERTYPE, ETHERTYPE_ARP);
    memcpy(frame + AT_KINDS, kinds, sizeof(kinds));
    bytes_put_16(frame + AT_OPERATION, REQUEST);
    memcpy(frame + AT_SENDER_HARDWARE, hardware, ARP_HARDWARE_SIZE);
    bytes_put_32(frame + AT_SENDER, sender);
    bytes_put_32(frame + AT_TARGET, target);
}

bool arp_read(const uint8_t *frame, uint32_t length, ArpPacket *out)
{
    if (length < ARP_FRAME_SIZE || bytes_get_16(frame + AT_ETHERTYPE) != ETHERTYPE_ARP ||
        memcmp(frame + AT_KINDS, kinds, sizeof(kinds)) != 0) {
        return false;
    }

    uint32_t operation = bytes_get_16(frame + AT_OPERATION);

    if (operation != REQUEST && operation != REPLY) {
        return false;
    }
    out->request = operation == REQUEST;
    out->sender_hardware = frame + AT_SENDER_HARDWARE;
    out->sender = bytes_get_32(frame + AT_SENDER);
    out->target = bytes_get_32(frame + AT_TARGET);

    return true;
}
