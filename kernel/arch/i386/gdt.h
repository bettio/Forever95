/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GDT_H_
#define _GDT_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Selector values are internal Forever95 ABI. Code outside the architecture layer
 * refers to them through these names, never as literals, assembly included.
 */
#define GDT_SELECTOR_NULL 0x00
#define GDT_SELECTOR_KERNEL_CODE 0x08
#define GDT_SELECTOR_KERNEL_DATA 0x10
#define GDT_SELECTOR_THREAD_DATA 0x18

#ifndef __ASSEMBLER__

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Install the kernel's own descriptor table and reload every selector
 *
 * The bootloader's descriptors are borrowed state that may be reclaimed, so
 * the kernel stops depending on them before doing anything else.
 */
void gdt_init(void);

/**
 * @brief Point the FS thread-data descriptor at a Win32 thread block
 *
 * Applications reach their thread block through FS, so its base moves when a
 * thread is created. Until then the descriptor is present but spans nothing.
 *
 * @param base Linear address of the thread block
 * @param size Bytes that must be addressable through the selector
 */
void gdt_set_thread_data(uint32_t base, uint32_t size);

/**
 * @brief Load FS with the thread-data selector
 *
 * Separate from installing the descriptor because the two happen at different
 * times: the descriptor is written when a thread block exists, and FS is
 * loaded when execution is about to depend on it.
 */
void gdt_load_thread_selector(void);

/**
 * @brief Load FS with the null selector
 *
 * For a switch whose trap frame is meant to load FS, so that nothing else can
 * be what the thread ends up with.
 */
void gdt_clear_thread_selector(void);

/**
 * @brief Check that the CPU is using the descriptor table this kernel built
 *
 * Reads the table register back rather than trusting the write, which is what
 * makes this worth asserting in a test.
 */
bool gdt_is_installed(void);

#endif /* __ASSEMBLER__ */

#ifdef __cplusplus
}
#endif

#endif /* _GDT_H_ */
