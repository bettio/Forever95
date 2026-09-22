/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL_CONTEXT_H_
#define _KERNEL_CONTEXT_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Byte offsets of the saved kernel context (PRABI-1 section 7), used by
 * context.S and asserted against the structure below.
 */
#define KERNEL_CONTEXT_EDI 0
#define KERNEL_CONTEXT_ESI 4
#define KERNEL_CONTEXT_EBX 8
#define KERNEL_CONTEXT_EBP 12
#define KERNEL_CONTEXT_ESP 16
#define KERNEL_CONTEXT_EIP 20
#define KERNEL_CONTEXT_SIZE 24

#ifndef __ASSEMBLER__

#include <stddef.h>
#include <stdint.h>

/*
 * Only what the C calling convention makes a callee keep, plus where to carry
 * on: a switch is always an ordinary call, so everything else is already the
 * caller's to lose.
 */
typedef struct
{
    uint32_t edi;
    uint32_t esi;
    uint32_t ebx;
    uint32_t ebp;
    uint32_t esp;
    uint32_t eip;
} KernelContext;

_Static_assert(offsetof(KernelContext, edi) == KERNEL_CONTEXT_EDI, "kernel context edi");
_Static_assert(offsetof(KernelContext, esi) == KERNEL_CONTEXT_ESI, "kernel context esi");
_Static_assert(offsetof(KernelContext, ebx) == KERNEL_CONTEXT_EBX, "kernel context ebx");
_Static_assert(offsetof(KernelContext, ebp) == KERNEL_CONTEXT_EBP, "kernel context ebp");
_Static_assert(offsetof(KernelContext, esp) == KERNEL_CONTEXT_ESP, "kernel context esp");
_Static_assert(offsetof(KernelContext, eip) == KERNEL_CONTEXT_EIP, "kernel context eip");
_Static_assert(sizeof(KernelContext) == KERNEL_CONTEXT_SIZE, "kernel context size");

/**
 * @brief Save the running context into from and resume to
 *
 * Returns when something later switches back to from, as if the call had
 * just returned. A context that has never run starts at its eip with its esp,
 * which must point at a return slot the code there never returns through.
 */
void context_switch(KernelContext *from, const KernelContext *to);

#endif /* __ASSEMBLER__ */

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL_CONTEXT_H_ */
