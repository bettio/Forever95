/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef FOREVER95_WAVE_H
#define FOREVER95_WAVE_H

/**
 * @file
 * @brief The wave device: the kernel's end of the audio server (ADR-386).
 *
 * The server offers its queues and the data region it shares with the sound
 * driver; the kernel is then the server's one client, and WINMM reaches it
 * through private call 0xF041. One process at a time holds the device's
 * stream, from its open to its close or its end: another's open is refused
 * as busy, which WINMM answers as Windows 95's MMSYSERR_ALLOCATED. A buffer
 * written is copied into the data region, in pieces of sDDF's size, each in a
 * slot of its own; it has finished when the driver has answered every piece.
 */

#include <stdbool.h>
#include <stdint.h>

#include "component.h"

/** @brief Take the server's offer; false when a device is offered already. */
bool wave_offer(Component *server, ComponentRegion *control, ComponentRegion *data,
                uint32_t channel);

/** @brief The server notified the kernel's end: take its answers. */
void wave_notified(void);

/** @brief The server ended: every wait ends, and the device goes with it. */
void wave_server_ended(const Component *server);

/** @brief A process ended: a stream it held is stopped and released. */
void wave_process_ended(const Win32Process *process);

/** @brief A server offered a device that plays: for the tests. */
bool wave_ready(void);

/** @brief @p component is the server whose device the kernel holds (ADR-493's calls are its alone).
 */
bool wave_is_server(const Component *component);

/** @brief The server is told that a DirectSound buffer plays: it mixes it from its next piece. */
void wave_kick(void);

/** @brief A process holds the device's stream: for the tests. */
bool wave_held(void);

/** @brief A server's offer stands: for the tests. */
bool wave_live(void);

/**
 * @brief Private call 0xF041 (user_startup.h's WAVE_OP_ operations), for the
 * current process. Answers a WAVE_ result; @p value is the operation's value.
 */
uint32_t wave_serve(uint32_t operation, uint32_t first, uint32_t second, uint32_t *value);

#endif /* FOREVER95_WAVE_H */
