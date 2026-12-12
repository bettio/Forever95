/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SYSCALL_H_
#define _SYSCALL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "trap_frame.h"

/*
 * Syscall IDs are split into namespaces of 0x1000 each, one per system DLL
 * (PRABI-1 §14): KERNEL32 from 0x0000, USER32 from 0x1000, GDI32 from
 * 0x2000, SHELL32 from 0x3000, COMDLG32 from 0x4000 and ADVAPI32 from
 * 0x5000. A build without the GUI answers KERNEL32's and ADVAPI32's; the
 * other four keep their IDs, with nothing behind them. COMDLG32's is empty
 * in every build, and never given to anything else: the DLL is ring 3 code
 * (ADR-237).
 */
#define SYSCALL_NAMESPACE_SIZE 0x1000U

/*
 * The last namespace is Forever95's own: calls the startup code makes that no
 * DLL exports (user_startup.h, ADR-058).
 */
#define SYSCALL_PRIVATE_NAMESPACE 0xFU

/**
 * @brief Serve one INT 30h (F95SC-1)
 *
 * EAX holds the syscall ID, and the arguments are on the caller's stack just
 * above the thunk's return address, as __stdcall left them. They are copied
 * out through the caller's own page tables, the body is called with the copy,
 * and its result is left in the frame's EAX. Every other register comes back
 * as it was. The stack is left alone: the thunk's ret removes the arguments.
 *
 * An ID no function answers to, or a stack the program could not read, is the
 * program's mistake and stops it; nothing is ever called through a slot that
 * was not checked.
 *
 * @param frame The frame the gate built
 */
void syscall_dispatch(TrapFrame *frame);

/**
 * @brief The frame of the call the gate is serving
 *
 * For a body that has to change where the thread goes when it leaves the
 * gate, which is what ExitProcess does when DLLs have to hear it.
 *
 * @return The frame, or NULL outside the gate
 */
TrapFrame *syscall_frame(void);

/** Where the calls the gate served since boot came from. */
typedef struct
{
    /* From ring 3, each on its thread's kernel stack as the TSS names it. */
    uint32_t from_user;
    /* From ring 0, which only the kernel's own code can be. */
    uint32_t from_kernel;
    /* From ring 3 but with the frame anywhere else: a stack the TSS did not name. */
    uint32_t off_kernel_stack;
    /* From ring 3 with the program's FS or GS still loaded in the kernel. */
    uint32_t with_program_segments;
    /* From ring 3 and served without the kernel lock (ADR-350). */
    uint32_t without_lock;
} SyscallOrigins;

/**
 * @brief Let a program use SYSCALL_KERNEL_PROBE
 *
 * Only a test controller allows it. Otherwise the call stops the program like
 * any unknown ID.
 */
void syscall_allow_kernel_probe(bool allowed);

/**
 * @brief Let a program use SYSCALL_COPY_PROBE
 *
 * Only the test that measures copy lifetimes allows it; otherwise the call
 * stops the program like any unknown ID.
 */
void syscall_allow_copy_probe(bool allowed);

#ifdef CONFIG_GUI
/**
 * @brief Let a program make a GUI operation break its synchronization class
 *
 * For the test controller only: with it allowed, SYSCALL_GUI_CLASS_PROBE
 * reaches the gateway, which has to stop the kernel (ADR-072).
 */
void syscall_allow_gui_class_probe(bool allowed);
#endif

/**
 * @brief Let a program park its thread through SYSCALL_CONTROLLER_YIELD
 *
 * Only a test controller that resumes what parks allows it. Otherwise the
 * call stops the program like any unknown ID.
 */
void syscall_allow_yield(bool allowed);

/**
 * @brief Where every call through the gate came from, private calls included
 */
SyscallOrigins syscall_origins(void);

/**
 * @brief How many calls the gate has served since boot
 *
 * Read either side of a program's run, it says whether the program's calls
 * went through the gate at all.
 */
uint32_t syscall_dispatch_count(void);

#ifdef __cplusplus
}
#endif

#endif /* _SYSCALL_H_ */
