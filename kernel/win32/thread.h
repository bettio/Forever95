/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _THREAD_H_
#define _THREAD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/*
 * The layout is fixed by kernel-abi.md section 11 and matches the start of a
 * real Win32 thread information block, which is what makes it safe for code
 * that reads it by offset rather than through any declaration of ours
 * (ADR-013). A shorter arrangement was proposed elsewhere and loses to this
 * one for exactly that reason.
 */
typedef struct
{
    uint32_t exception_list;
    uint32_t stack_high;
    uint32_t stack_low;
    uint32_t last_error;
} Win32ThreadBlock;

_Static_assert(offsetof(Win32ThreadBlock, exception_list) == 0, "FS:[0] is the SEH chain head");
_Static_assert(offsetof(Win32ThreadBlock, stack_high) == 4, "FS:[4] is the stack base");
_Static_assert(offsetof(Win32ThreadBlock, stack_low) == 8, "FS:[8] is the stack limit");
_Static_assert(offsetof(Win32ThreadBlock, last_error) == 12, "FS:[12] is the last error");

/**
 * @brief Build the single Win32 thread and make it reachable through FS
 *
 * @param stack_low Lowest address of the application stack
 * @param stack_high One past its highest address
 */
void thread_init(uint32_t stack_low, uint32_t stack_high);

/**
 * @brief Record the calling thread's last error code
 *
 * Only the entry points the API contract gives an error code for call this. A
 * successful call never clears the field: a program is entitled to read an
 * error it was told about earlier, after any number of calls that worked.
 */
void thread_set_last_error(uint32_t code);

/**
 * @brief The calling thread's last error code
 */
uint32_t thread_last_error(void);

/**
 * @brief Address of the thread block, for diagnostics
 */
uint32_t thread_block_address(void);

#ifdef __cplusplus
}
#endif

#endif /* _THREAD_H_ */
