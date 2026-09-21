/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FRAMES_H_
#define _FRAMES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#include "phys.h"

/**
 * @brief Take one zeroed 4 KiB frame
 *
 * Highest fit, like every other allocation, so page tables and other
 * frames stay away from the low addresses images are placed at. The frame is
 * zeroed through the direct map before it is returned, so no page table or
 * user page ever starts out holding someone else's bytes.
 *
 * @param allocator Physical ranges, updated to hold the frame
 * @param[out] out Receives the frame's physical address
 * @return PhysOk, or PhysNoMemory
 */
phys_error_t frame_alloc(PhysAllocator *allocator, uint32_t *out);

/**
 * @brief Give back a frame frame_alloc returned
 */
void frame_free(PhysAllocator *allocator, uint32_t frame);

/**
 * @brief Whole free frames left, the figure leak checks compare
 */
size_t frame_free_count(const PhysAllocator *allocator);

#ifdef __cplusplus
}
#endif

#endif /* _FRAMES_H_ */
