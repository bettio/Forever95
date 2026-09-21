/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _REGIONS_H_
#define _REGIONS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "phys.h"
#include "range.h"

/** Commitment granularity. */
#define REGIONS_PAGE_SIZE 0x1000U

/** Where a reservation with no requested address may start. */
#define REGIONS_GRANULARITY 0x10000U

/** Reservations plus the image; a VC++ 2.0 heap asks for a handful. */
#define REGIONS_CAPACITY 32

/*
 * Committed pages are one coalescing set across every reservation, so this
 * bounds how fragmented commitment can get rather than how much of it there
 * is.
 */
#define REGIONS_COMMITTED_CAPACITY 64

typedef enum
{
    RegionReservation,
    RegionImage
} region_kind_t;

typedef enum
{
    RegionsOk,
    RegionsInvalidAddress,
    RegionsNoMemory
} regions_error_t;

typedef struct
{
    PhysRange range;
    region_kind_t kind;
    bool used;
} Region;

/*
 * Reserved is recorded per region and committed per page, so the three states
 * a page can be in are: in no region (free), in a region but not in the
 * committed set (reserved), and in both (committed). Nothing has to be kept
 * consistent with a separate state field.
 */
typedef struct
{
    PhysAllocator *allocator;
    Region regions[REGIONS_CAPACITY];
    PhysRange committed[REGIONS_COMMITTED_CAPACITY];
    size_t committed_len;
} RegionMap;

/**
 * @brief Called with each range whose pages are about to become committed
 *
 * Only pages that were not committed before are reported, so a caller that
 * zeroes them never wipes a page the program is already using.
 *
 * @return Whether the pages could be made ready; false fails the commit
 */
typedef bool (*regions_commit_fn)(PhysRange range, void *context);

/**
 * @brief Called with each committed range that stops being committed
 *
 * Only pages that were committed are reported, so a caller that unmaps them is
 * told exactly what it mapped.
 */
typedef void (*regions_decommit_fn)(PhysRange range, void *context);

/**
 * @brief Start an empty map whose reservations are claimed from allocator
 */
void regions_init(RegionMap *map, PhysAllocator *allocator);

/**
 * @brief Record the running image, which can never be committed or released
 *
 * The range is claimed from the physical allocator as well, which is a no-op
 * when the loader already holds it and makes it impossible for a later
 * reservation to be placed over the image when it does not (ADR-011).
 *
 * @return RegionsOk, RegionsInvalidAddress when the range is not memory at
 *         all, or RegionsNoMemory when the map or the allocator is full
 */
regions_error_t regions_add_image(RegionMap *map, PhysRange image);

/**
 * @brief Forget an image the process no longer has, once FreeLibrary unloads it
 *
 * Only the record goes. The physical range belongs to whoever placed the
 * image, which releases it; releasing it here as well would release it twice.
 *
 * @param base Base of the image, exactly as regions_add_image was given it
 * @return RegionsOk, or RegionsInvalidAddress when no image starts at base
 */
regions_error_t regions_remove_image(RegionMap *map, uint32_t base);

/**
 * @brief Reserve address space backed by physical memory
 *
 * With address 0 the region is placed on a REGIONS_GRANULARITY boundary
 * wherever it fits. Otherwise address is rounded down to that boundary and
 * the range must be entirely free. The end is rounded up to a page either way.
 *
 * @param size Bytes requested, non-zero
 * @param[out] base_out Receives the base of the new reservation
 * @return RegionsOk, RegionsInvalidAddress when the requested range is taken
 *         or is not memory, or RegionsNoMemory
 */
regions_error_t regions_reserve(RegionMap *map, uint32_t address, uint32_t size,
                                uint32_t *base_out);

/**
 * @brief Commit the pages covering [address, address + size)
 *
 * Committing a page that is already committed succeeds and leaves it alone.
 * When on_commit refuses a range, no page of the span becomes committed, and
 * undoing what it did for the ranges before is the caller's business.
 *
 * @param size Bytes requested, non-zero
 * @param on_commit Receives each newly committed range, before this returns
 * @return RegionsOk, RegionsInvalidAddress when the pages are not all inside
 *         one reservation, or RegionsNoMemory when the committed set is full
 *         or on_commit refused
 */
regions_error_t regions_commit(RegionMap *map, uint32_t address, uint32_t size,
                               regions_commit_fn on_commit, void *context);

/**
 * @brief Return the pages covering [address, address + size) to reserved
 *
 * @param size Bytes requested, non-zero
 * @param on_decommit Receives each committed range that stops being committed,
 *        once the decommit can no longer fail
 * @return RegionsOk, RegionsInvalidAddress when the pages are not all inside
 *         one reservation, or RegionsNoMemory when the committed set is full
 */
regions_error_t regions_decommit(RegionMap *map, uint32_t address, uint32_t size,
                                 regions_decommit_fn on_decommit, void *context);

/**
 * @brief Release a whole reservation and its physical memory
 *
 * @param base Base of the reservation, exactly as regions_reserve gave it
 * @param on_decommit Receives each range of it that was committed
 * @return RegionsOk, RegionsInvalidAddress when no reservation starts at
 *         base, or RegionsNoMemory
 */
regions_error_t regions_release(RegionMap *map, uint32_t base, regions_decommit_fn on_decommit,
                                void *context);

/**
 * @brief The region containing address, or NULL
 */
const Region *regions_lookup(const RegionMap *map, uint32_t address);

/**
 * @brief Whether every byte of the range is committed
 */
bool regions_is_committed(const RegionMap *map, PhysRange range);

#ifdef __cplusplus
}
#endif

#endif /* _REGIONS_H_ */
