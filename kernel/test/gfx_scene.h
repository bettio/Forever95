/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GFX_SCENE_H_
#define _GFX_SCENE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "surface.h"

/* The size every scene is laid out for, and its frame hash is taken at. */
#define GFX_SCENE_WIDTH 640U
#define GFX_SCENE_HEIGHT 480U

/**
 * @brief Draw scene A, the renderer primitives (doc 04 section 8)
 *
 * Classic colours, overlapping fills, primitives cut by every edge of the
 * surface and of a clip rectangle, and text. Only the renderer draws it, so
 * the same pixels come out on any surface of the scene's size.
 */
void gfx_scene_draw_primitives(GfxSurface *surface);

/**
 * @brief Check pixels of scene A whose colour follows from the scene's own
 *        geometry, independently of the frame hash
 *
 * @param[out] failed_probe The index of the first probe that did not hold
 * @return true when every probe held
 */
bool gfx_scene_probe_primitives(const GfxSurface *surface, int *failed_probe);

#ifdef __cplusplus
}
#endif

#endif /* _GFX_SCENE_H_ */
