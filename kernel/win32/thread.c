/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "thread.h"

#include "abi.h"
#include "gdt.h"

/* One process, one thread; the block has to be at a fixed address FS can
 * point at, and nothing that reaches it carries a context. */
static Win32ThreadBlock thread_block;

void thread_init(uint32_t stack_low, uint32_t stack_high)
{
    /*
     * 0xFFFFFFFF is the end of the x86 structured exception handling chain.
     * A thread whose FS:[0] started at zero would send the first handler
     * walking from a null pointer instead of stopping.
     */
    thread_block.exception_list = 0xFFFFFFFFU;
    thread_block.stack_high = stack_high;
    thread_block.stack_low = stack_low;
    thread_block.last_error = ERROR_SUCCESS;

    gdt_set_thread_data((uint32_t) (uintptr_t) &thread_block, sizeof(thread_block));
    gdt_load_thread_selector();
}

uint32_t thread_block_address(void)
{
    return (uint32_t) (uintptr_t) &thread_block;
}
