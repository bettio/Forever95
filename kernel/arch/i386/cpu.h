/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CPU_H_
#define _CPU_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Read the current stack pointer
 */
static inline uint32_t cpu_stack_pointer(void)
{
    uint32_t esp;
    __asm__ __volatile__("mov %%esp, %0" : "=r"(esp));

    return esp;
}

/**
 * @brief Disable maskable interrupts on the current CPU
 */
static inline void cpu_disable_interrupts(void)
{
    __asm__ __volatile__("cli");
}

/**
 * @brief Halt the CPU until the next interrupt
 */
static inline void cpu_halt(void)
{
    __asm__ __volatile__("hlt");
}

/**
 * @brief Stop executing permanently
 *
 * Interrupts are disabled before halting, so no interrupt can resume execution.
 */
__attribute__((noreturn)) static inline void cpu_halt_forever(void)
{
    for (;;) {
        cpu_disable_interrupts();
        cpu_halt();
    }
}

#ifdef __cplusplus
}
#endif

#endif /* _CPU_H_ */
