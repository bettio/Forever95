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
 * Selector values are internal Forever95 ABI, frozen by PRABI-1 section 4.
 * Code outside the architecture layer refers to them through these names,
 * never as literals, assembly included. The ring 3 selectors carry their
 * requested privilege level, so they are the values a program's segment
 * registers hold.
 */
#define GDT_SELECTOR_NULL 0x00
#define GDT_SELECTOR_KERNEL_CODE 0x08
#define GDT_SELECTOR_KERNEL_DATA 0x10
#define GDT_SELECTOR_USER_CODE 0x1B
#define GDT_SELECTOR_USER_DATA 0x23
#define GDT_SELECTOR_TASK_STATE 0x28
#define GDT_SELECTOR_THREAD_DATA 0x33

/*
 * The descriptor of the running process's own descriptor table, when it has
 * one: a system descriptor the switch rewrites, never loaded by a program
 * (ADR-267). Appended after PRABI-1's six, which stay as they are.
 */
#define GDT_SELECTOR_LDT 0x38

/*
 * The BIOS's data area, 400h on, where Windows 95 has it for every program: a
 * DOS extender's code loads 0040h without asking anyone (ADR-337). It reaches
 * what is mapped there, which is nothing but in a process with a low megabyte.
 */
#define GDT_SELECTOR_BIOS_DATA 0x40

/** The privilege level a selector requests, in its low two bits. */
#define GDT_SELECTOR_RPL_MASK 3U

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
 * @brief Install the task-state segment and load the task register with it
 *
 * The only use of the segment is the ring 0 stack the CPU switches to when a
 * program enters the kernel; there is no hardware task switching.
 *
 * @param base Linear address of the segment
 * @param size Its size in bytes
 */
void gdt_install_task_state(uint32_t base, uint32_t size);

/**
 * @brief Point the LDT's descriptor at a process's own table and load LDTR from it
 *
 * A size of 0 empties the descriptor and loads no table (ADR-267).
 */
void gdt_set_local_table(uint32_t base, uint32_t size);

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
