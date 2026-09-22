/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32_registry.h"

#include <stddef.h>

#include "syscall_limits.h"

#define GDI32_NAME(name, arg_bytes) #name,
#define GDI32_ARG_BYTES(name, arg_bytes) arg_bytes,
#define GDI32_CHECK(name, arg_bytes)                                                               \
    _Static_assert((arg_bytes) % 4 == 0 && (arg_bytes) <= SYSCALL_MAX_ARG_BYTES,                   \
                   #name " takes whole stack slots the gate can copy");

static const char *const names[] = {GDI32_EXPORTS(GDI32_NAME)};
static const uint8_t arg_bytes[] = {GDI32_EXPORTS(GDI32_ARG_BYTES)};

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
