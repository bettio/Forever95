/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PS2_MOUSE_H_
#define _PS2_MOUSE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#include "input_event.h"

/*
 * The standard three-byte PS/2 packet, without the wheel extensions
 * (ADR-081). The first byte always has bit 3 set, which is the only way to
 * find a packet boundary again after a byte was lost.
 */
#define PS2_MOUSE_PACKET_SIZE 3U

/* A change of each of the three buttons, and a move. */
#define PS2_MOUSE_EVENTS_MAX 4U

typedef struct
{
    uint8_t packet[PS2_MOUSE_PACKET_SIZE];
    uint8_t len;
    /* The buttons held, one bit each in the packet's own order: left, right, middle. */
    uint8_t buttons;
    /* Bytes dropped because they could not start a packet. */
    uint32_t desyncs;
    /* Packets whose motion on an axis was too large to report, and was dropped. */
    uint32_t overflows;
} Ps2Mouse;

/**
 * @brief Start at a packet boundary, with no button held
 */
void ps2_mouse_init(Ps2Mouse *mouse);

/**
 * @brief Take one byte from the mouse
 *
 * A complete packet gives one event per button that changed, left, right,
 * middle, and then the motion, if there was any: Windows 95 tells a press
 * where the pointer was before the report moved it (Q112CNTS). The
 * timestamps are left for the caller.
 *
 * @param out Room for PS2_MOUSE_EVENTS_MAX events
 * @return How many events the byte completed
 */
size_t ps2_mouse_feed(Ps2Mouse *mouse, uint8_t byte, InputEvent out[PS2_MOUSE_EVENTS_MAX]);

#ifdef __cplusplus
}
#endif

#endif /* _PS2_MOUSE_H_ */
