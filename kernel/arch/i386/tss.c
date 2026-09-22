/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "tss.h"

#include <stddef.h>

#include "gdt.h"
#include "libk.h"

/* The 32-bit TSS as the CPU reads it. Only SS0, ESP0 and the map base are used. */
typedef struct
{
    uint32_t previous_task;
    uint32_t esp0;
    uint32_t ss0;
    uint32_t esp1;
    uint32_t ss1;
    uint32_t esp2;
    uint32_t ss2;
    uint32_t cr3;
    uint32_t eip;
    uint32_t eflags;
    uint32_t eax;
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebx;
    uint32_t esp;
    uint32_t ebp;
    uint32_t esi;
    uint32_t edi;
    uint32_t es;
    uint32_t cs;
    uint32_t ss;
    uint32_t ds;
    uint32_t fs;
    uint32_t gs;
    uint32_t ldt;
    uint16_t trap;
    uint16_t io_map_base;
} TaskState;

_Static_assert(sizeof(TaskState) == 104, "the 32-bit TSS is 104 bytes");
_Static_assert(offsetof(TaskState, esp0) == 4 && offsetof(TaskState, ss0) == 8,
               "the CPU reads SS0:ESP0 at offsets 4 and 8");
_Static_assert(offsetof(TaskState, io_map_base) == 102, "the I/O map base is the last word");

static TaskState task_state;

void tss_init(void)
{
    memset(&task_state, 0, sizeof(task_state));
    task_state.ss0 = GDT_SELECTOR_KERNEL_DATA;

    /* A map that starts at the limit has no bits in it, so every port is refused. */
    task_state.io_map_base = (uint16_t) sizeof(task_state);

    gdt_install_task_state((uint32_t) (uintptr_t) &task_state, sizeof(task_state));
}

void tss_set_kernel_stack(uint32_t top)
{
    task_state.esp0 = top;
}

uint32_t tss_kernel_stack(void)
{
    return task_state.esp0;
}
