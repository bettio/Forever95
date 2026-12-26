/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHARED_VIEWS_H_
#define _SHARED_VIEWS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "shared_objects.h"

/*
 * Where file mappings go in the shared window, and the views programs have
 * of them. A mapping is placed once, at one address every process sees, so
 * a view is only a count: Windows 95 answered two MapViewOfFile calls with
 * the same address, and took two UnmapViewOfFile calls at it before it was
 * gone (Q42SYS anon, unmap2_again, unmap1). Each view a process holds is one
 * reference to its mapping.
 */

/* Windows 95's allocation granularity: a mapping starts on one. */
#define SHARED_VIEWS_GRANULE 0x00010000U

/* The window's granules, for a window of up to 128 MiB. */
#define SHARED_VIEWS_GRANULES 2048U

/* Views at distinct addresses or in distinct processes, across the machine. */
#define SHARED_VIEWS_RECORDS 64U

typedef struct
{
    uint32_t pid;
    uint32_t address;
    /* The longest of the views counted at the address: each runs from there. */
    uint32_t length;
    uint32_t count;
    SharedObject *mapping;
} SharedView;

typedef struct
{
    uint32_t base;
    uint32_t granules;
    uint8_t used[SHARED_VIEWS_GRANULES / 8U];
    SharedView views[SHARED_VIEWS_RECORDS];
} SharedViews;

/**
 * @brief Make an empty window over [base, base + size)
 *
 * @param base The window's first address, on a granule
 * @param size Its length, a whole number of granules, at most SHARED_VIEWS_GRANULES of them
 */
void shared_views_init(SharedViews *views, uint32_t base, uint32_t size);

/**
 * @brief The machine's window, made at boot over VM_SHARED_VIEWS_BASE
 */
SharedViews *shared_views_machine(void);

/**
 * @brief Take the lowest run of granules a mapping of a size needs
 *
 * @param size Bytes, not 0
 * @param[out] base_out Receives the run's first address
 * @return false when no run is long enough
 */
bool shared_views_reserve(SharedViews *views, uint32_t size, uint32_t *base_out);

/**
 * @brief Give back the run shared_views_reserve took for a size
 */
void shared_views_unreserve(SharedViews *views, uint32_t base, uint32_t size);

/**
 * @brief Count one more view of a mapping in a process at an address
 *
 * The caller holds the reference the view is to keep.
 *
 * @param length How far the view runs from the address
 * @return false when the table has no room for a new address
 */
bool shared_views_add(SharedViews *views, uint32_t pid, uint32_t address, uint32_t length,
                      SharedObject *mapping);

/**
 * @brief Count one view fewer at an address in a process
 *
 * @return The mapping the view was of, whose reference the caller gives
 *         back, or NULL when the process has no view at that address
 */
SharedObject *shared_views_remove(SharedViews *views, uint32_t pid, uint32_t address);

/**
 * @brief The view a process has that holds an address, if any
 *
 * An address inside a view is held by it, not only the view's own address.
 */
const SharedView *shared_views_holding(const SharedViews *views, uint32_t pid, uint32_t address);

/**
 * @brief Give back every view a process still has, as its reap does
 *
 * @param objects The table the mappings' references go back to
 */
void shared_views_release_process(SharedViews *views, SharedObjects *objects, uint32_t pid);

/**
 * @brief How many views are counted, across every process
 */
uint32_t shared_views_live(const SharedViews *views);

#ifdef __cplusplus
}
#endif

#endif /* _SHARED_VIEWS_H_ */
