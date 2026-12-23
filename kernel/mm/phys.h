/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PHYS_H_
#define _PHYS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "range.h"

/** Available regions kept from the boot memory map. */
#define PHYS_USABLE_CAPACITY 16

/*
 * Every exclusive reservation can split one entry in two. The bootloader places
 * each module on a page boundary, so a boot with the full 128 modules leaves a
 * free gap after nearly every one of them before anything else is reserved.
 * After it, each run of free frames is an entry, and programs that come and go
 * leave many: a range given back when the table is full is lost until the next
 * boot, so there is room for 4096 (ADR-638).
 */
#define PHYS_AVAILABLE_CAPACITY 4096

/*
 * ADR-007: the kernel links at 1 MiB because everything below it belongs to
 * the BIOS, the extended BIOS data area, video memory and option ROMs. None
 * of that is ours to hand out, whatever the memory map calls it.
 */
#define PHYS_MINIMUM_ADDRESS 0x00100000U

/*
 * The kernel supports 512 MiB of RAM, exactly what the direct map at
 * 0xC0000000 can reach before the kernel's reserved address space begins
 * (protected-runtime spec §5.5, ADR-052). Anything above it is ignored rather
 * than handed out as frames the kernel could not touch.
 */
#define PHYS_MAXIMUM_ADDRESS 0x20000000U

/* The i386 page, and so the unit memory is counted in for paging. */
#define PHYS_FRAME_SIZE 0x1000U

typedef enum
{
    PhysOk,
    PhysNotManaged,
    PhysConflict,
    PhysNotReserved,
    PhysInvalidRange,
    PhysNoMetadataSpace,
    PhysNoMemory
} phys_error_t;

typedef enum
{
    PhysReserveExclusive,
    PhysReserveClaim
} phys_reserve_mode_t;

/*
 * Two sets rather than a list of reservations: usable is fixed once the boot
 * memory map has been read, available starts as its copy, and what is
 * reserved is the difference. Nothing has to keep a third set consistent, and
 * the reservation state cannot disagree with itself.
 */
typedef struct
{
    PhysRange usable[PHYS_USABLE_CAPACITY];
    PhysRange available[PHYS_AVAILABLE_CAPACITY];
    size_t usable_len;
    size_t available_len;
} PhysAllocator;

/**
 * @brief Empty the allocator, owning no memory at all
 */
void phys_init(PhysAllocator *allocator);

/**
 * @brief Declare a range of physical memory usable
 *
 * The range is clipped to [PHYS_MINIMUM_ADDRESS, PHYS_MAXIMUM_ADDRESS) and
 * merged with anything it touches, so overlapping and adjacent regions from
 * the boot memory map collapse into one entry.
 *
 * @param range Range to add, in bytes
 * @return PhysOk, PhysNotManaged when nothing survives clipping, or
 *         PhysNoMetadataSpace
 */
phys_error_t phys_add_usable_range(PhysAllocator *allocator, PhysRange range);

/**
 * @brief Take a range out of the available set
 *
 * PhysReserveExclusive fails with PhysConflict unless every usable byte of
 * the range is still free, which is how a double reservation of kernel-owned
 * memory is caught. PhysReserveClaim takes whatever is still free and is for
 * ranges that legitimately overlap an existing reservation, such as the
 * kernel stack inside the kernel image.
 *
 * @param range Range to reserve, in bytes
 * @param mode Whether an existing reservation is an error
 * @return PhysOk, PhysNotManaged when the range is not usable memory at all,
 *         PhysConflict, PhysInvalidRange or PhysNoMetadataSpace
 */
phys_error_t phys_reserve_range(PhysAllocator *allocator, PhysRange range,
                                phys_reserve_mode_t mode);

/**
 * @brief Return a reserved range to the available set
 *
 * Only the part of the range that is usable memory comes back, and it is
 * merged with any neighbour it now touches.
 *
 * @return PhysOk, PhysNotManaged, PhysNotReserved when the range is already
 *         free, PhysInvalidRange or PhysNoMetadataSpace
 */
phys_error_t phys_release_range(PhysAllocator *allocator, PhysRange range);

/**
 * @brief Whether every byte of the range is usable memory and still free
 */
bool phys_is_range_available(const PhysAllocator *allocator, PhysRange range);

/**
 * @brief Whether every byte of the range is usable memory, reserved or not
 */
bool phys_is_range_usable(const PhysAllocator *allocator, PhysRange range);

/** @brief The bytes of the whole frames that hold @p size */
static inline uint64_t phys_whole_frames(uint64_t size)
{
    return (size + PHYS_FRAME_SIZE - 1U) & ~(uint64_t) (PHYS_FRAME_SIZE - 1U);
}

/**
 * @brief Reserve an aligned range of free memory
 *
 * Allocation takes the highest range that fits, which keeps allocations away
 * from the low addresses where PE images want to load. One aligned to a frame,
 * or to more, is whole frames, phys_whole_frames of what was asked: whoever
 * gives it back from its address and size gives back as many.
 *
 * @param size Bytes required, must be non-zero
 * @param alignment Required alignment in bytes, must be a power of two
 * @param[out] out Receives the reserved range on success
 * @return PhysOk, PhysInvalidRange, PhysNoMemory or PhysNoMetadataSpace
 */
phys_error_t phys_allocate_aligned_range(PhysAllocator *allocator, uint32_t size,
                                         uint32_t alignment, PhysRange *out);

/**
 * @brief Reserve an aligned range of free memory that ends at or below a limit
 *
 * The highest such range, as phys_allocate_aligned_range() takes the highest
 * of all: for a device that reaches only the memory below the limit.
 *
 * @param limit The first address the range may not reach
 */
phys_error_t phys_allocate_aligned_range_below(PhysAllocator *allocator, uint32_t size,
                                               uint32_t alignment, uint64_t limit, PhysRange *out);

/**
 * @brief Total free bytes
 */
uint64_t phys_available_bytes(const PhysAllocator *allocator);

/**
 * @brief Total usable bytes, free or not: the RAM the kernel manages
 */
uint64_t phys_usable_bytes(const PhysAllocator *allocator);

/**
 * @brief Number of whole 4 KiB frames inside the free ranges
 *
 * Byte-granular reservations (ADR-021) leave free ranges that start or end
 * part way through a page, so this can be smaller than the free bytes divided
 * by the page size. It is the count a page-frame allocator could hand out,
 * which makes it the figure a leak check compares.
 */
size_t phys_free_frames(const PhysAllocator *allocator);

/**
 * @brief Number of disjoint free ranges, which is how fragmented the set is
 */
size_t phys_available_count(const PhysAllocator *allocator);

#ifdef __cplusplus
}
#endif

#endif /* _PHYS_H_ */
