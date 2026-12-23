/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ARP_H_
#define _ARP_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * ARP's packets for IPv4 on Ethernet (RFC 826), as far as it takes to see
 * whether another machine has an address (RFC 5227). Finding the others is the
 * stack's own work. An address is a number here, and 0 is none.
 */

#include <stdbool.h>
#include <stdint.h>

#define ARP_HARDWARE_SIZE 6U
#define ARP_FRAME_SIZE 42U

typedef struct
{
    bool request;
    /* In the frame it was read from. */
    const uint8_t *sender_hardware;
    /* 0 for one that has no address yet, and asks whether anybody has the target. */
    uint32_t sender;
    uint32_t target;
} ArpPacket;

/**
 * @brief Ask everybody for the target
 *
 * @param sender 0 to see whether it is taken; the target itself to say that it is this machine's
 */
void arp_write_request(uint8_t frame[ARP_FRAME_SIZE], const uint8_t hardware[ARP_HARDWARE_SIZE],
                       uint32_t sender, uint32_t target);

/**
 * @brief Read a frame; false when it is none of these packets
 */
bool arp_read(const uint8_t *frame, uint32_t length, ArpPacket *out);

#ifdef __cplusplus
}
#endif

#endif /* _ARP_H_ */
