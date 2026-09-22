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

/* The size of the desktop when there is no screen to take it from. */
#define DISPLAY_DESKTOP_WIDTH 640U
#define DISPLAY_DESKTOP_HEIGHT 480U

/**
 * @brief Make the surface the window system draws on
 *
 * The screen when there is one; otherwise a memfb of the default size, so the
 * window system draws the same frames with no screen at all and they can be
 * hashed (documents/01 A8: headless first). It is made once, at boot, and
 * lives as long as the kernel. Reports which on the serial line.
 *
 * @return false when there is no screen and no memory for a memfb
 */
bool display_init_desktop(PhysAllocator *allocator);

/**
 * @brief The surface the window system draws on, or NULL before it is made
 */
GfxSurface *display_desktop(void);

#ifdef __cplusplus
}
#endif

#endif /* _DISPLAY_H_ */
