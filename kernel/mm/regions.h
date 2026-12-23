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

#include "range.h"

/** Commitment granularity. */
#define REGIONS_PAGE_SIZE 0x1000U

/** Where a reservation with no requested address may start. */
#define REGIONS_GRANULARITY 0x10000U

typedef enum
{
    RegionReservation,
    RegionImage,
    /*
     * Frames the space maps but does not own, which another holds: memory
     * shared between native components (ADR-176). Releasing it unmaps them
     * and frees nothing.
     */
    RegionShared,
    /*
     * Memory a native component took as it needed it (ADR-694): of all its
     * reservations, the ones it may give back.
     */
    RegionTaken
} region_kind_t;

typedef enum
{
    RegionsOk,
    RegionsInvalidAddress,
    RegionsNoMemory
} regions_error_t;

/*
 * A range of virtual addresses the process holds. The protection is whatever
 * value the caller gave, kept to be reported back; the map attaches no meaning
 * to it (ADR-055).
 */
typedef struct
{
    PhysRange range;
    region_kind_t kind;
    uint32_t protection;
    bool used;
} Region;

/* Committed pages that are contiguous and share one protection. */
typedef struct
{
    PhysRange range;
    uint32_t protection;
} RegionRun;

/**
 * @brief Room for one of a map's tables, taken from memory as the map needs it
 *
 * Gives storage of at least @p bytes holding the @p old_bytes at @p old, zero
 * past them, and gives @p old back; with @p bytes 0 it only gives @p old back.
 * @p size_out receives the storage's own size, which may be more.
 *
 * @return The storage, or NULL when there is none, @p old kept as it was
 */
typedef void *(*regions_room_fn)(void *old, size_t old_bytes, size_t bytes, size_t *size_out,
                                 void *context);

/*
 * Reserved is recorded per region and committed per page, so the three states
 * a page can be in are: in no region (free), in a region but in no run
 * (reserved), and in both (committed). Nothing has to be kept consistent with a
 * separate state field. The map only decides; the caller maps and frees what it
 * is told about (ADR-054).
 */
/*
 * Neither table has a fixed size: each grows through room when it is full,
 * twice as large each time. A program holds as many regions as it reserves
 * (each DLL, heap and DIB section one) and as many runs as its commitment and
 * protection make (each module's sections at least one), and a game of thirty
 * DLLs loading its second level held more than the 128 runs the table once had.
 */
typedef struct
{
    uint32_t arena_base;
    uint32_t arena_limit;
    Region *regions;
    size_t regions_capacity;
    /* In address order. */
    RegionRun *committed;
    size_t committed_capacity;
    size_t committed_len;
    regions_room_fn room;
    void *room_context;
} RegionMap;

typedef enum
{
    RegionPageFree,
    RegionPageReserved,
    RegionPageCommitted
} region_page_state_t;

/*
 * What one page is, and how far from it the same answer holds: the run of
 * pages with the same state and protection, never past the region's end.
 */
typedef struct
{
    PhysRange run;
    region_page_state_t state;
    /* The page's protection when committed, and 0 otherwise. */
    uint32_t protection;
    /* The region the page belongs to; NULL for a free page. */
    const Region *region;
} RegionsQuery;

/**
 * @brief Called with each range whose pages are about to become committed
 *
 * Only pages that were not committed before are reported, so a caller that
 * backs them with fresh memory never replaces a page the program is already
 * using.
 *
 * @return Whether the pages could be made ready; false fails the commit
 */
typedef bool (*regions_commit_fn)(PhysRange range, uint32_t protection, void *context);

/**
 * @brief Called with each committed range that stops being committed
 *
 * Only pages that were committed are reported, so a caller that unmaps them is
 * told exactly what it mapped.
 */
typedef void (*regions_decommit_fn)(PhysRange range, void *context);

/**
 * @brief Start an empty map over the addresses [arena_base, arena_limit)
 *
 * @param arena_base First address a region may use, a REGIONS_GRANULARITY multiple
 * @param arena_limit One past the last
 * @param room Where the map's tables come from as they grow
 */
void regions_init(RegionMap *map, uint32_t arena_base, uint32_t arena_limit, regions_room_fn room,
                  void *room_context);

/**
 * @brief Give the map's tables back through its room, leaving an empty map
 *
 * The regions are forgotten, not released: the caller releases them first.
 */
void regions_finish(RegionMap *map);

/**
 * @brief Reserve a range of addresses, committing none of it
 *
 * With address 0 the region takes the lowest REGIONS_GRANULARITY boundary
 * where it fits. Otherwise address is rounded down to that boundary and the
 * range must be inside the arena and entirely free. The end is rounded up to
 * a page either way.
 *
 * @param size Bytes requested, non-zero
 * @param kind What the region holds; only an image differs, in what it reports
 * @param protection Reported back as the region's allocation protection
 * @param[out] base_out Receives the base of the new region
 * @return RegionsOk, RegionsInvalidAddress when the requested range is taken or
 *         outside the arena, or RegionsNoMemory when nothing fits or the table
 *         is full and its room cannot grow
 */
regions_error_t regions_reserve(RegionMap *map, uint32_t address, uint32_t size, region_kind_t kind,
                                uint32_t protection, uint32_t *base_out);

/**
 * @brief Commit the pages covering [address, address + size) with a protection
 *
 * Committing a page that is already committed succeeds, keeps the page and
 * gives it the new protection. When on_commit refuses a range, no page of the
 * span changes, and undoing what it did for the ranges before is the caller's
 * business.
 *
 * @param size Bytes requested, non-zero
 * @param on_commit Receives each newly committed range, before this returns
 * @return RegionsOk, RegionsInvalidAddress when the pages are not all inside
 *         one region, or RegionsNoMemory when the committed runs are full and
 *         cannot grow, or on_commit refused
 */
regions_error_t regions_commit(RegionMap *map, uint32_t address, uint32_t size, uint32_t protection,
                               regions_commit_fn on_commit, void *context);

/**
 * @brief Return the pages covering [address, address + size) to reserved
 *
 * @param size Bytes requested, non-zero
 * @param on_decommit Receives each committed range that stops being committed,
 *        once the decommit can no longer fail
 * @return RegionsOk, RegionsInvalidAddress when the pages are not all inside
 *         one region, or RegionsNoMemory when the committed runs are full and
 *         cannot grow
 */
regions_error_t regions_decommit(RegionMap *map, uint32_t address, uint32_t size,
                                 regions_decommit_fn on_decommit, void *context);

/**
 * @brief Give up a whole region
 *
 * @param base Base of the region, exactly as regions_reserve gave it
 * @param on_decommit Receives each range of it that was committed
 * @return RegionsOk, RegionsInvalidAddress when no region starts at base, or
 *         RegionsNoMemory
 */
regions_error_t regions_release(RegionMap *map, uint32_t base, regions_decommit_fn on_decommit,
                                void *context);

/**
 * @brief Change the protection of pages that are all committed, in one region
 *
 * @param size Bytes requested, non-zero
 * @param[out] old_out Receives the protection the first page had
 * @return RegionsOk, RegionsInvalidAddress when a page is not committed or the
 *         pages are not all inside one region, or RegionsNoMemory when the
 *         committed runs are full and cannot grow; nothing changes on failure
 */
regions_error_t regions_protect(RegionMap *map, uint32_t address, uint32_t size,
                                uint32_t protection, uint32_t *old_out);

/**
 * @brief Describe the page holding address, and the run of pages like it
 *
 * @param[out] out Receives the description
 * @return false when the address is outside the arena, which has no answer
 */
bool regions_query(const RegionMap *map, uint32_t address, RegionsQuery *out);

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
