/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _W16_NE_IMAGE_H_
#define _W16_NE_IMAGE_H_

/*
 * NE files made in memory for the host tests: a module of up to four
 * segments with its names, imports, entries, relocations and resources, laid
 * out as a linker lays them out, so that the loader is tested without any
 * 16-bit toolchain.
 */

#include <stdbool.h>
#include <stdint.h>

#include "w16_ne.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NE_IMAGE_SEGMENTS 4U
#define NE_IMAGE_ITEMS 16U

typedef struct
{
    uint16_t flags;
    const uint8_t *bytes;
    uint16_t length;
    uint16_t minalloc;
    const W16NeRelocation *relocations;
    uint16_t relocation_count;
} NeImageSegment;

typedef struct
{
    uint16_t ordinal;
    uint8_t segment;
    uint8_t flags;
    uint16_t offset;
    /* Its exported name, or NULL for an entry by ordinal only. */
    const char *name;
} NeImageEntry;

typedef struct
{
    uint16_t type;
    uint16_t id;
    const uint8_t *bytes;
    uint16_t length;
} NeImageResource;

typedef struct
{
    const char *name;
    uint16_t flags;
    uint16_t autodata;
    uint16_t heap;
    uint16_t stack;
    uint16_t cs;
    uint16_t ip;
    uint16_t ss;
    uint16_t sp;
    NeImageSegment segments[NE_IMAGE_SEGMENTS];
    uint16_t segment_count;
    const char *modules[NE_IMAGE_ITEMS];
    uint16_t module_count;
    /* Names imported by name, each found by its offset in the imported names table. */
    const char *imported[NE_IMAGE_ITEMS];
    uint16_t imported_count;
    NeImageEntry entries[NE_IMAGE_ITEMS];
    uint16_t entry_count;
    NeImageResource resources[NE_IMAGE_ITEMS];
    uint16_t resource_count;
} NeImageSpec;

/**
 * @brief Lay out @p spec as an NE file in @p out; its size, or 0 when it
 * does not fit. Entries must be given by ascending ordinal.
 */
uint32_t ne_image_build(const NeImageSpec *spec, uint8_t *out, uint32_t capacity);

/** @brief The offset of imported name @p index (from 0) in the imported names table. */
uint16_t ne_image_imported_offset(const NeImageSpec *spec, uint16_t index);

#ifdef __cplusplus
}
#endif

#endif /* _W16_NE_IMAGE_H_ */
