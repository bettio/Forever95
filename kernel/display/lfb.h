/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LFB_H_
#define _LFB_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "boot_info.h"
#include "device_map.h"
#include "surface.h"

/**
 * @brief Make a surface of the linear framebuffer a Multiboot loader set up
 *
 * Nothing about the framebuffer is assumed: its address, size, pitch and
 * channel layout are the loader's, each is checked, and the range is mapped
 * into the device window only once all of them pass (ADR-069).
 *
 * @param map Where the framebuffer is mapped
 * @param[out] out The surface, written only on success
 * @param[out] reason_out Why the framebuffer cannot be used, on failure
 * @return Whether the surface is ready to draw on
 */
bool lfb_open(const BootFramebuffer *framebuffer, DeviceMap *map, GfxSurface *out,
              const char **reason_out);

#ifdef __cplusplus
}
#endif

#endif /* _LFB_H_ */
