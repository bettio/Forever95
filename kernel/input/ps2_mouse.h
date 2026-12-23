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
#include <stdbool.h>
#include <stdint.h>

#include "input_event.h"

/*
 * The PS/2 mouse: how it is set up, and the packets it sends from then on
 * (ADR-081, ADR-631). A packet is three bytes, or four from a mouse whose
 * wheel was asked for (ADR-634). The first byte always has bit 3 set, which
 * is the only way to find a packet boundary again after a byte was lost.
 */
#define PS2_MOUSE_PACKET_STANDARD 3U
#define PS2_MOUSE_PACKET_WHEEL 4U

/* A change of each of the three buttons, a turn of the wheel, and a move. */
#define PS2_MOUSE_EVENTS_MAX 5U

/* How the mouse is asked to report: 3 is 8 counts a millimetre, and 40 reports a second. */
#define PS2_MOUSE_RESOLUTION 3U
#define PS2_MOUSE_RATE 40U

/*
 * The way to the mouse while it is set up, a byte at a time and with no
 * interrupt taken. The controller's driver gives its own; the host's tests
 * play mice that QEMU has none of, one without a wheel among them.
 */
typedef struct
{
    /* Sends it a byte, and says whether it acknowledged it. */
    bool (*tell)(void *context, uint8_t byte);
    /* The next byte it sends; @p slowly for one it may take half a second over. */
    bool (*hear)(void *context, uint8_t *out, bool slowly);
    /* Forgets whatever it is still sending. */
    void (*drop)(void *context);
    void *context;
} Ps2MousePort;

typedef struct
{
    /* Whether it has a wheel, and so sends four bytes a packet. */
    bool wheel;
    /* What it says it is set to; 0 when it does not say. */
    uint8_t resolution;
    uint8_t rate;
} Ps2MouseSetUp;

typedef struct
{
    uint8_t packet[PS2_MOUSE_PACKET_WHEEL];
    uint8_t len;
    /* Bytes a packet, one of PS2_MOUSE_PACKET_*. */
    uint8_t size;
    /* The buttons held, one bit each in the packet's own order: left, right, middle. */
    uint8_t buttons;
    /* Bytes dropped because they could not start a packet. */
    uint32_t desyncs;
    /* Packets whose motion on an axis was too large to report, and was dropped. */
    uint32_t overflows;
} Ps2Mouse;

/**
 * @brief Set the mouse up as Windows 95's driver does, ask for its wheel, and
 *        let it report
 *
 * @param port The way to the mouse
 * @param[out] out What it turned out to be, once it reports
 * @return Whether there is a mouse, reporting from now on
 */
bool ps2_mouse_start(const Ps2MousePort *port, Ps2MouseSetUp *out);

/**
 * @brief Start at a packet boundary, with no button held
 *
 * @param wheel Whether its packets have the wheel's byte, as ps2_mouse_start said
 */
void ps2_mouse_init(Ps2Mouse *mouse, bool wheel);

/**
 * @brief Take one byte from the mouse
 *
 * A complete packet gives one event per button that changed, left, right,
 * middle, then the wheel's turn and then the motion, if there was any:
 * Windows 95 tells a press where the pointer was before the report moved it
 * (Q112CNTS), and the wheel is told the same way (PROVISIONAL). The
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
