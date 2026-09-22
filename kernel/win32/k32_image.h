/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _K32_IMAGE_H_
#define _K32_IMAGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "sysdll_image.h"

/*
 * The synthetic KERNEL32.DLL every program sees (protected-runtime spec §8.2,
 * PRABI-1 §2), built by the generic system-DLL builder (sysdll_image.h) at the
 * address Windows 95's own KERNEL32 occupied. Its syscall IDs are the
 * registry's positions, from 0 (ADR-057).
 */
#define K32_IMAGE_BASE 0xBFF70000U

#define K32_IMAGE_ALIGNMENT SYSDLL_IMAGE_ALIGNMENT
#define K32_IMAGE_MAX_SIZE SYSDLL_IMAGE_MAX_SIZE
#define K32_IMAGE_THUNK_RVA SYSDLL_IMAGE_THUNK_RVA
#define K32_IMAGE_THUNK_SIZE SYSDLL_IMAGE_THUNK_SIZE
#define K32_IMAGE_SYSCALL_VECTOR SYSDLL_IMAGE_SYSCALL_VECTOR

/*
 * After the last thunk comes code that is not exported, handed to the builder
 * as bytes: the user-mode process startup (user_startup.h).
 */

typedef enum
{
    K32ImageOk,
    K32ImageTooSmall
} k32_image_error_t;

/**
 * @brief KERNEL32 as the system-DLL builder sees it
 *
 * @param user_code The startup code to place after the thunks
 * @param user_code_size Its size in bytes
 */
SysDllImage k32_image_describe(const uint8_t *user_code, uint32_t user_code_size);

/**
 * @brief Build the image, headers and all, from the KERNEL32 registry
 *
 * The export table names every registered function, sorted as the format
 * requires, and function i is the thunk for syscall ID i.
 *
 * @param[out] image Receives the image; every byte up to the size is written
 * @param capacity Bytes available at image
 * @param user_code Code placed right after the thunks, not exported
 * @param user_code_size Its size in bytes
 * @param[out] size_out Receives SizeOfImage
 * @return K32ImageOk, or K32ImageTooSmall when capacity cannot hold it
 */
k32_image_error_t k32_image_build(uint8_t *image, uint32_t capacity, const uint8_t *user_code,
                                  uint32_t user_code_size, uint32_t *size_out);

/**
 * @brief The address a program calls for a syscall ID
 */
uint32_t k32_image_thunk_address(uint32_t id);

/**
 * @brief Where a byte of the unexported code ends up
 *
 * @param offset Offset into the code handed to the builder
 */
uint32_t k32_image_user_code_address(uint32_t offset);

#ifdef __cplusplus
}
#endif

#endif /* _K32_IMAGE_H_ */
