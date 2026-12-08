/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LDT_TABLE_H_
#define _LDT_TABLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "ldt_check.h"
#include "phys.h"

/** A selector's 13 index bits reach this many descriptors. */
#define LDT_TABLE_MAX_ENTRIES 8192U

/**
 * A process's own descriptor table (ADR-267), in frames of its own taken on
 * its first use. All zero is no table.
 */
typedef struct LdtTable
{
    /* The frames the descriptors are in; empty for none yet. */
    PhysRange range;
    /* Where they came from, so the table can give them back. */
    PhysAllocator *allocator;
} LdtTable;

/**
 * @brief The descriptor a selector names in the table, as the processor would read it
 *
 * @return false when the table does not reach its index
 */
bool ldt_table_find(const LdtTable *table, uint32_t selector, LdtDescriptor *out);

/**
 * @brief Make @p table the one ring 3 runs with, or none for NULL
 *
 * Called at every switch; a table that grows while loaded is loaded again.
 */
void ldt_table_load(const LdtTable *table);

/** @brief Give the table's frames back, unloading it first when it is loaded */
void ldt_table_release(LdtTable *table);

/**
 * @brief Serve SYSCALL_LDT_SET for the running process: all of a block's descriptors, or none
 *
 * @return 0, ERROR_INVALID_PARAMETER, ERROR_NOT_ENOUGH_MEMORY or ERROR_NOACCESS
 */
uint32_t ldt_table_serve_set(LdtTable *table, PhysAllocator *allocator, uint32_t request_address);

/** @brief Serve SYSCALL_LDT_CLEAR: the entries become empty; any part past the table already is */
void ldt_table_serve_clear(LdtTable *table, uint32_t first_selector, uint32_t count);

#ifdef __cplusplus
}
#endif

#endif /* _LDT_TABLE_H_ */
