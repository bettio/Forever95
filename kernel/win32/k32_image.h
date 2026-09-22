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

#include "vm.h"

/*
 * The synthetic KERNEL32.DLL every program sees (protected-runtime spec §8.2,
 * PRABI-1 §2). It is a real PE image at the address Windows 95's own KERNEL32
 * occupied, and it contains no implementation at all: each export is a thunk
 * that enters the kernel through the syscall gate.
 */
#define K32_IMAGE_BASE 0xBFF70000U

/*
 * The mapped image is also a valid file: both alignments are one page, so
 * every section's raw bytes sit at its RVA and the validator reads the image
 * as it would read the file.
 */
#define K32_IMAGE_ALIGNMENT 0x1000U

/* Room for four pages, far more than the registry needs; the build checks. */
#define K32_IMAGE_MAX_SIZE 0x4000U

/*
 * Each thunk is `mov eax, id; int 0x30; ret n` (ret with no operand when
 * n is 0) in a slot of its own, padded with int3, starting the only section.
 */
#define K32_IMAGE_THUNK_RVA K32_IMAGE_ALIGNMENT
#define K32_IMAGE_THUNK_SIZE 16U

/*
 * After the last thunk comes code that is not exported, handed to the builder
 * as bytes: the user-mode process startup (user_startup.h).
 */

/* PRABI-1 §13: the one vector a program may raise. */
#define K32_IMAGE_SYSCALL_VECTOR 0x30U

typedef enum
{
    K32ImageOk,
    K32ImageTooSmall,
    K32ImageNoMemory
} k32_image_error_t;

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

/**
 * @brief Build the image into frames and map it into the kernel's directory
 *
 * Mapped user read-only, in the one table every process directory shares for
 * the system-DLL arena, so the same frames serve every program. Called once at
 * boot, before the first process space is created.
 *
 * @param kernel The kernel's address space
 * @param user_code The unexported code to place after the thunks
 * @param user_code_size Its size in bytes
 * @return K32ImageOk, or why it could not be installed
 */
k32_image_error_t k32_image_install(VmSpace *kernel, const uint8_t *user_code,
                                    uint32_t user_code_size);

#ifdef __cplusplus
}
#endif

#endif /* _K32_IMAGE_H_ */
