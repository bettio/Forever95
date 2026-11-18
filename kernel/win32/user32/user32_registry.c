/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32_registry.h"

#include <stddef.h>

#include "syscall_limits.h"
#include "sysdll_image.h"
#include "user32_code.h"

#define USER32_NAME(name, arg_bytes, ordinal) #name,
#define USER32_ARG_BYTES(name, arg_bytes, ordinal) arg_bytes,
#define USER32_ORDINAL(name, arg_bytes, ordinal) ordinal,
#define USER32_CHECK(name, arg_bytes, ordinal)                                                     \
    _Static_assert((arg_bytes) % 4 == 0 && (arg_bytes) <= SYSCALL_MAX_ARG_BYTES,                   \
                   #name " takes whole stack slots the gate can copy");                            \
    _Static_assert((ordinal) >= USER32_REGISTRY_ORDINAL_BASE &&                                    \
                       (ordinal) < USER32_REGISTRY_ORDINAL_BASE + USER32_REGISTRY_ORDINALS,        \
                   #name " has one of Windows 95's ordinals");

static const char *const names[] = {USER32_EXPORTS(USER32_NAME)};
static const uint8_t arg_bytes[] = {USER32_EXPORTS(USER32_ARG_BYTES)};
static const uint16_t ordinals[] = {USER32_EXPORTS(USER32_ORDINAL)};

USER32_EXPORTS(USER32_CHECK)

/*
 * Windows 95 exports IsDialogMessage at #341, which is IsDialogMessageA, #342,
 * again.
 */
static const SysDllAlias aliases[] = {
    {"IsDialogMessage", 341, User32IndexIsDialogMessageA},
};

uint32_t user32_registry_count(void)
{
    return (uint32_t) (sizeof(names) / sizeof(names[0]));
}

const char *user32_registry_name(uint32_t index)
{
    return index < user32_registry_count() ? names[index] : NULL;
}

uint32_t user32_registry_arg_bytes(uint32_t index)
{
    return index < user32_registry_count() ? arg_bytes[index] : 0;
}

uint32_t user32_registry_ordinal(uint32_t index)
{
    return index < user32_registry_count() ? ordinals[index] : 0;
}

const SysDllAlias *user32_registry_aliases(uint32_t *count_out)
{
    *count_out = (uint32_t) (sizeof(aliases) / sizeof(aliases[0]));

    return aliases;
}

uint32_t user32_registry_user_entry(uint32_t index)
{
    switch (index) {
    case User32IndexDispatchMessageA:
        return USER32_CODE_DISPATCH_MESSAGE;
    case User32IndexIsDialogMessageA:
        return USER32_CODE_IS_DIALOG_MESSAGE;
    case User32IndexCallWindowProcA:
        return USER32_CODE_CALL_WINDOW_PROC;
    case User32IndexwsprintfA:
        return USER32_CODE_WSPRINTF;
    default:
        return SYSDLL_IMAGE_THUNKED;
    }
}
