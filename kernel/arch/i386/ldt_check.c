/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ldt_check.h"

/* The high doubleword's fields (Intel SDM vol. 3, section 3.4.5). */
#define DESCRIPTOR_WRITABLE 0x00000200U
#define DESCRIPTOR_READABLE 0x00000200U
#define DESCRIPTOR_CODE 0x00000800U
#define DESCRIPTOR_CODE_OR_DATA 0x00001000U
#define DESCRIPTOR_DPL_SHIFT 13U
#define DESCRIPTOR_DPL_MASK 0x00006000U
#define DESCRIPTOR_PRESENT 0x00008000U
#define DESCRIPTOR_LIMIT_HIGH_MASK 0x000F0000U
#define DESCRIPTOR_GRANULAR 0x00800000U

static bool is_code(LdtDescriptor descriptor)
{
    return (descriptor.high & DESCRIPTOR_CODE) != 0;
}

uint32_t ldt_descriptor_base(LdtDescriptor descriptor)
{
    return (descriptor.low >> 16) | ((descriptor.high & 0xFFU) << 16) |
           (descriptor.high & 0xFF000000U);
}

uint32_t ldt_descriptor_limit(LdtDescriptor descriptor)
{
    uint32_t limit = (descriptor.low & 0xFFFFU) | (descriptor.high & DESCRIPTOR_LIMIT_HIGH_MASK);

    if ((descriptor.high & DESCRIPTOR_GRANULAR) != 0) {
        limit = (limit << 12) | 0xFFFU;
    }

    return limit;
}

bool ldt_descriptor_allowed(LdtDescriptor descriptor)
{
    return (descriptor.high & DESCRIPTOR_CODE_OR_DATA) != 0 &&
           ((descriptor.high & DESCRIPTOR_DPL_MASK) >> DESCRIPTOR_DPL_SHIFT) == 3U;
}

LdtDescriptor ldt_descriptor_as_present(LdtDescriptor descriptor)
{
    descriptor.high |= DESCRIPTOR_PRESENT;

    return descriptor;
}

static bool is_loadable(LdtDescriptor descriptor)
{
    return ldt_descriptor_allowed(descriptor) && (descriptor.high & DESCRIPTOR_PRESENT) != 0;
}

bool ldt_code_loadable(LdtDescriptor descriptor, uint32_t eip)
{
    return is_loadable(descriptor) && is_code(descriptor) &&
           eip <= ldt_descriptor_limit(descriptor);
}

bool ldt_stack_loadable(LdtDescriptor descriptor)
{
    return is_loadable(descriptor) && !is_code(descriptor) &&
           (descriptor.high & DESCRIPTOR_WRITABLE) != 0;
}

bool ldt_data_loadable(LdtDescriptor descriptor)
{
    return is_loadable(descriptor) &&
           (!is_code(descriptor) || (descriptor.high & DESCRIPTOR_READABLE) != 0);
}
