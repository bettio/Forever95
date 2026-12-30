/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit module loaded: each segment a global block, everything at once
 * and nothing moving after, its relocations applied, its exported prologs
 * patched as Windows' loader patches them, and DGROUP laid out as Windows 95
 * lays out a task's (W1): the data, the stack, then the local heap from the
 * 32-byte boundary past them. Imports are resolved through the caller, which
 * knows the system modules and the task's libraries. Pure: guest memory
 * through the CPU interface.
 */
#ifndef _W16HOST_W16_LOAD_H_
#define _W16HOST_W16_LOAD_H_

#include <stdbool.h>
#include <stdint.h>

#include "w16_global.h"
#include "w16_ne.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What an import is: a far address, or a constant a loader writes into the code. */
typedef struct
{
    bool constant;
    uint16_t selector;
    uint16_t offset;
    uint16_t value;
} W16Target;

/* How the caller resolves an import: by ordinal, or by name when the ordinal is 0. */
typedef struct
{
    bool (*resolve)(void *context, const char *module, uint32_t module_length, uint16_t ordinal,
                    const char *name, uint32_t name_length, W16Target *out);
    void *context;
} W16Imports;

typedef enum
{
    W16LoadOk,
    W16LoadNoMemory,
    W16LoadBadRelocation,
    W16LoadNoImport
} w16_load_error_t;

typedef struct
{
    /* Each segment's handle and first selector. */
    uint16_t handles[W16_NE_SEGMENTS_MAX];
    uint16_t selectors[W16_NE_SEGMENTS_MAX];
    /* DGROUP's selector, 0 for a module without one. */
    uint16_t dgroup;
    /* Its local heap, for LocalInit, and the stack's top, for SP. */
    uint16_t heap_start;
    uint16_t heap_end;
    uint16_t stack_top;
    /* The relocations that named what the caller could not resolve. */
    uint32_t unresolved;
    /*
     * The module's database, KERNEL's copy of its NE header and resident
     * tables, as read from the file (PROVISIONAL): its selector is hModule.
     */
    uint16_t module;
} W16Loaded;

/** @brief DGROUP's bytes: Windows 95's for a task (W1: 260h + 4000h + 1000h are 5280h). */
uint32_t w16_dgroup_size(uint32_t minalloc, uint16_t stack, uint16_t heap);

/** @brief Where DGROUP's local heap starts: the 32-byte boundary past the data and the stack. */
uint16_t w16_heap_start(uint32_t minalloc, uint16_t stack);

/**
 * @brief Load @p ne's segments into @p global, apply its relocations through
 * @p imports, and patch its exported prologs; its segments are freed again on
 * an error.
 */
w16_load_error_t w16_load(W16Global *global, const W16Ne *ne, const W16Imports *imports,
                          W16Loaded *out);

/**
 * @brief The two halves of w16_load: the segments with the file's bytes in
 * them, then what they refer to. Between the two a module's libraries are
 * loaded, one of which may refer to the module.
 */
w16_load_error_t w16_load_segments(W16Global *global, const W16Ne *ne, W16Loaded *out);
w16_load_error_t w16_load_bind(W16Global *global, const W16Ne *ne, const W16Imports *imports,
                               W16Loaded *out);

/** @brief Free the segments of a loaded module. */
void w16_unload(W16Global *global, const W16Ne *ne, const W16Loaded *loaded);

/** @brief Where entry @p ordinal of a loaded module is, or its constant; false for none. */
bool w16_load_entry(const W16Ne *ne, const W16Loaded *loaded, uint16_t ordinal, W16Target *out);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_LOAD_H_ */
