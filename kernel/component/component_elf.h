/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_ELF_H_
#define _COMPONENT_ELF_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * A native component's image (ADR-176): a static 32-bit ELF executable for
 * the 80386, made of loadable segments, each on pages of its own inside the
 * private arena below the component's page, never both written and executed,
 * and entered in its code. tools/component_image.py holds the build to the
 * same rules. Pure: it reads bytes and plans, and maps nothing.
 */

#define COMPONENT_ELF_SEGMENTS_MAX 8U

typedef enum
{
    ComponentElfOk,
    ComponentElfTruncated,
    ComponentElfNotElf,
    ComponentElfWrongClass,
    ComponentElfNotExecutable,
    ComponentElfWrongMachine,
    ComponentElfBadHeaders,
    ComponentElfRefusedSegment,
    ComponentElfNothingToLoad,
    ComponentElfBadSegment,
    ComponentElfOutsideArena,
    ComponentElfWrittenCode,
    ComponentElfSharedPage,
    ComponentElfBadEntry
} component_elf_error_t;

typedef struct
{
    uint32_t address;
    uint32_t memory_size;
    uint32_t file_offset;
    uint32_t file_size;
    bool writable;
    bool executable;
} ComponentSegment;

typedef struct
{
    uint32_t entry;
    /* In ascending address order. */
    ComponentSegment segments[COMPONENT_ELF_SEGMENTS_MAX];
    size_t segments_len;
    /* The first page of the lowest segment and the end of the highest, on a page. */
    uint32_t base;
    uint32_t end;
} ComponentElf;

/**
 * @brief Read a component's image and plan its load
 *
 * @param bytes The file, as the boot gave it
 * @param size Its size in bytes
 * @param[out] out Receives the plan when the image is one the kernel loads
 * @return ComponentElfOk, or the first rule the image breaks
 */
component_elf_error_t component_elf_read(const uint8_t *bytes, size_t size, ComponentElf *out);

/**
 * @brief The words a refused image is reported with
 */
const char *component_elf_error_text(component_elf_error_t error);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_ELF_H_ */
