/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SERVED_H_
#define _SERVED_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "component.h"

/**
 * @brief Take a display server's offer (ADR-402): the desktop moves into its
 *        surface, and the kernel draws there and posts what it drew
 *
 * @return false when a display is served already
 */
bool display_served_offer(Component *server, ComponentRegion *control, ComponentRegion *surface,
                          uint32_t channel);

/**
 * @brief The server answered on its channel: post what was drawn meanwhile
 */
void display_served_notified(void);

/**
 * @brief The server ended: the desktop back in the kernel's own memory
 */
void display_served_server_ended(const Component *server);

/**
 * @brief What was drawn on the desktop, right and bottom exclusive
 *
 * Nothing while no server presents it: every pixel is where it is shown.
 */
void display_damage(int32_t left, int32_t top, int32_t right, int32_t bottom);

/**
 * @brief Post what was drawn, if the server answered the last post
 *
 * Where the kernel lock is given up (scheduler_serve_pending).
 */
void display_serve_pending(void);

/**
 * @brief Wait until the whole desktop is on the screen: before a frame is captured
 *
 * A thread sleeps a tick at a time; the controller runs the threads. At once
 * when no server presents the desktop.
 *
 * @return false when the server did not answer in time
 */
bool display_flush(void);

/**
 * @brief Whether a display server presents the desktop
 */
bool display_is_served(void);

#ifdef __cplusplus
}
#endif

#endif /* _SERVED_H_ */
