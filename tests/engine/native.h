/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ENGINE_NATIVE_H_
#define _ENGINE_NATIVE_H_

/*
 * This machine's own processor as the measure of an engine: code of ours, in
 * 16-bit and 32-bit segments at privilege 3, over a descriptor table that
 * Linux gives a process (modify_ldt). It runs until its first fault, and the
 * signal that Linux makes of that has the registers, the vector, the error
 * code and the address, just as our kernel hands them to a host.
 */

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where the guest's memory is, by linear address: the same at every run. */
#define NATIVE_BASE 0x10000000U
#define NATIVE_SIZE 0x00030000U
#define NATIVE_CODE_SIZE 0x00010000U
#define NATIVE_PAGE 0x1000U

/*
 * The upper half of ESP with a 16-bit stack, which IRET cannot load there: it
 * keeps what the launch's own stack pointer had.
 */
#define NATIVE_ESP_HIGH 0x0FE00000U

/* The vector of a run that had not come to a fault after some hundredths of a second. */
#define NATIVE_ENDLESS 0x100U

/**
 * @brief Get ready to run code natively
 *
 * @return The guest's memory, NATIVE_SIZE bytes at NATIVE_BASE, or NULL where
 *         this machine cannot: no x86-64, no Linux, or no such segments
 */
uint8_t *native_start(void);

/** @brief Give back what native_start() took. */
void native_end(void);

/**
 * @brief Put a code or data segment of privilege 3 in the table
 *
 * Linux marks each as accessed already, and takes no conforming code.
 */
bool native_segment(uint32_t index, CpuDescriptor descriptor);

/**
 * @brief Let the guest's page at @p linear be read, be written too, or neither
 *
 * What is run comes from NATIVE_CODE_SIZE bytes at the start alone: elsewhere
 * a guest's own data could be a system call.
 */
void native_page(uint32_t linear, bool readable, bool writable);

/**
 * @brief Run guest code from @p regs until it faults
 *
 * Its segment registers must hold what can be loaded, and its code must never
 * make a system call.
 *
 * @param[in,out] regs What it starts from, then where the fault left it
 * @param[out] event The fault; @p event->address is the page fault's alone
 */
void native_run(GuestRegs *regs, CpuEvent *event);

#ifdef __cplusplus
}
#endif

#endif /* _ENGINE_NATIVE_H_ */
