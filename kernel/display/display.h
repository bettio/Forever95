/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DISPLAY_H_
#define _DISPLAY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "boot_info.h"
#include "device_map.h"
#include "surface.h"

/**
 * @brief Take the framebuffer the loader left, if there is one to take
 *
 * Reports the outcome on the serial line either way. A boot without a usable
 * framebuffer carries on, with no display (ADR-069).
 */
void display_init(const BootInfo *boot_info, DeviceMap *map);

/**
 * @brief The screen, or NULL when there is none
 */
GfxSurface *display_surface(void);

#ifdef __cplusplus
}
#endif

#endif /* _DISPLAY_H_ */
