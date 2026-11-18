/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "comdlg32_registry.h"

#include <stddef.h>

#include "syscall_limits.h"
#include "sysdll_image.h"

#define COMDLG32_NAME(name, arg_bytes, ordinal) #name,
#define COMDLG32_ARG_BYTES(name, arg_bytes, ordinal) arg_bytes,
#define COMDLG32_ORDINAL(name, arg_bytes, ordinal) ordinal,
#define COMDLG32_CHECK(name, arg_bytes, ordinal)                                                   \
    _Static_assert((arg_bytes) % 4 == 0 && (arg_bytes) <= SYSCALL_MAX_ARG_BYTES,                   \
                   #name " takes whole stack slots the gate can copy");                            \
    _Static_assert((ordinal) >= COMDLG32_REGISTRY_ORDINAL_BASE &&                                  \
                       (ordinal) < COMDLG32_REGISTRY_ORDINAL_BASE + COMDLG32_REGISTRY_ORDINALS,    \
                   #name " has one of Windows 95's ordinals");

static const char *const names[] = {COMDLG32_EXPORTS(COMDLG32_NAME)};
static const uint8_t arg_bytes[] = {COMDLG32_EXPORTS(COMDLG32_ARG_BYTES)};
static const uint16_t ordinals[] = {COMDLG32_EXPORTS(COMDLG32_ORDINAL)};

COMDLG32_EXPORTS(COMDLG32_CHECK)

/*
 * Windows 95 exports WEP at #20, a name left from 16-bit Windows, at
 * GetFileTitleA's address (#8).
 */
static const SysDllAlias aliases[] = {
    {"WEP", 20, Comdlg32IndexGetFileTitleA},
};

uint32_t comdlg32_registry_count(void)
{
    return (uint32_t) (sizeof(names) / sizeof(names[0]));
}

const char *comdlg32_registry_name(uint32_t index)
{
    return index < comdlg32_registry_count() ? names[index] : NULL;
}

uint32_t comdlg32_registry_arg_bytes(uint32_t index)
{
    return index < comdlg32_registry_count() ? arg_bytes[index] : 0;
}

uint32_t comdlg32_registry_ordinal(uint32_t index)
{
    return index < comdlg32_registry_count() ? ordinals[index] : 0;
}

const SysDllAlias *comdlg32_registry_aliases(uint32_t *count_out)
{
    *count_out = (uint32_t) (sizeof(aliases) / sizeof(aliases[0]));

    return aliases;
}
