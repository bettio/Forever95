/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32_registry.h"

#include <stddef.h>

#include "syscall_limits.h"

#define GDI32_NAME(name, arg_bytes, ordinal) #name,
#define GDI32_ARG_BYTES(name, arg_bytes, ordinal) arg_bytes,
#define GDI32_ORDINAL(name, arg_bytes, ordinal) ordinal,
#define GDI32_CHECK(name, arg_bytes, ordinal)                                                      \
    _Static_assert((arg_bytes) % 4 == 0 && (arg_bytes) <= SYSCALL_MAX_ARG_BYTES,                   \
                   #name " takes whole stack slots the gate can copy");                            \
    _Static_assert((ordinal) >= GDI32_REGISTRY_ORDINAL_BASE &&                                     \
                       (ordinal) < GDI32_REGISTRY_ORDINAL_BASE + GDI32_REGISTRY_ORDINALS,          \
                   #name " has one of Windows 95's ordinals");

static const char *const names[] = {GDI32_EXPORTS(GDI32_NAME)};
static const uint8_t arg_bytes[] = {GDI32_EXPORTS(GDI32_ARG_BYTES)};
static const uint16_t ordinals[] = {GDI32_EXPORTS(GDI32_ORDINAL)};

GDI32_EXPORTS(GDI32_CHECK)

uint32_t gdi32_registry_count(void)
{
    return (uint32_t) (sizeof(names) / sizeof(names[0]));
}

const char *gdi32_registry_name(uint32_t index)
{
    return index < gdi32_registry_count() ? names[index] : NULL;
}

uint32_t gdi32_registry_arg_bytes(uint32_t index)
{
    return index < gdi32_registry_count() ? arg_bytes[index] : 0;
}

uint32_t gdi32_registry_ordinal(uint32_t index)
{
    return index < gdi32_registry_count() ? ordinals[index] : 0;
}
