/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SYSDLL_IMAGE_H_
#define _SYSDLL_IMAGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * A synthetic system DLL: a real PE image at the address Windows 95's own DLL
 * occupied, holding no implementation. Its exports are thunks into the syscall
 * gate, or code placed after them that runs in the program's own mode
 * (ADR-057, ADR-072).
 *
 * The mapped image is also a valid file: both alignments are one page, so
 * every section's raw bytes sit at its RVA and the validator reads the image
 * as it would read the file.
 */
#define SYSDLL_IMAGE_ALIGNMENT 0x1000U

/* Room for four pages, far more than any registry needs; the build checks. */
#define SYSDLL_IMAGE_MAX_SIZE 0x4000U

/*
 * Each thunk is `mov eax, id; int 0x30; ret n` (ret with no operand when n is
 * 0) in a slot of its own, padded with int3, starting the only section.
 */
#define SYSDLL_IMAGE_THUNK_RVA SYSDLL_IMAGE_ALIGNMENT
#define SYSDLL_IMAGE_THUNK_SIZE 16U

/* PRABI-1 §13: the one vector a program may raise. */
#define SYSDLL_IMAGE_SYSCALL_VECTOR 0x30U

/* An export whose code is its thunk rather than a place in the user code. */
#define SYSDLL_IMAGE_THUNKED 0xFFFFFFFFU

/* Bounds the sort's scratch array, which lives on the stack. */
#define SYSDLL_IMAGE_MAX_EXPORTS 192U

typedef enum
{
    SysDllImageOk,
    SysDllImageTooSmall,
    SysDllImageNoMemory
} sysdll_image_error_t;

/*
 * What one system DLL is made of. Export i is registered name i; its thunk
 * enters the gate with syscall ID first_id + i, and its address is that thunk
 * unless user_entry says it is a place in the user code instead.
 */
typedef struct SysDllImage
{
    /* The name its export directory gives, spelt as Windows 95 spells it. */
    const char *export_name;
    uint32_t base;
    uint32_t first_id;
    uint32_t count;
    const char *(*name)(uint32_t index);
    uint32_t (*arg_bytes)(uint32_t index);
    /* NULL when every export is a thunk. */
    uint32_t (*user_entry)(uint32_t index);
    /* Code placed right after the thunks, not exported by name. */
    const uint8_t *user_code;
    uint32_t user_code_size;
} SysDllImage;

/**
 * @brief Build the image, headers and all
 *
 * The export table names every registered function, sorted as the format
 * requires, and function i is export i.
 *
 * @param dll What to build
 * @param[out] image Receives the image; every byte up to the size is written
 * @param capacity Bytes available at image
 * @param[out] size_out Receives SizeOfImage
 * @return SysDllImageOk, or SysDllImageTooSmall when capacity cannot hold it
 */
sysdll_image_error_t sysdll_image_build(const SysDllImage *dll, uint8_t *image, uint32_t capacity,
                                        uint32_t *size_out);

/**
 * @brief The address of export index's thunk
 */
uint32_t sysdll_image_thunk_address(const SysDllImage *dll, uint32_t index);

/**
 * @brief Where a byte of the user code ends up
 *
 * @param offset Offset into the code handed to the builder
 */
uint32_t sysdll_image_user_code_address(const SysDllImage *dll, uint32_t offset);

/**
 * @brief The address a program calls for export index
 */
uint32_t sysdll_image_export_address(const SysDllImage *dll, uint32_t index);

/**
 * @brief Find an export by name
 *
 * Exported names are matched exactly, as the loader matches them (ADR-014).
 *
 * @param[out] index_out Receives the export's index when found
 * @return true when the DLL exports the name
 */
bool sysdll_image_find(const SysDllImage *dll, const char *name, uint32_t *index_out);

#ifdef __cplusplus
}
#endif

#endif /* _SYSDLL_IMAGE_H_ */
