/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LDT_CHECK_H_
#define _LDT_CHECK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/* A descriptor as the processor reads it from a descriptor table: two doublewords. */
typedef struct
{
    uint32_t low;
    uint32_t high;
} LdtDescriptor;

/**
 * @brief Whether a program may put a descriptor in its own table
 *
 * Any code or data segment at DPL 3, over any addresses, present or not: it
 * reaches nothing the flat segments every program has do not, and what a
 * program may touch is its pages' to say (ADR-333). Never a system descriptor
 * or a gate, a call gate being a way into ring 0, nor another privilege.
 */
bool ldt_descriptor_allowed(LdtDescriptor descriptor);

/**
 * @brief The descriptor were it present: what tells a load that faults for that alone
 *        (#NP, or #SS for the stack) from one that faults whatever the bit says
 */
LdtDescriptor ldt_descriptor_as_present(LdtDescriptor descriptor);

/** @brief The descriptor's base address */
uint32_t ldt_descriptor_base(LdtDescriptor descriptor);

/** @brief The descriptor's last valid offset, its granularity applied */
uint32_t ldt_descriptor_limit(LdtDescriptor descriptor);

/** @brief Whether CS may be loaded with the descriptor, present, and go on at @p eip */
bool ldt_code_loadable(LdtDescriptor descriptor, uint32_t eip);

/** @brief Whether SS may be loaded with the descriptor: present writable data at DPL 3 */
bool ldt_stack_loadable(LdtDescriptor descriptor);

/** @brief Whether DS, ES, FS or GS may be loaded with it: present data, or readable code, at DPL 3
 */
bool ldt_data_loadable(LdtDescriptor descriptor);

#ifdef __cplusplus
}
#endif

#endif /* _LDT_CHECK_H_ */
