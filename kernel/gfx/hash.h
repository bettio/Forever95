/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HASH_H_
#define _HASH_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "sha256.h"
#include "surface.h"

/**
 * @brief Hash what a surface shows, independently of how it stores it
 *
 * Each visible pixel contributes its red, green and blue bytes, row by row
 * from the top left, which is exactly the pixel data of a binary PPM of the
 * same image. Row padding and channel order never reach the hash, so a
 * framebuffer, a memory surface and a host screenshot of one image all hash
 * alike (ADR-070).
 */
void gfx_surface_hash(const GfxSurface *surface, uint8_t digest[SHA256_DIGEST_SIZE]);

#ifdef __cplusplus
}
#endif

#endif /* _HASH_H_ */
