/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _MEMFB_H_
#define _MEMFB_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "phys.h"
#include "surface.h"

/*
 * A surface in ordinary RAM, drawn on exactly as a framebuffer is but seen by
 * nobody. It is what the renderer and, later, the window manager are tested
 * on when there is no display, and it hashes the same as a framebuffer
 * showing the same image (ADR-068).
 */

typedef struct
{
    GfxSurface surface;
    PhysRange range;
} MemFb;

typedef enum
{
    MemFbOk,
    MemFbBadLayout,
    MemFbNoMemory
} memfb_result_t;

/**
 * @brief Allocate a zeroed XRGB8888 surface
 *
 * @param pitch Bytes per row; more than width pixels leaves padding, which
 *              is how a test shows that nothing assumes a tight layout
 * @param[out] out Written only on MemFbOk
 */
memfb_result_t memfb_create(PhysAllocator *allocator, uint32_t width, uint32_t height,
                            uint32_t pitch, MemFb *out);

/**
 * @brief Give the surface's memory back
 */
void memfb_destroy(PhysAllocator *allocator, MemFb *memfb);

#ifdef __cplusplus
}
#endif

#endif /* _MEMFB_H_ */
