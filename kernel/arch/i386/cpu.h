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

#include <stdbool.h>
#include <stdint.h>

/* CR0.PG: paging is on. */
#define CPU_CR0_PAGING 0x80000000U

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
 * @brief Read CR0, the protection and paging controls
 */
static inline uint32_t cpu_read_cr0(void)
{
    uint32_t value;
    __asm__ __volatile__("mov %%cr0, %0" : "=r"(value));

    return value;
}

/**
 * @brief Write CR0
 */
static inline void cpu_write_cr0(uint32_t value)
{
    __asm__ __volatile__("mov %0, %%cr0" : : "r"(value) : "memory");
}

/**
 * @brief Read CR2, the linear address of the last page fault
 */
static inline uint32_t cpu_read_cr2(void)
{
    uint32_t value;
    __asm__ __volatile__("mov %%cr2, %0" : "=r"(value));

    return value;
}

/**
 * @brief Read CR3, the physical address of the active page directory
 */
static inline uint32_t cpu_read_cr3(void)
{
    uint32_t value;
    __asm__ __volatile__("mov %%cr3, %0" : "=r"(value));

    return value;
}

/**
 * @brief Load a page directory, which also discards every cached translation
 */
static inline void cpu_write_cr3(uint32_t value)
{
    __asm__ __volatile__("mov %0, %%cr3" : : "r"(value) : "memory");
}

/**
 * @brief Discard every cached translation
 *
 * By reloading CR3, the only way an 80386 has. INVLPG is an Intel486
 * addition, and the strict profile never depends on it (ADR-053).
 */
static inline void cpu_flush_tlb(void)
{
    cpu_write_cr3(cpu_read_cr3());
}

/**
 * @brief Read the FS selector
 */
static inline uint16_t cpu_read_fs(void)
{
    uint16_t value;

    __asm__ __volatile__("movw %%fs, %0" : "=r"(value));

    return value;
}

/**
 * @brief Read the GS selector
 */
static inline uint16_t cpu_read_gs(void)
{
    uint16_t value;

    __asm__ __volatile__("movw %%gs, %0" : "=r"(value));

    return value;
}

/* EFLAGS.IF: maskable interrupts are delivered. */
#define CPU_EFLAGS_INTERRUPT 0x00000200U

/* EFLAGS.RF: the next instruction's debug faults are suppressed. */
#define CPU_EFLAGS_RESUME 0x00010000U

/**
 * @brief Read EFLAGS
 */
static inline uint32_t cpu_read_eflags(void)
{
    uint32_t value;

    __asm__ __volatile__("pushfl\n\tpopl %0" : "=r"(value));

    return value;
}

/**
 * @brief Enable maskable interrupts on the current CPU
 *
 * Only an interruptible section may do this (ADR-079); cpu_idle() is the
 * other place interrupts come on.
 */
static inline void cpu_enable_interrupts(void)
{
    __asm__ __volatile__("sti" ::: "memory");
}

/**
 * @brief Disable maskable interrupts on the current CPU
 *
 * A compiler barrier too, so nothing the section protects is moved out above it.
 */
static inline void cpu_disable_interrupts(void)
{
    __asm__ __volatile__("cli" ::: "memory");
}

/**
 * @brief Keep the compiler from moving memory accesses across this point
 *
 * For stores another thread reads in their order, on this one CPU: once they
 * are emitted in order, the processor keeps it (ADR-353).
 */
static inline void cpu_compiler_barrier(void)
{
    __asm__ __volatile__("" ::: "memory");
}

/**
 * @brief Whether maskable interrupts are on
 */
static inline bool cpu_interrupts_enabled(void)
{
    return (cpu_read_eflags() & CPU_EFLAGS_INTERRUPT) != 0;
}

/**
 * @brief Turn interrupts off for a step that must not be interrupted
 *
 * Callable whether they are on or off, so a step nests in another or in an
 * interrupt gate's handler alike.
 *
 * @return What cpu_interrupts_restore() needs to put them back as they were
 */
static inline uint32_t cpu_interrupts_save(void)
{
    uint32_t flags;

    __asm__ __volatile__("pushfl\n\t"
                         "popl %0\n\t"
                         "cli"
                         : "=r"(flags)
                         :
                         : "memory");

    return flags;
}

/**
 * @brief End a step begun by cpu_interrupts_save()
 *
 * @param flags What cpu_interrupts_save() returned
 */
static inline void cpu_interrupts_restore(uint32_t flags)
{
    if ((flags & CPU_EFLAGS_INTERRUPT) != 0) {
        __asm__ __volatile__("sti" ::: "memory");
    }
}

/**
 * @brief Halt the CPU until the next interrupt
 */
static inline void cpu_halt(void)
{
    __asm__ __volatile__("hlt");
}

/**
 * @brief Wait with interrupts on until one arrives, then turn them off again
 *
 * The instruction after STI still runs with interrupts off, so an interrupt
 * that became pending just before cannot slip in between and leave HLT
 * waiting for the one after it.
 */
static inline void cpu_idle(void)
{
    __asm__ __volatile__("sti\n\t"
                         "hlt\n\t"
                         "cli" ::
                             : "memory");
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
