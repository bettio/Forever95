/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "rx_ring.h"

/*
 * The RTL8139's receive ring (ADR-692). A header's low word is the frame's
 * status, its high word the length with the CRC's 4 bytes.
 */

#define GOOD 0x0001U
#define HEADER(status, length) (((uint32_t) (length) << 16) | (status))
#define NOT_SET 0xDEADU

static rtl8139_ring_t ring_judge(uint32_t header, uint32_t unread, uint32_t *length)
{
    *length = NOT_SET;

    return rtl8139_ring_frame(header, unread, length);
}

static void check_ring_frames(void)
{
    uint32_t length;

    host_expect("the shortest frame",
                ring_judge(HEADER(GOOD, 64), 68, &length) == Rtl8139RingFrame && length == 60U);
    host_expect("the longest frame",
                ring_judge(HEADER(GOOD, 1518), 0x7000, &length) == Rtl8139RingFrame &&
                    length == 1514U);
    host_expect("one with a VLAN's tag",
                ring_judge(HEADER(GOOD, 1522), 0x7000, &length) == Rtl8139RingFrame &&
                    length == 1518U);
    host_expect("a broadcast's bits are no error",
                ring_judge(HEADER(GOOD | 0x2000U, 64), 68, &length) == Rtl8139RingFrame);

    host_expect("a byte of it still to come",
                ring_judge(HEADER(GOOD, 64), 67, &length) == Rtl8139RingUnfinished &&
                    length == NOT_SET);
    host_expect("a length the card has yet to write",
                ring_judge(HEADER(0, 0xFFF0U), 0x7000, &length) == Rtl8139RingUnfinished);
    host_expect("no whole header yet",
                ring_judge(HEADER(0, 0), 3, &length) == Rtl8139RingUnfinished);

    host_expect("a length too short",
                ring_judge(HEADER(GOOD, 63), 0x7000, &length) == Rtl8139RingBroken &&
                    length == NOT_SET);
    host_expect("a length too long",
                ring_judge(HEADER(GOOD, 1523), 0x7000, &length) == Rtl8139RingBroken);
    host_expect("a wrong length with little behind it is not waited for",
                ring_judge(HEADER(GOOD, 0x7000), 100, &length) == Rtl8139RingBroken);
    host_expect("no frame at all", ring_judge(HEADER(0, 0), 0x7000, &length) == Rtl8139RingBroken);
    host_expect("one that is not good",
                ring_judge(HEADER(0, 64), 0x7000, &length) == Rtl8139RingBroken);
    for (uint32_t error = 0x02U; error <= 0x20U; error <<= 1) {
        host_expect("one with an error",
                    ring_judge(HEADER(GOOD | error, 64), 0x7000, &length) == Rtl8139RingBroken);
    }
}

static void check_ring_places(void)
{
    /* 4 of header, 60 of frame, 4 of CRC: 68, a multiple of four as it is. */
    host_expect_u32("after the first frame", rtl8139_ring_after(0, 60), 68U);
    host_expect_u32("rounded up to four", rtl8139_ring_after(0, 61), 72U);
    host_expect_u32("rounded up from one short", rtl8139_ring_after(0, 63), 72U);
    host_expect_u32("the last to end inside the ring", rtl8139_ring_after(0x7FBC, 60), 0U);
    host_expect_u32("one that goes past the end", rtl8139_ring_after(0x7FFC, 1514), 0x5F0U);

    host_expect_u32("nothing to read", rtl8139_ring_unread(0x100, 0x100), 0U);
    host_expect_u32("a frame to read", rtl8139_ring_unread(0x100, 0x144), 0x44U);
    host_expect_u32("across the end", rtl8139_ring_unread(0x7FFC, 0x40), 0x44U);

    host_expect_u32("the read pointer runs 16 behind", rtl8139_ring_read_pointer(0x100), 0xF0U);
    host_expect_u32("the read pointer at the ring's start", rtl8139_ring_read_pointer(0), 0xFFF0U);
}

void test_rtl8139_ring(void)
{
    check_ring_frames();
    check_ring_places();
}
