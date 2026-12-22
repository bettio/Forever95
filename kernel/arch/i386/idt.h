/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _IDT_H_
#define _IDT_H_

#ifdef __cplusplus
extern "C" {
#endif

/** Vectors the CPU reserves for exceptions. */
#define IDT_CPU_EXCEPTION_VECTORS 32

/** Breakpoint vector, raised by int3. */
#define IDT_VECTOR_BREAKPOINT 3

/** What loading CS or a data segment register with a segment that is not present raises, and SS. */
#define IDT_VECTOR_NOT_PRESENT 11
#define IDT_VECTOR_STACK_FAULT 12

/** General protection, which a selector the processor refuses raises. */
#define IDT_VECTOR_GENERAL_PROTECTION 13

/*
 * The one gate a program may raise itself (PRABI-1 §8, §13): F95SC-1, the
 * way every system DLL thunk enters the kernel. Private to Forever95 and not
 * NT's syscall ABI.
 */
#define IDT_SYSCALL_VECTOR 0x30

#ifndef __ASSEMBLER__

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

typedef void (*idt_syscall_handler_t)(TrapFrame *frame);

typedef void (*idt_user_return_handler_t)(TrapFrame *frame);

typedef void (*idt_user_entry_handler_t)(void);

typedef void (*idt_kernel_interrupt_handler_t)(void);

/*
 * Returns only once the fault has been handed to the program's own frames,
 * the frame sent on to them; otherwise it ends whatever was running there.
 */
typedef void (*idt_user_fault_handler_t)(TrapFrame *frame, uint32_t cr2);

/**
 * @brief Install handlers for the CPU exception vectors
 */
void idt_init(void);

/**
 * @brief Check that the CPU is using the descriptor table this kernel built
 */
bool idt_is_installed(void);

/**
 * @brief Arrange for the next occurrence of one vector to be treated as a test
 *
 * The exception is reported as a passing check and execution resumes, instead
 * of being reported as a fault and terminating. Only traps whose handler can
 * safely return, such as a breakpoint, may be expected this way.
 *
 * @param vector Vector to expect once
 */
void idt_expect_exception(uint32_t vector);

/**
 * @brief The trap frame the last expected exception arrived with
 *
 * @param frame_out Receives a copy of the frame
 * @return false if the expected exception has not happened
 */
bool idt_expected_frame(TrapFrame *frame_out);

/**
 * @brief Name the function that serves the syscall gate
 *
 * The gate is installed by idt_init whatever the handler, and raising it with
 * no handler named is reported like any unexpected exception. The handler
 * reads its arguments from the frame and leaves its result in the frame's EAX,
 * which the return from the gate restores.
 *
 * @param handler Called with the frame of every INT 30h
 */
void idt_set_syscall_handler(idt_syscall_handler_t handler);

/**
 * @brief Name the function that takes over an exception raised in ring 3
 *
 * An exception in ring 0 is the kernel's own failure and stays fatal. One
 * raised by a program is that program's, and goes to this handler instead,
 * which returns only once the fault has been handed to the program's own
 * frames (ADR-265).
 *
 * @param handler Called with the frame and, for a page fault, CR2
 */
void idt_set_user_fault_handler(idt_user_fault_handler_t handler);

#ifdef CONFIG_VM86
/**
 * @brief Name the virtual-8086 monitor, which takes every fault raised in that mode (ADR-270)
 *
 * It returns once it has emulated the instruction in the frame; otherwise the
 * run that entered the mode returns instead.
 */
void idt_set_v86_fault_handler(idt_user_fault_handler_t handler);

#endif

/**
 * @brief Name the function every entry from ring 3 or virtual-8086 mode that
 *        is not an interrupt goes through first
 *
 * Called before the gate or the fault is served, once CR2 has been read: it
 * takes the kernel lock (ADR-350), and may switch to another thread first.
 *
 * @param handler Called with nothing: the entry's frame is not its business
 */
void idt_set_user_entry_handler(idt_user_entry_handler_t handler);

/**
 * @brief Name the function every interrupt taken in ring 0 goes through last
 *
 * Called once the interrupt has been served and acknowledged. It may switch
 * to another thread and come back to finish the return later (ADR-352).
 *
 * @param handler Called with nothing
 */
void idt_set_kernel_interrupt_handler(idt_kernel_interrupt_handler_t handler);

/**
 * @brief Name the function every return to ring 3 or virtual-8086 mode goes through
 *
 * Called last, after the gate, the fault or the interrupt has been served and
 * with the frame the program is about to resume from. It may switch to another
 * thread and come back to finish the return later, or, for a virtual-8086
 * frame, not come back at all: the monitor ends a timed run there (ADR-303).
 *
 * @param handler Called with every frame about to return to ring 3 or virtual-8086 mode
 */
void idt_set_user_return_handler(idt_user_return_handler_t handler);

/**
 * @brief Spell out a page fault's error code and address on the log
 *
 * The PAGE_FAULT line the fault report prints, for a handler that reports a
 * program's page fault itself.
 */
void idt_report_page_fault(const TrapFrame *frame, uint32_t cr2);

#endif /* __ASSEMBLER__ */

#ifdef __cplusplus
}
#endif

#endif /* _IDT_H_ */
