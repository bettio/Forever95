/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef DDRAW_CHAIN_H
#define DDRAW_CHAIN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A flip chain's rules (ADR-485), with nothing of Windows in it: buffer 0
 * is the front, 1 the first back buffer, and so on, each attached to the
 * next and the last to the front.
 */

/* The DDSCAPS_* bits a chain gives and takes away; directdraw.h holds them to ddraw.h's. */
#define DDRAW_CHAIN_BACKBUFFER 0x00000004U
#define DDRAW_CHAIN_FRONTBUFFER 0x00000020U
#define DDRAW_CHAIN_PRIMARYSURFACE 0x00000200U
#define DDRAW_CHAIN_VIDEOMEMORY 0x00004000U
#define DDRAW_CHAIN_VISIBLE 0x00008000U

/** @brief The caps buffer @p index reports, in a chain asked for with @p asked */
uint32_t ddraw_chain_caps(uint32_t asked, uint32_t index);

/**
 * @brief Whether @p backs back buffers of @p size bytes each fit in @p free
 *        bytes of video memory, the front taking none
 */
bool ddraw_chain_fits(uint32_t backs, uint32_t size, uint32_t free);

/** @brief Whether a buffer with @p caps is what GetAttachedSurface asked for with @p wanted */
bool ddraw_chain_matches(uint32_t caps, uint32_t wanted);

/**
 * @brief The buffer whose memory buffer @p index shows after a flip
 *
 * @param count The buffers, the front among them
 * @param target 0 for a flip along the chain, else the buffer the front
 *               flips to, which takes the front's memory
 */
uint32_t ddraw_chain_flipped(uint32_t count, uint32_t index, uint32_t target);

#ifdef __cplusplus
}
#endif

#endif
