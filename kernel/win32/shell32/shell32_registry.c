/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "shell32_registry.h"

#include <stddef.h>

#include "syscall_limits.h"
#include "sysdll_image.h"

#define SHELL32_NUMBER(ordinal) ((ordinal) & ~SHELL32_ORDINAL_NO_NAME)

#define SHELL32_NAME(name, arg_bytes, ordinal) #name,
#define SHELL32_ARG_BYTES(name, arg_bytes, ordinal) arg_bytes,
#define SHELL32_ORDINAL(name, arg_bytes, ordinal) ordinal,
#define SHELL32_CHECK(name, arg_bytes, ordinal)                                                    \
    _Static_assert((arg_bytes) % 4 == 0 && (arg_bytes) <= SYSCALL_MAX_ARG_BYTES,                   \
                   #name " takes whole stack slots the gate can copy");                            \
    _Static_assert(SHELL32_NUMBER(ordinal) >= SHELL32_REGISTRY_ORDINAL_BASE &&                     \
                       SHELL32_NUMBER(ordinal) <                                                   \
                           SHELL32_REGISTRY_ORDINAL_BASE + SHELL32_REGISTRY_ORDINALS,              \
                   #name " has one of Windows 95's ordinals");

static const char *const names[] = {SHELL32_EXPORTS(SHELL32_NAME)};
static const uint8_t arg_bytes[] = {SHELL32_EXPORTS(SHELL32_ARG_BYTES)};
static const uint32_t ordinals[] = {SHELL32_EXPORTS(SHELL32_ORDINAL)};

SHELL32_EXPORTS(SHELL32_CHECK)

/*
 * The second ordinals Windows 95 gives functions it already exports, each
 * under a name of its own: the same function under the name without its A.
 */
static const SysDllAlias aliases[] = {
    {"DragQueryFile", 44, Shell32IndexDragQueryFileA},
    {"ExtractIconEx", 135, Shell32IndexExtractIconExA},
    {"Shell_NotifyIcon", 249, Shell32IndexShell_NotifyIconA},
    {"SHBrowseForFolder", 208, Shell32IndexSHBrowseForFolderA},
    {"SHGetPathFromIDList", 221, Shell32IndexSHGetPathFromIDListA},
};

uint32_t shell32_registry_count(void)
{
    return (uint32_t) (sizeof(names) / sizeof(names[0]));
}

const char *shell32_registry_name(uint32_t index)
{
    return index < shell32_registry_count() ? names[index] : NULL;
}

uint32_t shell32_registry_arg_bytes(uint32_t index)
{
    return index < shell32_registry_count() ? arg_bytes[index] : 0;
}

uint32_t shell32_registry_ordinal(uint32_t index)
{
    return index < shell32_registry_count() ? SHELL32_NUMBER(ordinals[index]) : 0;
}

bool shell32_registry_named(uint32_t index)
{
    return index < shell32_registry_count() && (ordinals[index] & SHELL32_ORDINAL_NO_NAME) == 0;
}

const SysDllAlias *shell32_registry_aliases(uint32_t *count_out)
{
    *count_out = (uint32_t) (sizeof(aliases) / sizeof(aliases[0]));

    return aliases;
}
