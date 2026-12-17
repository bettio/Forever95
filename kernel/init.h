/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INIT_H_
#define _INIT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"
#include "boot_objects.h"
#include "cpu_vme.h"
#include "phys.h"

/**
 * @brief Receives the outcome of each named step of kernel bring-up
 *
 * The test kernel prints these as check markers; a kernel without the test
 * controller only needs to hear about failures.
 *
 * @param name Stable name of the step, for example "gdt"
 * @param passed Whether the step succeeded
 */
typedef void (*kernel_init_report_t)(const char *name, bool passed);

/*
 * The state bring-up hands on to whatever runs programs. It has one owner,
 * the entry point, and is handed over rather than reached for (AVMCCS-A005).
 */
typedef struct
{
    BootInfo boot_info;
    PhysAllocator allocator;
    BootObjectCatalog catalog;
} KernelBoot;

/**
 * @brief Bring the machine up to the point where programs can be run
 *
 * Installs the descriptor tables and interrupt handling, starts the timer,
 * reads the Multiboot information, builds the physical allocator and the boot
 * object catalog, builds and installs the kernel address space with KERNEL32
 * in it, and enables paging. A failure the kernel cannot continue from
 * panics; every other step is reported and bring-up carries on.
 *
 * @param multiboot_magic The magic value the boot loader left in EAX
 * @param multiboot_info_addr The physical address of its information block
 * @param report Called once per named step, in bring-up order
 * @param boot Receives the boot state; too large for the kernel stack
 */
void kernel_init(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                 kernel_init_report_t report, KernelBoot *boot);

/**
 * @brief Copy the last word of the Multiboot command line
 *
 * The two boot paths disagree about the command line: GRUB passes only what
 * was written after the image name, while QEMU's direct Multiboot loader puts
 * the image name first. A word never contains a space, so the last one reads
 * the same on both.
 *
 * @param multiboot_magic The magic value the boot loader left in EAX
 * @param multiboot_info_addr The physical address of its information block
 * @param[out] out Receives the word, or an empty string if there is none
 * @param out_size Capacity of out in bytes, at least 1
 */
void kernel_command_last_word(uint32_t multiboot_magic, uint32_t multiboot_info_addr, char out[],
                              size_t out_size);

/**
 * @brief Say whether one word of the Multiboot command line is exactly word
 *
 * @param multiboot_magic The magic value the boot loader left in EAX
 * @param multiboot_info_addr The physical address of its information block
 * @param word The word to look for, without spaces
 * @return true if the command line holds it as a whole word
 */
bool kernel_command_has_word(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                             const char *word);

/**
 * @brief What the boot found when it turned VME off (ADR-400)
 *
 * @return CpuVmeUnchecked before kernel_init got there
 */
cpu_vme_t kernel_vme_at_boot(void);

#ifdef __cplusplus
}
#endif

#endif /* _INIT_H_ */
