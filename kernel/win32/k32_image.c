/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "k32_image.h"

#include "k32_registry.h"

/* The name Windows 95's own export directory gives. */
#define EXPORT_DLL_NAME "KERNEL32.dll"

SysDllImage k32_image_describe(const uint8_t *user_code, uint32_t user_code_size)
{
    SysDllImage dll = {
        .export_name = EXPORT_DLL_NAME,
        .base = K32_IMAGE_BASE,
        .first_id = 0,
        .count = k32_registry_count(),
        .name = k32_registry_name,
        .arg_bytes = k32_registry_arg_bytes,
        .user_entry = k32_registry_user_entry,
        .user_code = user_code,
        .user_code_size = user_code_size,
        .ordinal = k32_registry_ordinal,
        .named = k32_registry_named,
        .ordinals = K32_REGISTRY_ORDINALS,
    };

    return dll;
}

k32_image_error_t k32_image_build(uint8_t *image, uint32_t capacity, const uint8_t *user_code,
                                  uint32_t user_code_size, uint32_t *size_out)
{
    SysDllImage dll = k32_image_describe(user_code, user_code_size);

    if (sysdll_image_build(&dll, image, capacity, size_out) != SysDllImageOk) {
        return K32ImageTooSmall;
    }

    return K32ImageOk;
}

uint32_t k32_image_thunk_address(uint32_t id)
{
    SysDllImage dll = k32_image_describe(NULL, 0);

    return sysdll_image_thunk_address(&dll, id);
}

uint32_t k32_image_user_code_address(uint32_t offset)
{
    SysDllImage dll = k32_image_describe(NULL, 0);

    return sysdll_image_user_code_address(&dll, offset);
}
